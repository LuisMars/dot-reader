// SPDX-License-Identifier: GPL-3.0-or-later
#include "kode.h"
#include "reader.h"
#include "kscreen.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// The Kode catalog reads the two string literals before preprocessing.
KODE_APP_MANIFEST("Dot Browser", "tools");

enum { RENDER = MAX_SIG, POLL };

typedef struct {
    QActive super;
    kscreen_t screen;
    QTimeEvt poll;
} Browser;

typedef struct {
    Page *page;
    Picture *picture;
    bool image;
    char image_url[URL_SIZE];
} Reply;

static Browser browser;
static QEvtPtr events[2 * KQP_AO_QUEUE_LEN];
static StackType_t stack[KQP_AO_STACK_BYTES / sizeof(StackType_t)];
static QueueHandle_t jobs, answers;

void submit(Job job)
{
    // One outstanding operation. app_main owns the page and image requests.
    BaseType_t sent = xQueueSend(jobs, &job, 0);
    configASSERT(sent == pdTRUE);
}

static QState running(Browser *me, const QEvt *e)
{
    switch (e->sig) {
    case Q_ENTRY_SIG:
        ui_start();
        ui_tick();
        QTimeEvt_armX(&me->poll, KQP_TICKS_PER_MS(40), 0);
        break;
    case POLL: {
        Reply a;
        if (xQueueReceive(answers, &a, 0) == pdTRUE) {
            if (a.image) ui_picture(a.picture);
            else if (a.picture) ui_open_picture(a.image_url,a.picture);
            else ui_answer(a.page);
        }
        ui_tick();
        QTimeEvt_armX(&me->poll, KQP_TICKS_PER_MS(40), 0);
        break;
    }
    case RENDER: kscreen_tick(&me->screen); break;
    case TOUCH_EVT_SIG: {
        const TouchEvt *t = (const TouchEvt *)e;
        ui_touch(t->x,t->y,t->pressed,t->stale || me->screen.parked);
        kscreen_touch(&me->screen,t);
        break;
    }
    case DISPLAY_REPAINT_SIG: kscreen_repaint(&me->screen); break;
    case DISPLAY_PARK_SIG: kscreen_park(&me->screen, ((const DisplayParkEvt *)e)->seq); break;
    case POWER_CRITICAL_SIG: kscreen_critical(&me->screen, (const PowerCriticalEvt *)e); break;
    case BUTTON_EVT_SIG: {
        static const Key keys[] = {
            [KODE_SYS_BUTTON_UP] = UP, [KODE_SYS_BUTTON_DOWN] = DOWN,
            [KODE_SYS_BUTTON_LEFT] = PREV, [KODE_SYS_BUTTON_RIGHT] = NEXT,
            [KODE_SYS_BUTTON_TOP] = OPEN, [KODE_SYS_BUTTON_BOT] = BACK
        };
        const ButtonEvt *btn = (const ButtonEvt *)e;
        if ((unsigned)btn->id < Q_DIM(keys)) ui_button(keys[btn->id],btn->pressed);
        break;
    }
    default: return Q_SUPER(&QHsm_top);
    }
    return Q_HANDLED();
}

static QState opening(Browser *me, const QEvt *e)
{
    if (e->sig == DISPLAY_STATE_SIG &&
        kscreen_open(&me->screen, (const DisplayStateEvt *)e) == KODE_OK)
        return Q_TRAN(&running);
    return Q_SUPER(&QHsm_top);
}

static QState initial(Browser *me, const void *par)
{
    (void)par;
    QActive_subscribe(&me->super, BUTTON_EVT_SIG);
    kscreen_start(&me->screen);
    return Q_TRAN(&opening);
}

void app_main(void)
{
    kode_init();
    jobs = xQueueCreate(1, sizeof(Job));
    answers = xQueueCreate(1, sizeof(Reply));
    configASSERT(jobs && answers);
    QActive_ctor(&browser.super, Q_STATE_CAST(&initial));
    kscreen_ctor(&browser.screen, &browser.super, (enum_t)RENDER);
    QTimeEvt_ctorX(&browser.poll, &browser.super, (enum_t)POLL, 0U);
    QActive_setAttr(&browser.super, TASK_NAME_ATTR, "reader");
    QACTIVE_START(&browser.super, KODE_PRIO_USER_GUI, events, Q_DIM(events),
                  stack, sizeof(stack), NULL);
    for (;;) {
        Job job;
        if (xQueueReceive(jobs, &job, portMAX_DELAY) == pdTRUE) {
            Reply a = {.image=job.image};
            a.page=fetch_page(&job,&a.picture,a.image_url);
            if (job.image) { discard(a.page); a.page=NULL; }
            xQueueSend(answers, &a, portMAX_DELAY);
        }
    }
}
