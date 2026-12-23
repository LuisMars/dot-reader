// SPDX-License-Identifier: GPL-3.0-or-later
// Native LVGL display with desktop networking.
#include "reader.h"
#include "lvgl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t pixels[502][410];
static unsigned char rgb[502][410][3];
static bool changed;
static lv_indev_t *pointer;
static lv_indev_data_t sample;

static Job job;
void submit(Job next) { job = next; }
const char *pending(void) { return job.url; }
int pending_image(void) { return job.image && job.url[0]; }
int batch_limit(void) { return job.image ? IMAGE_BYTES : (job.batch ? job.batch : 1)*MAX_BODY; }
enum { HTML, PLAIN, IMAGE };
void deliver(const char *url, const char *data, size_t len, int type)
{
    job.url[0] = 0;
    if (job.image) { ui_picture(url ? decode_picture(data,len) : NULL); return; }
    if (url && type==IMAGE) { ui_open_picture(url,decode_picture(data,len)); return; }
    ui_answer(url ? parse_batch(url,data,len,type==PLAIN,false,job.batch ? job.batch : 1) : failure(data));
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    (void)area; (void)data;
    for (int y=0;y<502;++y) for (int x=0;x<410;++x) {
        int dx = x<114 ? 114-x : x>295 ? x-295 : 0;
        int dy = y<114 ? 114-y : y>387 ? y-387 : 0;
        uint32_t c = dx*dx+dy*dy > 114*114 ? 0 : pixels[y][x];
        rgb[y][x][0] = c >> 16;
        rgb[y][x][1] = c >> 8;
        rgb[y][x][2] = c;
    }
    changed = true;
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *dev, lv_indev_data_t *data)
{
    (void)dev;
    *data = sample;
}

void device_start(void)
{
    lv_init();
    lv_display_t *d = lv_display_create(410,502);
    lv_display_set_color_format(d,LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_flush_cb(d,flush);
    lv_display_set_buffers(d,pixels,NULL,sizeof pixels,LV_DISPLAY_RENDER_MODE_FULL);
    pointer = lv_indev_create();
    lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer,read_touch);
    lv_indev_set_mode(pointer, LV_INDEV_MODE_EVENT);
    ui_start();
}

void touch(int x, int y, int pressed)
{
    ui_touch(x,y,pressed,false);
    sample.point = (lv_point_t){x,y};
    sample.state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    lv_indev_read(pointer);
}

const void *tick(int ms)
{
    lv_tick_inc(ms);
    ui_tick();
    lv_timer_handler();
    if (!changed) return NULL;
    changed = false;
    return rgb;
}

// Exercise the same parser as the first download on the Dot.
int check_site(const char *url, const char *body, size_t size, int plain)
{
    Page *page = parse_batch(url,body,size,plain,false,1);
    if (!page) return -1;
    int count = page->count;
    if (page->error[0] || (!count && (!page->text || !*page->text || page->next_batch)))
        count = -1;
    discard(page);
    return count;
}
