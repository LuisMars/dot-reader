// SPDX-License-Identifier: GPL-3.0-or-later
#include "reader.h"
#include "text_style.h"
#include "library.h"
#include "lvgl.h"
#include "src/misc/lv_text_private.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const lv_font_t *const reader_fonts[TEXT_SIZES][4];
LV_FONT_DECLARE(kui_font_title)
LV_FONT_DECLARE(kui_font_name)
LV_FONT_DECLARE(kui_font_caption)
#define BIG (&kui_font_title)
#define NAME (&kui_font_name)
#define BODY (&kui_font_caption)
#define ICON (&lv_font_montserrat_24)
typedef struct {
    const char *name;
    int bg, card, text, sub, accent, dim, warning, tint;
} Palette;
static const Palette palettes[THEME_COUNT] = {
    {"Mint",   0x101b23,0x20323e,0xf6f2e7,0xabc0ca,0x74e5c4,0x637b86,0xffc880,0x235448},
    {"Ocean",  0x091426,0x192e4a,0xf4f8ff,0xaec6e6,0x83caff,0x627fa4,0xffbc8e,0x214568},
    {"Amber",  0x1b1410,0x35271f,0xfff0d7,0xdbc0a0,0xffbe5b,0x987555,0xff9581,0x51341a},
    {"Violet", 0x171222,0x2d233e,0xfbf3ff,0xd1bbdf,0xcea4ff,0x806998,0xffb784,0x4c3764},
    {"Paper",  0xf6f0de,0xe7dec8,0x23201d,0x5c5144,0x843d27,0x8a7863,0x9a320e,0xdec7ac},
    [THEME_BLACK] = {"Black",  0x000000,0x151515,0xffffff,0xc0c0c0,0xffffff,0x585858,0xffcf84,0x303030},
    {"White",  0xffffff,0xeeeeee,0x000000,0x404040,0x000000,0x999999,0x872d0e,0xd5d5d5},
    {"Sage",   0xf2f9f1,0xdbedde,0x12251b,0x385543,0x0b593a,0x819d89,0x853314,0xc4e4cc},
    {"Sky",    0xf3f9ff,0xdfeefc,0x0d2036,0x3e536b,0x084f91,0x829bb5,0x923900,0xc7e0f9},
    {"Rose",   0xfff5f7,0xf6e2ea,0x321321,0x674151,0x8c1748,0xb18a98,0x893816,0xf2cddd}
};
// Keep saved palette IDs stable while pairing dark and light swatches.
static const int theme_grid[THEME_COUNT] = {THEME_BLACK,6,0,7,1,8,2,4,3,9};

static int theme_cell(void)
{
    for (int i=0; i<THEME_COUNT; ++i) if (theme_grid[i]==theme) return i;
    return 0;
}
#define BG palettes[theme].bg
#define CARD palettes[theme].card
#define TEXT palettes[theme].text
#define SUB palettes[theme].sub
#define ACCENT palettes[theme].accent
#define DIM palettes[theme].dim
#define GOLD palettes[theme].warning
#define TINT palettes[theme].tint
// Reading accents stay independent of the monochrome navigation controls.
#define INK (theme==THEME_BLACK ? 0x7ad8ff : ACCENT)
#define QUOTE_INK (theme==THEME_BLACK ? 0xc3acff : ACCENT)
#define QUOTE_BG (theme==THEME_BLACK ? 0x33284c : TINT)
#define TABLE_BG (theme==THEME_BLACK ? 0x192430 : CARD)
#define TABLE_HEAD (theme==THEME_BLACK ? 0x29445d : TINT)
#define COLOR(n) lv_color_hex(n)

enum { HOME, ADDRESS, READING, LINKS, LOADING, PROBLEM, POPULAR, FAVOURITES, PROVIDERS, MENU, LANGUAGES, THEMES, SETTINGS, PHOTO };
enum { TO_HOME = 10, SHOW_MENU, DIRECTORY_ACTION, USE_FORM, SHOW_LINKS, LOAD_MORE, PICK_LANGUAGE, VIEW_PHOTO, TOGGLE_PHOTOS, ITEM = 20 };
enum { WIDTH = 352, SITE_ROWS = 5, LINK_ROWS = 4, MENU_ROWS = 6, HISTORY = 4 };
typedef struct { unsigned byte; int previous; uint16_t style; unsigned char block, indent; } Line;
typedef struct {
    Page *page;
    Line *lines;
    int pos, next, capacity, link, first_link, size;
    bool list;
} Visit;
static Visit history[HISTORY];
static int depth, mode, choice, origin;
static bool dirty, more;
static lv_obj_t *field;
static Job request;
static char error[128], draft[URL_SIZE];
static const char welcome[] =
    "<title>Getting started</title><article>"
    "<h1>Read on your Dot</h1>"
    "<p>Swipe <strong>up or down</strong> to scroll. Swipe <em>sideways</em> to turn pages.</p>"
    "<p>Tap <a href='https://example.com/'>Example Domain</a> to try a link.</p>"
    "<p>Try the <a href='https://cbracco.github.io/html5-test-page/'>HTML5 Test Page</a> "
    "or read <a href='https://classless.de/'>A Short Classless Article</a>.</p>"
    "<p>Open the <a href='https://mdn.github.io/learning-area/html/multimedia-and-embedding/responsive-images/responsive.html'>image demo</a>. Tap a photo to enlarge it. "
    "Swipe sideways for the next picture. Tap again to zoom, then drag to pan. Press B to return.</p>"
    "<p>Try a direct image link with the <a href='https://www.w3.org/Icons/w3c_home.png'>W3C logo</a>.</p>"
    "<h2>Reading styles</h2><blockquote>Every page is a new beginning.</blockquote>"
    "<p>Use <kbd>A</kbd> to follow a link. Look for <mark>highlights</mark> and <del>edits</del>.</p>"
    "<table><tr><th>Button</th><th>Action</th></tr>"
    "<tr><td>Red B</td><td>Back</td></tr><tr><td>Blue A</td><td>Select</td></tr></table>"
    "<h2>Typing</h2><p>Red B erases a letter. Hold .com for other endings. Select the keyboard icon to switch layouts.</p>"
    "<h2>¡Buen viaje!</h2><table><tr><th>Ciudad</th><th>País</th></tr>"
    "<tr><td>Le&oacute;n</td><td>España</td></tr><tr><td>París</td><td>Francia</td></tr></table>"
    "<h2>Lists</h2><p>Drag to scroll. Swipe left for the next page. Tap a row to open it.</p>"
    "<p>In Popular sites, tap the language at the top or press Left on the first page to filter sites.</p>"
    "<h2>Try a page</h2><p>Open the menu for links and text size. Try "
    "<a href='https://lite.cnn.com/'>CNN Lite</a>. Pages that need JavaScript may be empty.</p>"
    "</article>";
static const char *names[] = {"Open website","Web search","Favourites","Popular sites","Guide"};

static Visit *current(void) { return depth ? &history[depth-1] : NULL; }
static void input(int action);
// LVGL can still issue CLICKED on release after moving inside a large row.
static bool suppress_click;
static void clicked(lv_event_t *ev)
{
    if (!suppress_click) input((int)(intptr_t)lv_event_get_user_data(ev));
}

static lv_obj_t *box(int x, int y, int w, int h, int color, int radius, int action)
{
    lv_obj_t *obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, COLOR(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_scrollable(obj,false);
    if (action >= 0) {
        LV_ASSERT(w >= 48 && h >= 48);
        lv_obj_add_event_cb(obj, clicked, LV_EVENT_CLICKED, (void *)(intptr_t)action);
        lv_obj_set_style_bg_color(obj, COLOR(DIM), LV_STATE_PRESSED);
    } else lv_obj_set_clickable(obj,false);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, int x, int y, int w, const char *str,
                       const lv_font_t *font, int color, bool center)
{
    lv_obj_t *l = lv_label_create(parent ? parent : lv_screen_active());
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, COLOR(color), 0);
    lv_obj_set_style_text_align(l, center ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_letter_space(l, 0, 0);
    lv_obj_set_style_text_line_space(l, 2, 0);
    lv_obj_set_width(l, w);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_clickable(l,false);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, font->line_height);
    lv_label_set_text(l, str);
    return l;
}

static void button(int x, int y, int w, int action, const char *s, const lv_font_t *f, bool primary)
{
    lv_obj_t *b = box(x,y,w,62,primary ? ACCENT : CARD,22,action);
    label(b,0,(62-f->line_height)/2,w,s,f,primary ? BG : action < 0 ? DIM : TEXT,true);
}

static void header(const char *title)
{
    button(38,33,62,BACK,LV_SYMBOL_LEFT,ICON,false);
    if (mode==POPULAR) {
        lv_obj_t *filter=box(108,33,194,62,CARD,22,PICK_LANGUAGE);
        label(filter,5,17,150,title,BODY,ACCENT,true);
        label(filter,155,19,32,LV_SYMBOL_DOWN,ICON,ACCENT,true);
    } else {
        lv_obj_t *site = label(NULL,105,50,200,title,BODY,ACCENT,true);
        lv_label_set_long_mode(site, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    }
    bool home = mode==MENU || mode==LANGUAGES || mode==SETTINGS;
    button(310,33,62,home ? TO_HOME : SHOW_MENU,home ? LV_SYMBOL_HOME : LV_SYMBOL_BARS,ICON,false);
}

static void home(void)
{
    box(53,41,21,30,ACCENT,5,-1);
    box(77,41,21,30,ACCENT,5,-1);
    box(87,41,5,14,BG,2,-1);
    label(NULL,111,33,190,"Dot Reader",BIG,TEXT,false);
    button(310,27,62,ITEM+5,LV_SYMBOL_SETTINGS,ICON,choice==5);
    const char *icons[] = {LV_SYMBOL_EDIT,LV_SYMBOL_EYE_OPEN,LV_SYMBOL_SAVE,LV_SYMBOL_LIST,LV_SYMBOL_FILE};
    for (int i=0; i<5; ++i) {
        bool sel = i == choice;
        int inset = 31;
        int w = 410-inset*2;
        lv_obj_t *r = box(inset,96+i*77,w,67,sel ? ACCENT : CARD,18,ITEM+i);
        label(r,12,21,44,icons[i],ICON,sel ? BG : ACCENT,true);
        label(r,62,16,w-98,names[i],NAME,sel ? BG : TEXT,false);
        label(r,w-39,21,30,LV_SYMBOL_RIGHT,ICON,sel ? BG : SUB,true);
    }
}

static int prior_theme;
static void theme_picker(void)
{
    button(39,29,60,BACK,LV_SYMBOL_LEFT,ICON,false);
    label(NULL,107,43,196,"Themes",NAME,TEXT,true);
    for (int i=0; i<THEME_COUNT; ++i) {
        const Palette *p = &palettes[theme_grid[i]];
        bool selected = theme_grid[i]==theme;
        lv_obj_t *b = box(35+(i%2)*174,103+(i/2)*71,166,63,p->bg,17,ITEM+i);
        lv_obj_set_style_border_width(b,selected ? 3 : 1,0);
        lv_obj_set_style_border_color(b,COLOR(selected ? p->accent : p->tint),0);
        lv_obj_set_style_border_post(b,true,0);
        lv_obj_set_style_bg_color(b,COLOR(p->tint),LV_STATE_PRESSED);
        if (selected) label(b,5,16,34,LV_SYMBOL_OK,ICON,p->accent,true);
        else {
            lv_obj_t *swatch = lv_obj_create(b);
            lv_obj_remove_style_all(swatch);
            lv_obj_set_size(swatch,18,18);
            lv_obj_align(swatch,LV_ALIGN_LEFT_MID,14,0);
            lv_obj_set_style_bg_opa(swatch,LV_OPA_COVER,0);
            lv_obj_set_style_bg_color(swatch,COLOR(p->accent),0);
            lv_obj_set_style_radius(swatch,9,0);
            lv_obj_set_clickable(swatch,false);
        }
        label(b,43,14-(selected ? 3 : 1),114,p->name,NAME,p->text,false);
    }
    button(310,29,60,OPEN,LV_SYMBOL_OK,ICON,true);
}

static int directory_index, directory_first, page_action, page_return;

static int clamp(int value, int lo, int hi)
{
    return value < lo ? lo : value > hi ? hi : value;
}

// A drag can start the viewport on any row. Keep that offset for taps and
// D-pad actions until the selection moves out of view.
static int list_start(int *first, int selected, int count, int rows)
{
    if (selected < *first || selected >= *first+rows) *first = selected/rows*rows;
    *first = clamp(*first,0,count > rows ? count-rows : 0);
    return *first;
}

static void list_page(int *first, int *selected, int count, int rows, int action)
{
    if (action == NEXT && *first+rows < count) {
        *selected = *first+rows;
        *first = clamp(*selected,0,count-rows);
    } else if (action == PREV && *first > 0) {
        *selected = *first = *first > rows ? *first-rows : 0;
    }
}

static int directory_count(void)
{
    return mode == POPULAR ? site_count() : mode == PROVIDERS ? ENGINE_COUNT : favourite_count();
}

static const Link *entry(int index)
{
    return mode == POPULAR ? site_at(index) : mode == PROVIDERS ? &providers[index] : favourite(index);
}

static void directory(void)
{
    char title[68];
    const char *name = mode == POPULAR ? language_name(site_language()) : mode == PROVIDERS ? "Search" : "Favourites";
    int count = directory_count();
    snprintf(title,sizeof(title),"%s  %d/%d",name,count ? directory_index+1 : 0,count);
    header(title);
    if (!count) {
        if (mode==POPULAR) {
            label(NULL,25,186,360,"No sites yet",NAME,TEXT,true);
            button(60,269,290,PICK_LANGUAGE,"Site language",NAME,true);
            return;
        }
        label(NULL,25,186,360,"No favourites yet",NAME,TEXT,true);
        label(NULL,25,238,360,"Open a page and hold A",BODY,SUB,true);
        label(NULL,25,269,360,"to save it from the menu.",BODY,SUB,true);
        button(88,361,234,BACK,"Go back",BODY,true);
        return;
    }
    int base = list_start(&directory_first,directory_index,count,SITE_ROWS);
    for (int i=base; i<count && i<base+SITE_ROWS; ++i) {
        bool sel = i == directory_index;
        const Link *l = entry(i);
        lv_obj_t *b = box(32,106+(i-base)*73,346,66,sel ? ACCENT : CARD,19,ITEM+i);
        const char *icon = mode == PROVIDERS ? LV_SYMBOL_EYE_OPEN : saved(l->url) ? LV_SYMBOL_SAVE : LV_SYMBOL_RIGHT;
        lv_obj_t *t = label(b,17,mode == FAVOURITES ? 2 : 16,277,l->title,NAME,sel ? BG : TEXT,false);
        if (mode == FAVOURITES) label(b,17,35,277,l->url+8,BODY,sel ? BG : SUB,false);
        if (sel) lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        label(b,294,21,45,icon,ICON,sel ? BG : ACCENT,true);
    }
}

enum { SAVE_SITE=100, RELOAD, NEW_SITE, SEARCH_SITE, RESIZE };
static struct { int action; const char *name; } commands[14];
static int command_count, menu_first, setting, settings_return;
static char link_count[32];

static void add_command(int action, const char *name)
{
    commands[command_count].action=action;
    commands[command_count++].name=name;
}

static void domain(const char *url, char *out, size_t size)
{
    if (!strncmp(url,"https://",8)) url += 8;
    size_t n = strcspn(url,"/?");
    snprintf(out,size,"%.*s",(int)n,url);
}

// The network worker only receives a copied URL. Neither the worker nor the
// cache owns a page, so Back, cancellation and history eviction remain safe.
enum { PHOTO_HEIGHT=180, PHOTO_CACHE=2 };
typedef struct {
    char url[URL_SIZE];
    Picture *picture;
    lv_image_dsc_t source;
    unsigned stamp;
    bool visible;
} CachedPhoto;
static CachedPhoto cache[PHOTO_CACHE];
static char fetching[URL_SIZE];
static unsigned photo_clock;
static bool waiting, cancelled, retryable;
static bool images_on=true, zoomed;
static int visible_photo=-1, photo_id, pan_x, pan_y;
// A direct image opens over its source screen without consuming a history slot.
static Link direct_photo;
static enum { ASK_FIRST, LOAD_ONCE, LOAD_OR_RETRY } photo_policy;

static const Link *selected_photo(void)
{
    return photo_id<0 ? &direct_photo : &current()->page->images[photo_id];
}

static void select_photo(int id, bool explicit_open)
{
    photo_id=id;
    zoomed=false;
    pan_x=pan_y=0;
    if (explicit_open) photo_policy=LOAD_OR_RETRY;
    else if (images_on && same_origin(current()->page->source.url,selected_photo()->url))
        photo_policy=LOAD_ONCE;
    else photo_policy=ASK_FIRST;
    mode=PHOTO;
    dirty=true;
}

static CachedPhoto *lookup_photo(const char *url)
{
    for (int i=0;i<PHOTO_CACHE;++i) {
        if (!strcmp(cache[i].url,url)) {
            cache[i].stamp=++photo_clock;
            return &cache[i];
        }
    }
    return NULL;
}

static void request_photo(const char *url)
{
    if (waiting || fetching[0]) return;
    Job job={.image=true};
    strcpy(fetching,url);
    strcpy(job.url,url);
    submit(job);
}

static void show_pixels(lv_obj_t *parent, CachedPhoto *slot, int w, int h, bool zoom)
{
    slot->visible=true;
    Picture *pic=slot->picture;
    lv_obj_t *image=lv_image_create(parent);
    lv_obj_set_clickable(image,false);
    lv_image_set_src(image,&slot->source);
    int sx=w*256/pic->width, sy=h*256/pic->height;
    int scale=clamp(sx<sy ? sx : sy,1,512);
    if (zoom) scale*=2;
    int dx=w-pic->width*scale/256, dy=h-pic->height*scale/256;
    int x=zoom && dx<0 ? clamp(dx/2+pan_x,dx,0) : dx/2;
    int y=zoom && dy<0 ? clamp(dy/2+pan_y,dy,0) : dy/2;
    if (zoom) { pan_x=x-dx/2; pan_y=y-dy/2; }
    lv_image_set_pivot(image,0,0);
    lv_image_set_scale(image,scale);
    lv_obj_set_pos(image,x,y);
}

static int picture_at(const Page *p, unsigned pos)
{
    const char *s=p->text+pos;
    if (s[0]!=EXTRA_CHANGE || s[1]!='!' || s[2]<'A' || s[2]-'A'>=p->image_count) return -1;
    return s[2]-'A';
}

static int photo_height(void) { return images_on ? PHOTO_HEIGHT : 56; }

static void draw_photo(const Page *page, int id, int y)
{
    const Link *link=&page->images[id];
    if (visible_photo<0) visible_photo=id;
    int h=photo_height();
    lv_obj_t *frame=box(29,y,WIDTH,h,CARD,12,ITEM+id);
    lv_obj_set_style_clip_corner(frame,true,0);
    CachedPhoto *slot=lookup_photo(link->url);
    if (images_on && slot && slot->picture) {
        show_pixels(frame,slot,WIDTH,h,false);
        return;
    }
    bool local=same_origin(page->source.url,link->url);
    if (images_on && !slot && local) request_photo(link->url);
    const char *alt=link->title[0] ? link->title : "Image";
    if (!images_on) {
        label(frame,8,15,44,LV_SYMBOL_IMAGE,ICON,INK,true);
        label(frame,56,14,284,alt,BODY,TEXT,false);
    } else {
        char host[URL_SIZE];
        domain(link->url,host,sizeof(host));
        bool loading=!strcmp(fetching,link->url);
        label(frame,0,18,WIDTH,LV_SYMBOL_IMAGE,ICON,INK,true);
        label(frame,10,57,WIDTH-20,alt,BODY,TEXT,true);
        label(frame,10,91,WIDTH-20,host,BODY,SUB,true);
        label(frame,10,129,WIDTH-20,loading || (!slot && local) ? "Loading image" :
              slot ? "Tap to retry" : "Tap to load",BODY,slot ? GOLD : INK,true);
    }
}

static void photo_view(void)
{
    const Link *link=selected_photo();
    int total=photo_id<0 ? 1 : current()->page->image_count;
    char host[URL_SIZE];
    domain(link->url,host,sizeof(host));
    CachedPhoto *slot=lookup_photo(link->url);
    // An earlier download can still occupy the worker. Keep the explicit
    // retry pending until it starts, without looping if decoding then fails.
    if (photo_policy!=ASK_FIRST && (!slot || (!slot->picture && photo_policy==LOAD_OR_RETRY))) {
        request_photo(link->url);
        if (!strcmp(fetching,link->url)) photo_policy=LOAD_ONCE;
    }
    button(38,33,62,BACK,LV_SYMBOL_LEFT,ICON,false);
    char info[64]="Image";
    const char *description=link->title[0] ? link->title : host;
    if (slot && slot->picture) {
        Picture *p=slot->picture;
        snprintf(info,sizeof(info),"%u × %u",p->source_width,p->source_height);
        button(310,33,62,OPEN,zoomed ? LV_SYMBOL_MINUS : LV_SYMBOL_PLUS,ICON,false);
        lv_obj_t *frame=box(12,104,386,303,BG,0,OPEN);
        show_pixels(frame,slot,386,303,zoomed);
    } else if (slot && photo_policy!=LOAD_OR_RETRY && strcmp(fetching,link->url)) {
        label(NULL,25,196,360,"Image unavailable",NAME,TEXT,true);
        button(90,271,230,OPEN,"Try again",BODY,true);
    } else if (photo_policy==ASK_FIRST && strcmp(fetching,link->url)) {
        label(NULL,25,196,360,host,BODY,TEXT,true);
        description=link->title;
        button(90,271,230,OPEN,"Load image",BODY,true);
    } else label(NULL,25,209,360,"Loading image",NAME,INK,true);
    bool gallery=total>1;
    label(NULL,105,gallery ? 59 : 49,200,info,BODY,INK,true);
    int left=57, right=57;
    if (gallery) {
        char count[32];
        snprintf(count,sizeof(count),"%d / %d",photo_id+1,total);
        label(NULL,105,31,200,count,BODY,TEXT,true);
        if (!zoomed && photo_id>0) {
            button(46,409,56,PREV,LV_SYMBOL_LEFT,ICON,false);
            left=107;
        }
        if (!zoomed && photo_id+1<total) {
            button(308,409,56,NEXT,LV_SYMBOL_RIGHT,ICON,false);
            right=107;
        }
    }
    lv_obj_t *caption=label(NULL,left,414,410-left-right,description,BODY,SUB,true);
    lv_obj_set_height(caption,(BODY)->line_height*2+2);
}

static void open_menu(void)
{
    page_return=mode;
    page_action=menu_first=command_count=0;
    if (mode==READING || mode==LINKS) {
        Visit *v=current();
        Page *p=v->page;
        bool web=strcmp(p->source.url,"On device")!=0;
        if (mode==LINKS) add_command(BACK,p->feed || p->results ? "Read summaries" : "Article");
        else if (p->count) {
            snprintf(link_count,sizeof(link_count),"Links  ·  %d",p->count);
            add_command(SHOW_LINKS,link_count);
        }
        if (mode==READING && !more && p->next_batch) add_command(LOAD_MORE,"Load more");
        if (web) add_command(SAVE_SITE,saved(p->source.url) ? "Remove favourite" : "Save favourite");
        add_command(RESIZE,"Text size");
        if (mode==READING && p->form.url[0]) add_command(USE_FORM,p->form.title);
        if (mode==LINKS ? v->first_link>0 : v->pos>0) add_command(PREV,"Previous page");
        if (mode==LINKS ? v->first_link+LINK_ROWS<p->count : more)
            add_command(NEXT,mode==LINKS && p->feed ? "More stories" : "Next page");
        if (mode==READING && visible_photo>=0) add_command(VIEW_PHOTO,"View image");
        if (mode==READING && p->image_count) add_command(TOGGLE_PHOTOS,images_on ? "Hide images" : "Show images");
        if (web) {
            add_command(RELOAD,"Reload page");
            add_command(NEW_SITE,"Open website");
            add_command(SEARCH_SITE,"Web search");
        }
    } else {
        int n=directory_count();
        if (n) add_command(DIRECTORY_ACTION,mode==PROVIDERS ? "Search" :
                          saved(entry(directory_index)->url) ? "Remove favourite" : "Save favourite");
        if (mode==POPULAR) add_command(PICK_LANGUAGE,"Site language");
        if (directory_first>0) add_command(PREV,"Previous page");
        if (directory_first+SITE_ROWS<n) add_command(NEXT,"Next page");
    }
    add_command(TO_HOME,"Home");
    mode=MENU;
}

static void page_menu(void)
{
    char title[48];
    if (mode==LANGUAGES) strcpy(title,"Site language");
    else snprintf(title,sizeof(title),"Menu  %d/%d",page_action+1,command_count);
    header(title);
    int base=list_start(&menu_first,page_action,command_count,MENU_ROWS);
    for (int i=base; i<command_count && i<base+MENU_ROWS; ++i) {
        bool sel=i==page_action;
        lv_obj_t *b=box(38,105+(i-base)*60,334,54,sel ? ACCENT : CARD,17,ITEM+i);
        const char *name = mode==LANGUAGES ? language_name(i) : commands[i].name;
        label(b,0,10,334,name,NAME,sel ? BG : TEXT,true);
        if (mode==LANGUAGES && i==site_language())
            label(b,283,13,40,LV_SYMBOL_OK,ICON,sel ? BG : ACCENT,true);
    }
}

enum { SIZE_COLUMNS=4 };
static void settings(void)
{
    header("Text size");
    int preview=setting==TEXT_SIZES ? text_size : setting;
    char sample[48];
    snprintf(sample,sizeof(sample),"Café  ·  %d px",text_pixels(preview));
    const lv_font_t *font=reader_fonts[preview][0];
    label(NULL,31,104+(58-font->line_height)/2,348,sample,font,TEXT,true);
    for (int i=0; i<TEXT_SIZES; ++i) {
        char value[8];
        snprintf(value,sizeof(value),"%d",text_pixels(i));
        int x=32+(i%SIZE_COLUMNS)*88, y=173+(i/SIZE_COLUMNS)*69;
        bool sel=setting==i;
        lv_obj_t *b=box(x,y,82,61,sel ? ACCENT : CARD,17,ITEM+i);
        label(b,0,13,82,value,NAME,sel ? BG : TEXT,true);
        if (i==text_size && !sel) {
            lv_obj_set_style_border_width(b,2,0);
            lv_obj_set_style_border_color(b,COLOR(ACCENT),0);
        }
    }
    button(43,392,324,ITEM+TEXT_SIZES,"Themes",NAME,setting==TEXT_SIZES);
}

static bool draw_table_line(const char *s, int y, bool heading, bool draw)
{
    size_t len = strcspn(s,"\n");
    if (len>240) return false;
    // Use the wrapping renderer for linked cells so their text stays interactive.
    for (size_t i=0; i<len; ++i) if ((s[i]>=STYLE_CHANGE && s[i]<32) || s[i]==EXTRA_CHANGE) return false;
    char row[241];
    memcpy(row,s,len);
    row[len]=0;
    char *right = strchr(row,CELL_BREAK);
    if (!right) return false;
    *right++ = 0;
    const lv_font_t *font = reader_fonts[text_size][heading ? STYLE_BOLD : 0];
    lv_point_t a,b;
    lv_text_get_size(&a,row,font,0,0,WIDTH,LV_TEXT_FLAG_NONE);
    lv_text_get_size(&b,right,font,0,0,WIDTH,LV_TEXT_FLAG_NONE);
    if (a.x>151 || b.x>171 || a.y>font->line_height || b.y>font->line_height) return false;
    if (draw) {
        lv_obj_t *r = box(29,y,WIDTH,font->line_height+4,heading ? TABLE_HEAD : TABLE_BG,6,-1);
        box(191,y+4,2,font->line_height-4,heading ? INK : DIM,0,-1);
        label(r,8,2,151,row,font,heading ? INK : TEXT,false);
        label(r,172,2,171,right,font,heading ? INK : TEXT,false);
    }
    return true;
}

static bool heading(int block)
{
    return block==TITLE_BLOCK || block==SECTION_BLOCK || block==MINOR_BLOCK;
}

static bool block_marker(int c)
{
    return (c>0 && c<=QUOTE_BLOCK && c!=CELL_BREAK) || c==LIST_BLOCK || c==CAPTION_BLOCK;
}

static const lv_font_t *reading_font(int block, int style)
{
    int size=text_size;
    if (block==TITLE_BLOCK) size=clamp(size+5,0,TEXT_SIZES-1);
    if (block==SECTION_BLOCK) size=clamp(size+2,0,TEXT_SIZES-1);
    if (block==CAPTION_BLOCK || (style&STYLE_SMALL)) size=clamp(size-2,0,TEXT_SIZES-1);
    if (style&(STYLE_SUB|STYLE_SUP)) size=clamp(size-4,0,TEXT_SIZES-1);
    if (heading(block) || block==TABLE_HEADER) style|=STYLE_BOLD;
    if (block==QUOTE_BLOCK || block==CAPTION_BLOCK) style|=STYLE_ITALIC;
    return reader_fonts[size][style&3];
}

static void navigate(const char *url);

static void follow_link(lv_event_t *event)
{
    if (mode!=READING || dirty || suppress_click) return;
    const char *url=lv_event_get_user_data(event);
    navigate(url);
}

// Width measurement and painting must consume identical style bytes.
static unsigned read_style(const char *s, int *style)
{
    unsigned char c=*s;
    if (c>=STYLE_CHANGE && c<32) {
        *style=(*style&~15) | (c-STYLE_CHANGE);
        return 1;
    }
    if (c==EXTRA_CHANGE) {
        if (s[1]<'A' || s[1]>'p') return 1;
        *style=(*style&15) | ((s[1]-'A')<<4);
        return 2;
    }
    return 0;
}

// Measure and draw with the same glyph advances. Save the style at every
// soft wrap so moving backwards never requires a matching opening tag.
static int rich_line(const Page *page, Line *line, Line *next, int y, bool draw)
{
    const char *text=page->text;
    const char *s=text+line->byte;
    int id=picture_at(page,line->byte);
    if (id>=0) {
        if (draw) draw_photo(page,id,y);
        next->byte=line->byte+3;
        while (text[next->byte]=='\n') ++next->byte;
        next->style=line->style;
        next->block=next->indent=0;
        return photo_height()+12;
    }
    int block=line->block, style=line->style;
    bool first=block_marker(*s);
    if (first) block=*s++;
    int height=reading_font(block,0)->line_height;
    if (s[0]==EXTRA_CHANGE && s[1]=='~') {
        if (draw) {
            box(50,y+height/3,131,2,DIM,1,-1);
            box(229,y+height/3,131,2,DIM,1,-1);
            box(201,y+height/3-3,8,8,INK,4,-1);
        }
        next->byte=(unsigned)(s-text)+2;
        while (text[next->byte]=='\n') ++next->byte;
        next->block=next->indent=0;
        next->style=style;
        return height*2/3;
    }
    int em=text_pixels(text_size);
    int leading=heading(block) ? 1 : (em+3)/7;
    next->indent=0;
    if ((block==TABLE_ROW || block==TABLE_HEADER) &&
        draw_table_line(s,y,block==TABLE_HEADER,draw)) {
        next->byte=(unsigned)(s-text)+strcspn(s,"\n");
        next->style=next->block=0;
        unsigned end=next->byte;
        while (text[next->byte]=='\n') ++next->byte;
        return height+7+(next->byte>end+1 ? em/4 : 0);
    }

    // Keep the marker in the margin and align every continuation to the text.
    bool table=block==TABLE_ROW || block==TABLE_HEADER;
    int inset=block==QUOTE_BLOCK ? 37 : table ? 10 : line->indent;
    if (block==LIST_BLOCK && first) {
        size_t bytes=strcspn(s," \n");
        if (bytes && bytes<10 && s[bytes]==' ') {
            char marker[10];
            memcpy(marker,s,bytes);
            marker[bytes]=0;
            const lv_font_t *font=reading_font(block,STYLE_BOLD);
            lv_text_attributes_t attributes={0};
            int marker_width=lv_text_get_width(marker,bytes,font,&attributes);
            inset=clamp(marker_width+em/3,em,110);
            if (draw) label(NULL,29,y,inset,marker,font,INK,false);
            s+=bytes+1;
        }
    }
    int available=WIDTH-inset-6-((block==QUOTE_BLOCK || table) ? 8 : 0);
    uint32_t n=0, space=0;
    int width=0, mask=style, space_mask=0;
    while (s[n] && s[n]!='\n') {
        unsigned char c=s[n];
        unsigned change=read_style(s+n,&mask);
        if (change) { n+=change; continue; }
        if (c==' ' && width) { space=n; space_mask=mask; }
        unsigned before=n;
        uint32_t cp=lv_text_encoded_next(s,&n);
        const lv_font_t *measure=reading_font(block,mask);
        int advance=cp==CELL_BREAK ? lv_font_get_glyph_width(measure,':',0)+lv_font_get_glyph_width(measure,' ',0)
                                   : lv_font_get_glyph_width(measure,cp,0);
        if (width && width+advance>available) {
            n=space ? space : before;
            if (space) mask=space_mask;
            break;
        }
        width+=advance;
    }
    if (draw && width) {
        if (block==QUOTE_BLOCK) {
            box(29,y-2,WIDTH,height+leading,QUOTE_BG,0,-1);
            box(29,y-2,5,height+leading,QUOTE_INK,0,-1);
            if (first || y==106)
                label(NULL,37,y,28,"\"",reader_fonts[TEXT_SIZES-1][STYLE_BOLD],QUOTE_INK,true);
        } else if (table) {
            box(29,y-2,WIDTH,height+leading,block==TABLE_HEADER ? TABLE_HEAD : TABLE_BG,0,-1);
        }
        int x=29+inset;
        uint32_t i=0;
        while (i<n) {
            unsigned change=read_style(s+i,&style);
            if (change) { i+=change; continue; }
            const lv_font_t *font=reading_font(block,style);
            const char *url=(style&STYLE_LINK) ? inline_url(page,(unsigned)(s-text)+i) : NULL;
            char run[192];
            int w=0;
            unsigned bytes=0;
            while (i<n && bytes<sizeof(run)-4) {
                unsigned char t=s[i];
                if ((t>=STYLE_CHANGE && t<32) || t==EXTRA_CHANGE) break;
                unsigned from=i;
                uint32_t cp=lv_text_encoded_next(s,&i);
                if (cp==CELL_BREAK) {
                    run[bytes++]=':';
                    run[bytes++]=' ';
                    w+=lv_font_get_glyph_width(font,':',0);
                    cp=' ';
                }
                else { memcpy(run+bytes,s+from,i-from); bytes+=i-from; }
                w+=lv_font_get_glyph_width(font,cp,0);
            }
            run[bytes]=0;
            bool mark=style&STYLE_MARK, code=style&STYLE_CODE;
            if ((mark || code) && w)
                box(x-2,y+1,w+4,height-1,mark ? GOLD : TABLE_HEAD,5,-1);
            int color=mark ? BG : url ? INK : code ? GOLD :
                      block==CAPTION_BLOCK ? QUOTE_INK :
                      block==TABLE_HEADER || block==SECTION_BLOCK ? INK :
                      heading(block) ? ACCENT : TEXT;
            int baseline=height-font->line_height;
            int offset=style&STYLE_SUP ? -2 : style&STYLE_SUB ? baseline+2 : baseline;
            lv_obj_t *l=label(NULL,x,y+offset,w+6,run,font,color,false);
            lv_label_set_long_mode(l,LV_LABEL_LONG_MODE_CLIP);
            int decor=style&STYLE_STRIKE ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE;
            if ((url && !page->feed) || (style&STYLE_UNDER)) decor|=LV_TEXT_DECOR_UNDERLINE;
            if (decor) lv_obj_set_style_text_decor(l,decor,0);
            if (url && w) {
                lv_obj_set_clickable(l,true);
                lv_obj_set_ext_click_area(l,3);
                lv_obj_set_style_text_color(l,COLOR(GOLD),LV_STATE_PRESSED);
                lv_obj_add_event_cb(l,follow_link,LV_EVENT_CLICKED,(void *)url);
            }
            x+=w;
        }
    }
    while (s[n]==' ') ++n;
    bool end_block=s[n]=='\n';
    while (s[n]=='\n' || s[n]==' ') ++n;
    next->byte=(unsigned)(s-text)+n;
    next->block=end_block ? 0 : block;
    next->style=mask;
    if (!end_block) {
        if (block==LIST_BLOCK) next->indent=inset;
        return height+leading;
    }
    // A single newline is a deliberate line break. Separate paragraphs more
    // generously, with extra space above section headings and less below.
    int following=text[next->byte];
    bool paragraph=next->byte>=2 && text[next->byte-2]=='\n';
    int gap=paragraph ? em*3/5 : leading;
    if (block==LIST_BLOCK && following==LIST_BLOCK) gap=em/4;
    if (table && (following==TABLE_ROW || following==TABLE_HEADER)) gap=leading+3+(paragraph ? em/4 : 0);
    if (heading(block)) gap=em/3;
    if (heading(following)) gap=em*3/4;
    if (following==CAPTION_BLOCK || block==CAPTION_BLOCK) gap=em/3;
    if (block==TITLE_BLOCK) {
        gap=em/2;
        if (draw) box(29,y+height+3,em*2,3,INK,1,-1);
    }
    return height+gap;
}

static bool reserve_lines(Visit *v, int pos)
{
    if (pos+16<v->capacity) return true;
    int count=v->capacity+256;
    Line *larger=realloc(v->lines,count*sizeof(Line));
    if (!larger) return false;
    memset(larger+v->capacity,0,256*sizeof(Line));
    v->lines=larger;
    v->capacity=count;
    return true;
}

static bool reflow(Visit *v)
{
    if (v->size==text_size) return true;
    unsigned target=v->lines[v->pos].byte;
    // Row zero represents site search when present. Row one starts at
    // byte zero too, so resizing must preserve which one was in view.
    v->pos=v->pos>0 && v->page->form.url[0] ? 1 : 0;
    memset(v->lines,0,v->capacity*sizeof(Line));
    while (v->lines[v->pos].byte<target) {
        if (!reserve_lines(v,v->pos)) return false;
        Line *line=&v->lines[v->pos];
        rich_line(v->page,line,line+1,0,false);
        if (line[1].byte>target || line[1].byte<=line->byte) break;
        ++v->pos;
    }
    v->size=text_size;
    return true;
}

// Move a heading onto the next page if its first line of content would
// otherwise be stranded there. Always allow progress on an empty page.
static bool heading_fits(const Page *p, Line start, int y)
{
    do {
        Line next={0};
        y+=rich_line(p,&start,&next,y,false);
        if (!p->text[next.byte]) return true;
        if (next.byte<=start.byte || y>=452) return false;
        start=next;
    } while (heading(start.block));
    if (picture_at(p,start.byte)>=0) return y+photo_height()<=452;
    int code=p->text[start.byte];
    int block=block_marker(code) ? code : 0;
    return y+reading_font(block,0)->line_height<=452;
}

static void article(Visit *v)
{
    Page *p=v->page;
    char buf[URL_SIZE];
    domain(p->source.url,buf,sizeof(buf));
    if (!reflow(v) || !reserve_lines(v,v->pos)) {
        header(buf);
        label(NULL,30,220,350,"Out of memory",BODY,GOLD,true);
        more=false;
        return;
    }
    visible_photo=-1;
    int y=106;
    bool form_visible=!v->pos && p->form.url[0];
    v->next=v->pos;
    if (form_visible) {
        lv_obj_t *b=box(29,y,WIDTH,51,CARD,16,USE_FORM);
        label(b,12,12,36,LV_SYMBOL_EDIT,ICON,ACCENT,true);
        label(b,55,11,286,p->form.title,BODY,TEXT,false);
        y+=59;
        ++v->next;
    } else if (!v->pos && !heading(p->text[0])) {
        lv_obj_t *title=label(NULL,29,y,WIDTH,p->source.title,NAME,ACCENT,false);
        lv_label_set_long_mode(title,LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        y+=41;
    }
    Line *first=&v->lines[v->next];
    Line *line=first;
    while (p->text[line->byte]) {
        int c=p->text[line->byte];
        int block=block_marker(c) ? c : line->block;
        int height=picture_at(p,line->byte)>=0 ? photo_height() : reading_font(block,0)->line_height;
        if (y+height+(block==TABLE_ROW || block==TABLE_HEADER ? 4 : 0)>452) break;
        if (heading(c) && line!=first && !heading_fits(p,*line,y)) break;
        if (block==TABLE_HEADER && v->next>v->pos && y+2*(height+7)>458) break;
        y+=rich_line(p,line,line+1,y,true);
        if (line[1].byte<=line->byte) break;
        ++line;
        ++v->next;
    }
    unsigned end=line->byte;
    more=p->text[end]!=0;
    header(!more && p->next_batch ? "Load more  >" : buf);
    int filled=296*end/(int)strlen(p->text);
    box(57,461,296,4,CARD,2,-1);
    box(57,461,filled ? filled : 1,4,ACCENT,2,-1);
}

static void links(Visit *v)
{
    Page *p = v->page;
    char buf[URL_SIZE];
    snprintf(buf,sizeof(buf),p->feed ? "Stories  %d/%d" : p->results ? "Results  %d/%d" : "Links  %d / %d",v->link+1,p->count);
    header(buf);
    int base = list_start(&v->first_link,v->link,p->count,LINK_ROWS);
    for (int i=base; i<base+LINK_ROWS && i<p->count; ++i) {
        bool sel = i == v->link;
        Link *l = &p->links[i];
        lv_obj_t *r = box(33,105+(i-base)*90,344,82,sel ? ACCENT : CARD,20,ITEM+i);
        lv_obj_t *title = label(r,14,(52-reader_fonts[text_size][1]->line_height)/2,316,l->title,reader_fonts[text_size][1],sel ? BG : TEXT,false);
        if (sel) lv_label_set_long_mode(title,LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        domain(l->url,buf,sizeof(buf));
        label(r,14,51,316,buf,BODY,sel ? BG : SUB,false);
    }
}

static void problem(const char *s);
static bool searching, endings, form_input;
static int address_return, layout;
enum { LOWER, UPPER, NUMBERS, SYMBOLS };
enum { TAP_MS=850, HOLD_MS=550, PAD_ACTION=100, STRIDE=10, COM_KEY=50 };
enum { TYPE, ERASE, LEAVE, CASE_KEY, NUMBER_KEY, SWITCH, GO, COMMIT, SUFFIX, GROUP };
static const char *const groups[][10] = {
    {"0","./-1","abc2","def3","ghi4","jkl5","mno6","pqrs7","tuv8","wxyz9"},
    {"0","./-1","ABC2","DEF3","GHI4","JKL5","MNO6","PQRS7","TUV8","WXYZ9"},
    {"0","1","2","3","4","5","6","7","8","9"},
    {"~^","./:","-_","+%","?&","=#","@!","$*","()","',;"}
};
typedef struct { lv_obj_t *button, *legend; int action, x; char text[12]; } Keycap;
static struct {
    Keycap keys[60];
    lv_obj_t *timer;
    int count[6], focus, active, letter, column_x;
    uint32_t when, cursor;
} pad;
static bool held;
static uint32_t pressed_at;

static void focus_key(int key)
{
    Keycap *old = &pad.keys[pad.focus];
    if (old->legend) {
        lv_obj_set_style_bg_color(old->button,COLOR(CARD),0);
        lv_obj_set_style_text_color(old->legend,COLOR(TEXT),0);
    } else lv_obj_set_style_border_width(old->button,0,0);
    pad.focus = key;
    Keycap *selected = &pad.keys[key];
    pad.column_x = selected->x;
    lv_obj_t *b = selected->button;
    if (selected->legend) {
        lv_obj_set_style_bg_color(b,COLOR(ACCENT),0);
        lv_obj_set_style_text_color(selected->legend,COLOR(BG),0);
    } else {
        lv_obj_set_style_border_color(b,COLOR(selected->action == GO && !qwerty ? BG : ACCENT),0);
        lv_obj_set_style_border_width(b,3,0);
        lv_obj_set_style_border_post(b,true,0);
    }
}

static void finish_letter(void)
{
    if (pad.active < 0) return;
    lv_obj_set_style_bg_color(pad.keys[pad.active].button,COLOR(CARD),0);
    pad.active = -1;
    lv_obj_set_hidden(pad.timer,true);
}

static void field_touched(lv_event_t *ev)
{
    (void)ev;
    finish_letter();
}

static void keypad_tick(void)
{
    if (pad.active < 0) return;
    uint32_t elapsed = lv_tick_elaps(pad.when);
    if (elapsed >= TAP_MS || lv_textarea_get_cursor_pos(field) != pad.cursor) finish_letter();
    else lv_obj_set_width(pad.timer,1+353*(TAP_MS-elapsed)/TAP_MS);
}

static void remember_field(void)
{
    snprintf(draft,sizeof(draft),"%s",lv_textarea_get_text(field));
    dirty = true;
}

static void pick_ending(void)
{
    finish_letter();
    remember_field();
    endings = true;
}

static void hold_com(lv_event_t *ev)
{
    (void)ev;
    if (!dirty && mode == ADDRESS && !endings) pick_ending();
}

static void type_key(int key)
{
    keypad_tick();
    bool repeat = pad.active == key;
    finish_letter();
    focus_key(key);
    Keycap *k = &pad.keys[key];
    size_t len = strlen(lv_textarea_get_text(field));
    switch (k->action) {
    case LEAVE:
        if (endings) { endings = false; remember_field(); }
        else { mode = address_return; dirty = true; }
        return;
    case GO: {
        if (!len) return;
        remember_field();
        if (searching) {
            char target[URL_SIZE];
            if (!search_url(form_input ? current()->page->form.url : providers[engine].url,draft,target)) { origin = ADDRESS; problem("Check the search length."); }
            else navigate(target);
        } else navigate(draft);
        return;
    }
    case ERASE: lv_textarea_delete_char(field); return;
    case CASE_KEY: layout = layout == LOWER ? UPPER : LOWER; remember_field(); return;
    case NUMBER_KEY: layout = layout == NUMBERS ? (qwerty ? LOWER : SYMBOLS) : NUMBERS; remember_field(); return;
    case SWITCH:
        qwerty = !qwerty;
        layout = LOWER;
        remember_field();
        if (!save_preferences()) { origin = ADDRESS; problem("Could not save keyboard choice."); }
        return;
    case COMMIT: return;
    case SUFFIX: case TYPE:
        if (len + strlen(k->text) < URL_SIZE) lv_textarea_add_text(field,k->text);
        if (endings) { endings = false; remember_field(); }
        return;
    case GROUP: break;
    }
    if (repeat) lv_textarea_delete_char(field);
    else if (len >= URL_SIZE-1) return;
    pad.letter = repeat ? (pad.letter+1) % (int)strlen(k->text) : 0;
    lv_textarea_add_char(field,k->text[pad.letter]);
    if (k->text[1] == 0) return;
    pad.active = key;
    pad.when = lv_tick_get();
    pad.cursor = lv_textarea_get_cursor_pos(field);
    lv_obj_set_style_bg_color(k->button,COLOR(TINT),0);
    lv_obj_set_hidden(pad.timer,false);
    lv_obj_set_width(pad.timer,354);
}

static void pad_input(int action)
{
    if (action == BACK) {
        if (endings || !*lv_textarea_get_text(field)) type_key(0);
        else { finish_letter(); lv_textarea_delete_char(field); }
        return;
    }
    if (action >= PAD_ACTION) { type_key(action-PAD_ACTION); return; }
    if (action == OPEN) { type_key(pad.focus); return; }
    finish_letter();
    int row = pad.focus/STRIDE, col = pad.focus%STRIDE;
    int x = pad.column_x;
    bool vertical = action == UP || action == DOWN;
    bool from_letter = pad.keys[pad.focus].legend != NULL;
    if (action == PREV || action == NEXT)
        col = (col + (action == NEXT ? 1 : pad.count[row]-1))%pad.count[row];
    else {
        do { row = (row+(action == UP ? 5 : 1))%6; } while (!pad.count[row]);
        int nearest = 500;
        for (int i=0; i<pad.count[row]; ++i) {
            int dx = abs(pad.keys[row*STRIDE+i].x-x);
            if (dx < nearest) { nearest = dx; col = i; }
        }
    }
    focus_key(row*STRIDE+col);
    // Keep the intended column when traversing the shorter staggered rows.
    if (vertical && from_letter && pad.keys[pad.focus].legend) pad.column_x = x;
}

static void cap(int row, int x, int w, int action, const char *str, const char *value)
{
    // Only the three compact QWERTY rows use D-pad input exclusively.
    bool compact = qwerty && !endings && row >= 1 && row <= 3;
    LV_ASSERT(compact || w >= 48);
    int id = row*STRIDE+pad.count[row]++;
    Keycap *k = &pad.keys[id];
    int y = !row ? 26 : row == 5 ? 416 : 154+65*(row-1);
    bool go = action == GO;
    k->action = action;
    k->x = x+w/2;
    snprintf(k->text,sizeof(k->text),"%s",value ? value : str);
    lv_obj_t *b = box(x,y,w,58,go ? (qwerty ? TINT : ACCENT) : CARD,w < 60 ? 10 : 17,-1);
    k->button = b;
    if (compact) {
        k->legend = label(b,0,0,w,str,NAME,TEXT,true);
        lv_obj_center(k->legend);
        return;
    }
    lv_obj_set_clickable(b,true);
    lv_obj_set_style_bg_color(b,COLOR(DIM),LV_STATE_PRESSED);
    lv_obj_add_event_cb(b,clicked,action == SUFFIX ? LV_EVENT_SHORT_CLICKED : LV_EVENT_CLICKED,
                        (void *)(intptr_t)(id+PAD_ACTION));
    if (action == SUFFIX) lv_obj_add_event_cb(b,hold_com,LV_EVENT_LONG_PRESSED,NULL);
    const lv_font_t *font = action == GO ? NAME :
        (action == ERASE || action == SWITCH || (action == LEAVE && !row)) ? ICON : BODY;
    lv_obj_t *l = label(b,0,0,w,str,font,go ? (qwerty ? ACCENT : BG) :
                        action == CASE_KEY || action == NUMBER_KEY || action == SWITCH ? ACCENT : TEXT,true);
    lv_obj_center(l);
}

static void keyboard_rows(void)
{
    static const char *const suffix[] = {".com",".es",".org",".net",".io",".dev",".app",".co.uk",".eu",".de",".fr",".it"};
    if (endings) {
        for (int i=0; i<12; ++i) cap(i/3+1,26+121*(i%3),116,TYPE,suffix[i],NULL);
        cap(5,104,202,LEAVE,"Cancel",NULL);
        return;
    }
    if (!qwerty) {
        for (int i=0; i<12; ++i) {
            int x = 26+121*(i%3), r = 1+i/3;
            if (i == 9) cap(r,x,116,CASE_KEY,layout == LOWER ? "*  ABC" : "*  abc",NULL);
            else if (i == 11) cap(r,x,116,NUMBER_KEY,layout == NUMBERS ? "#  ?&" : "#  123",NULL);
            else {
                int digit = i == 10 ? 0 : i+1;
                const char *seq = groups[layout][digit];
                char legend[12];
                if (layout >= NUMBERS || digit == 0) strcpy(legend,seq);
                else snprintf(legend,sizeof(legend),"%d  %.*s",digit,(int)strlen(seq)-1,seq);
                cap(r,x,116,GROUP,legend,seq);
            }
        }
    } else {
        static const char *const rows[][3] = {
            {"qwertyuiop","asdfghjkl","zxcvbnm"},
            {"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"},
            {"1234567890","-_.:/?@&=","+%#!~()"}
        };
        for (int i=0; i<3; ++i) {
            const char *row = rows[layout][i];
            int count = (int)strlen(row);
            int start = (410 - (count*40-4))/2;
            for (int j=0; j<count; ++j) {
                char letter[] = {row[j],0};
                cap(i+1,start+40*j,36,TYPE,letter,NULL);
            }
        }
        cap(4,17,75,CASE_KEY,layout == LOWER ? "ABC" : "abc",NULL);
        if (layout == NUMBERS) cap(4,97,68,TYPE,"_",NULL);
        else cap(4,97,68,NUMBER_KEY,"123",NULL);
        cap(4,170,72,TYPE,".",NULL);
        cap(4,247,70,TYPE,"/",NULL);
        cap(4,322,71,TYPE,"-",NULL);
    }
    cap(5,43,86,SUFFIX,".com",NULL);
    if (qwerty) cap(5,135,86,TYPE,"Space"," ");
    else cap(5,135,86,COMMIT,"Next",NULL);
    cap(5,227,60,SWITCH,LV_SYMBOL_KEYBOARD,NULL);
    cap(5,293,74,GO,"Go",NULL);
}

static void address(void)
{
    memset(&pad,0,sizeof(pad));
    pad.active = -1;
    cap(0,46,60,LEAVE,LV_SYMBOL_LEFT,NULL);
    if (endings) label(NULL,107,40,196,"Domain ending",BODY,ACCENT,true);
    else cap(0,114,182,TYPE,searching ? "Space" : "www.",searching ? " " : "www.");
    cap(0,304,60,ERASE,LV_SYMBOL_BACKSPACE,NULL);
    field = lv_textarea_create(lv_screen_active());
    lv_textarea_set_one_line(field,true);
    lv_textarea_set_max_length(field,URL_SIZE-1);
    lv_obj_set_style_text_font(field,BODY,0);
    lv_obj_set_style_bg_color(field,COLOR(CARD),0);
    lv_obj_set_style_text_color(field,COLOR(TEXT),0);
    lv_obj_set_style_border_color(field,COLOR(ACCENT),LV_PART_CURSOR);
    lv_obj_set_style_text_color(field,COLOR(SUB),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_radius(field,15,0);
    lv_obj_set_style_border_width(field,2,0);
    lv_obj_set_style_border_color(field,COLOR(ACCENT),0);
    lv_obj_set_style_pad_hor(field,14,0);
    lv_obj_set_style_pad_ver(field,(52-4-BODY->line_height)/2,0);
    lv_obj_set_scrollbar_mode(field,LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(field,358,52);
    lv_obj_set_pos(field,26,91);
    lv_textarea_set_placeholder_text(field,form_input ? current()->page->form.title : searching ? providers[engine].title : "Web address");
    lv_textarea_set_text(field,draft);
    lv_textarea_set_cursor_pos(field,LV_TEXTAREA_CURSOR_LAST);
    lv_obj_add_event_cb(field,field_touched,LV_EVENT_PRESSED,NULL);
    pad.timer = box(28,146,354,3,ACCENT,1,-1);
    lv_obj_set_hidden(pad.timer,true);
    keyboard_rows();
    focus_key(endings || qwerty ? STRIDE : STRIDE+1);
}

static void pop(void)
{
    Visit *v = current();
    if (!v) return;
    discard(v->page);
    free(v->lines);
    --depth;
}


static int root_return, provider_return, root_index, root_first;

static void start_request(void)
{
    mode = LOADING;
    dirty = true;
    if (!waiting && !fetching[0]) {
        waiting = true;
        submit(request);
    }
}

static void problem(const char *s)
{
    snprintf(error,sizeof(error),"%s",s);
    retryable = mode == LOADING;
    mode = PROBLEM;
    dirty = true;
}

static void cache_picture(const char *url, Picture *picture)
{
    CachedPhoto *slot=lookup_photo(url);
    if (!slot) {
        for (int i=0;i<PHOTO_CACHE;++i)
            if (!cache[i].visible && (!slot || cache[i].stamp<slot->stamp)) slot=&cache[i];
    }
    if (!slot || slot->visible) free(picture);
    else {
        if (slot->picture) {
            lv_image_cache_drop(&slot->source);
            free(slot->picture);
        }
        *slot=(CachedPhoto){.stamp=++photo_clock,.picture=picture};
        strcpy(slot->url,url);
        if (picture) {
            slot->source=(lv_image_dsc_t){
                .header={.magic=LV_IMAGE_HEADER_MAGIC, .cf=LV_COLOR_FORMAT_ARGB8888,
                         .w=picture->width, .h=picture->height, .stride=picture->width*4},
                .data_size=picture->width*picture->height*4, .data=picture->pixels
            };
        }
    }
}

void ui_picture(Picture *picture)
{
    cache_picture(fetching,picture);
    fetching[0]=0;
    if (mode==LOADING) start_request();
    else if (mode==READING || mode==PHOTO) dirty=true;
}

static bool accept_reply(void)
{
    waiting = false;
    if (cancelled) {
        cancelled = false;
        if (mode == LOADING) start_request();
        else if (mode==READING || mode==PHOTO) dirty=true;
        return false;
    }
    return true;
}

void ui_open_picture(const char *url, Picture *picture)
{
    if (!accept_reply()) { free(picture); return; }
    if (!picture) { problem("Cannot display this image."); return; }
    strcpy(direct_photo.url,url);
    cache_picture(url,picture);
    select_photo(-1,true);
}

void ui_answer(Page *page)
{
    if (!accept_reply()) { discard(page); return; }
    dirty = true;
    if (!page || !page->text || !page->text[0]) {
        problem(page && page->error[0] ? page->error : "Unable to display this page.");
        discard(page);
        return;
    }
    int capacity = request.batch>1 && depth ? current()->capacity : 256;
    Line *lines = calloc(capacity,sizeof(Line));
    if (!lines) {
        discard(page);
        problem("Not enough memory.");
        return;
    }
    if (request.batch > 1 && depth && mode == LOADING) {
        Visit *v = current();
        unsigned at = v->lines[v->pos].byte;
        if (at && !strncmp(v->page->text,page->text,at)) {
            memcpy(lines,v->lines,(v->pos+1)*sizeof(Line));
        } else v->pos=0;
        free(v->lines);
        discard(v->page);
        v->page = page;
        v->lines = lines;
        v->link = v->first_link = 0;
        v->list = false;
        mode = READING;
        return;
    }
    if (!depth) {
        root_return = origin == ADDRESS ? address_return : origin;
        root_index = directory_index;
        root_first = directory_first;
    }
    if (depth == HISTORY) {
        discard(history[0].page);
        free(history[0].lines);
        memmove(history,history+1,(HISTORY-1)*sizeof(Visit));
        --depth;
    }
    history[depth++] = (Visit){.page=page,.lines=lines,.capacity=capacity,.size=text_size};
    bool listing = (page->feed || page->results) && page->count;
    current()->list = listing;
    mode = listing ? LINKS : READING;
}

static void navigate(const char *url)
{
    origin = mode;
    request.batch = 1;
    if (!resolve_url(NULL,url,request.url)) {
        problem("Enter a website like example.com. Only HTTPS addresses are supported.");
        return;
    }
    const char *compact = compact_address(request.url);
    if (compact != request.url) strcpy(request.url,compact);
    start_request();
}

static void open_field(bool search)
{
    address_return = mode;
    draft[0] = 0;
    form_input = false;
    searching = search;
    endings = false;
    layout = LOWER;
    mode = ADDRESS;
}

static void change_saved(const Link *l)
{
    const char *err = toggle_favourite(l);
    if (err) { origin = mode; problem(err); }
    else if (mode == FAVOURITES && directory_index >= favourite_count() && directory_index)
        --directory_index;
}

static void go_home(void)
{
    while (depth) pop();
    mode = HOME;
}

static void directory_input(int action)
{
    int count = directory_count();
    if (mode==POPULAR && (action==PICK_LANGUAGE || (action==PREV && directory_first==0))) {
        page_return = POPULAR;
        mode = LANGUAGES;
        page_action = site_language();
        menu_first = 0;
        command_count = language_count();
        return;
    }
    if (action == BACK || !count) {
        mode = mode == PROVIDERS ? provider_return : HOME;
        return;
    }
    if (action == UP) directory_index = (directory_index+count-1)%count;
    else if (action == DOWN) directory_index = (directory_index+1)%count;
    else if (action == PREV || action == NEXT)
        list_page(&directory_first,&directory_index,count,SITE_ROWS,action);
    else if (action == DIRECTORY_ACTION && mode != PROVIDERS) change_saved(entry(directory_index));
    else if (action == OPEN || action >= ITEM || action == DIRECTORY_ACTION) {
        if (action >= ITEM) directory_index = action-ITEM;
        if (mode == PROVIDERS) {
            if (engine != directory_index) {
                engine = directory_index;
                if (!save_preferences()) { origin=PROVIDERS; problem("Could not save search provider."); return; }
            }
            open_field(true);
        } else navigate(entry(directory_index)->url);
    }
}

static void input(int action)
{
    if (dirty) return;
    if (mode == LOADING) {
        if (action == BACK) { cancelled = waiting; mode = origin; dirty = true; }
        return;
    }
    if (mode == ADDRESS) { pad_input(action); return; }
    Visit *v = current();
    dirty = true;
    if (mode==PHOTO) {
        if (action==BACK) mode=photo_id>=0 ? READING : origin==ADDRESS ? address_return : origin;
        else if (action==OPEN) {
            const char *url=selected_photo()->url;
            CachedPhoto *slot=lookup_photo(url);
            if (slot && slot->picture) { zoomed=!zoomed; pan_x=pan_y=0; }
            else photo_policy=LOAD_OR_RETRY;
        } else if (zoomed) {
            if (action==PREV) pan_x+=70;
            if (action==NEXT) pan_x-=70;
            if (action==UP) pan_y+=70;
            if (action==DOWN) pan_y-=70;
        } else if (photo_id>=0) {
            if (action==PREV && photo_id>0) select_photo(photo_id-1,false);
            if (action==NEXT && photo_id+1<v->page->image_count) select_photo(photo_id+1,false);
        }
        return;
    }
    if (mode==READING && (action>=ITEM || action==VIEW_PHOTO)) {
        int id=action==VIEW_PHOTO ? visible_photo : action-ITEM;
        if (id>=0 && id<v->page->image_count) select_photo(id,true);
        return;
    }
    if (mode==READING && action==TOGGLE_PHOTOS) { images_on=!images_on; return; }
    if (action == SHOW_MENU) { open_menu(); return; }
    if (mode == SETTINGS) {
        if (action == BACK) mode=settings_return;
        else if (action == PREV) setting=(setting+TEXT_SIZES)%(TEXT_SIZES+1);
        else if (action == NEXT) setting=(setting+1)%(TEXT_SIZES+1);
        else if (action == UP)
            setting=setting<SIZE_COLUMNS ? TEXT_SIZES : setting-SIZE_COLUMNS;
        else if (action == DOWN)
            setting=setting==TEXT_SIZES ? 0 : clamp(setting+SIZE_COLUMNS,0,TEXT_SIZES);
        else if (action == TO_HOME) go_home();
        else {
            if (action>=ITEM) setting=action-ITEM;
            if (setting==TEXT_SIZES) { prior_theme=theme; mode=THEMES; }
            else if (save_text_size(setting)) mode=settings_return;
            else { origin=SETTINGS; problem("Could not save text size."); }
        }
    } else if (mode == THEMES) {
        if (action == BACK) { theme = prior_theme; mode = SETTINGS; }
        else if (action == UP) theme = theme_grid[(theme_cell()+THEME_COUNT-2)%THEME_COUNT];
        else if (action == DOWN) theme = theme_grid[(theme_cell()+2)%THEME_COUNT];
        else if (action == PREV || action == NEXT) theme = theme_grid[theme_cell()^1];
        else if (action >= ITEM) theme = theme_grid[action-ITEM];
        else if (action == OPEN) {
            mode = settings_return;
            if (!save_preferences()) { theme = prior_theme; origin=HOME; problem("Could not save theme."); }
        }
    } else if (action == TO_HOME) go_home();
    else if (mode == PROBLEM) {
        if (action == OPEN && retryable) start_request();
        else mode = origin;
    } else if (mode == HOME) {
        if (action == UP || action == PREV) choice = (choice+5)%6;
        else if (action == DOWN || action == NEXT) choice = (choice+1)%6;
        else if (action != BACK) {
            if (action >= ITEM) choice = action-ITEM;
            if (choice == 0) open_field(false);
            else if (choice == 1) { provider_return = HOME; directory_index = engine; mode = PROVIDERS; }
            else if (choice == 2 || choice == 3) { directory_index = directory_first = 0; mode = choice == 2 ? FAVOURITES : POPULAR; }
            else if (choice == 5) { settings_return=HOME; setting=text_size; mode=SETTINGS; }
            else {
                origin = HOME;
                // This local page has no outstanding network request of its own.
                bool pending = cancelled;
                cancelled = false;
                ui_answer(parse_page("On device",welcome,sizeof(welcome)-1,false));
                waiting = cancelled = pending;
            }
        }
    } else if (mode == POPULAR || mode == FAVOURITES || mode == PROVIDERS) {
        directory_input(action);
    } else if (mode == MENU || mode == LANGUAGES) {
        if (action == BACK) mode = page_return;
        else if (action == UP || action == PREV) page_action=(page_action+command_count-1)%command_count;
        else if (action == DOWN || action == NEXT) page_action=(page_action+1)%command_count;
        else {
            if (action>=ITEM) page_action=action-ITEM;
            if (mode==LANGUAGES) {
                mode=POPULAR;
                if (page_action!=site_language()) {
                    if (save_site_language(page_action)) directory_index=directory_first=0;
                    else { origin=POPULAR; problem("Could not save site language."); }
                }
                return;
            }
            int cmd=commands[page_action].action;
            mode=page_return;
            if (cmd==SAVE_SITE) change_saved(&v->page->source);
            else if (cmd==RESIZE) { setting=text_size; settings_return=mode; mode=SETTINGS; }
            else if (cmd==RELOAD) navigate(v->page->source.url);
            else if (cmd==NEW_SITE) open_field(false);
            else if (cmd==SEARCH_SITE) { provider_return=mode; directory_index=engine; mode=PROVIDERS; }
            else { dirty=false; input(cmd); }
        }
    } else if ((action == USE_FORM || (mode == READING && action == OPEN)) && v->page->form.url[0]) {
        open_field(true);
        form_input = true;
    } else if (mode == LINKS) {
        int count = v->page->count;
        if (action == BACK) { v->list = false; mode = READING; }
        else if (action == UP && v->link) --v->link;
        else if (action == DOWN && v->link+1<count) ++v->link;
        else if (action == PREV || action == NEXT)
            list_page(&v->first_link,&v->link,count,LINK_ROWS,action);
        else if (action == OPEN || action >= ITEM) {
            if (action >= ITEM) v->link = action-ITEM;
            navigate(v->page->links[v->link].url);
        }
    } else if (mode == READING) {
        if (!more && v->page->next_batch && (action == LOAD_MORE || action == NEXT || action == DOWN)) {
            strcpy(request.url,v->page->source.url);
            request.batch = v->page->next_batch;
            origin = READING;
            start_request();
        } else if (action == BACK) {
            pop();
            mode = !depth ? root_return : current()->list ? LINKS : READING;
            if (mode == FAVOURITES || mode == POPULAR) {
                int count=directory_count();
                directory_index=count ? clamp(root_index,0,count-1) : 0;
                directory_first=root_first;
            }
            if (mode == PROVIDERS) { provider_return = HOME; directory_index = engine; }
        } else if ((action == OPEN || action == SHOW_LINKS) && v->page->count) { v->list = true; mode = LINKS; }
        else if (action == OPEN) open_menu();
        else if (action == UP && v->pos) --v->pos;
        else if (action == DOWN && more) ++v->pos;
        else if (action == NEXT && more) {
            v->lines[v->next].previous = v->pos+1;
            v->pos = v->next;
        } else if (action == PREV && v->pos) {
            int from = v->lines[v->pos].previous;
            v->pos = from ? from-1 : v->pos > 6 ? v->pos-6 : 0;
        }
    }
}

static bool can_hold(void)
{
    return (mode == ADDRESS && !endings && pad.focus == COM_KEY) ||
           mode == READING || mode == LINKS || mode == POPULAR || mode == FAVOURITES;
}

static void long_action(void)
{
    held = false;
    if (mode == ADDRESS) pick_ending();
    else if (mode == POPULAR || mode == FAVOURITES) input(DIRECTORY_ACTION);
    else input(SHOW_MENU);
}

void ui_button(Key key, bool pressed)
{
    if (key == OPEN && !pressed) {
        if (held) {
            held = false;
            if (lv_tick_elaps(pressed_at) >= HOLD_MS) long_action();
            else input(OPEN);
        }
    } else if (pressed) {
        held = false;
        if (key == OPEN && !dirty && can_hold()) {
            pressed_at = lv_tick_get();
            held = true;
        } else input(key);
    }
}

// Record a list's initial position so redraws and dropped samples don't
// change the distance travelled. Keyboard keys and toolbars stay tap-only.
static struct {
    bool down, active;
    int screen, x, y, axis, distance, pitch, start, first;
} drag;

static int list_pitch(int y)
{
    if (y < 96) return 0;
    switch (mode) {
    case HOME: return y < 470 ? 77 : 0;
    case MENU: case LANGUAGES: return y < 465 ? 60 : 0;
    case SETTINGS: return y>=166 && y<460 ? 69 : 0;
    case THEMES: return y < 459 ? 71 : 0;
    case ADDRESS: return endings && y >= 154 && y < 410 ? 65 : 0;
    case LINKS: return y < 465 ? 90 : 0;
    case POPULAR: case PROVIDERS: case FAVOURITES:
        return y < 469 && directory_count() ? 73 : 0;
    default: return 0;
    }
}

static void scroll_list(int steps, bool sideways)
{
    int *selected, *first = NULL, count, rows = 0;
    switch (mode) {
    case HOME: selected=&choice; count=6; break;
    case THEMES: {
        int row=clamp(drag.start/2+(sideways ? 0 : steps),0,THEME_COUNT/2-1);
        int column=clamp(drag.start%2+(sideways ? steps : 0),0,1);
        int target=theme_grid[2*row+column];
        if (target!=theme) { theme=target; dirty=true; }
        return;
    }
    case MENU: case LANGUAGES: selected=&page_action; first=&menu_first; rows=MENU_ROWS; count=command_count; break;
    case SETTINGS:
        selected=&setting;
        count=TEXT_SIZES+1;
        if (!sideways) steps*=SIZE_COLUMNS;
        break;
    case LINKS:
        selected=&current()->link;
        first=&current()->first_link;
        rows=LINK_ROWS;
        count=current()->page->count;
        break;
    case POPULAR: case PROVIDERS: case FAVOURITES:
        selected=&directory_index;
        first=&directory_first;
        rows=SITE_ROWS;
        count=directory_count();
        break;
    case ADDRESS: {
        if (!endings) return;
        int row=clamp(drag.start/STRIDE + (sideways ? 0 : steps),1,4);
        int col=clamp(drag.start%STRIDE + (sideways ? steps : 0),0,2);
        focus_key(row*STRIDE+col);
        return;
    }
    default: return;
    }
    if (!count) return;
    if (sideways && first && count>rows) {
        list_page(first,selected,count,rows,steps>0 ? NEXT : PREV);
        dirty=true;
        return;
    }
    int target=clamp(drag.start+steps,0,count-1);
    if (first && count>rows) {
        int base=clamp(drag.first+steps,0,count-rows);
        if (base!=*first) { *first=base; dirty=true; }
        target=clamp(target,base,base+rows-1);
    }
    if (target!=*selected) { *selected=target; dirty=true; }
}

void ui_touch(int x, int y, bool pressed, bool blocked)
{
    if (blocked || mode != drag.screen) drag.active=false;
    if (!drag.down && pressed) {
        suppress_click=false;
        drag.screen=mode;
        drag.x=x;
        drag.y=y;
        drag.axis=drag.distance=0;
        drag.pitch=list_pitch(y);
        bool article=mode==READING && y>=103 && y<454;
        bool photo=mode==PHOTO && y>=104 && y<407;
        drag.active=!blocked && !dirty && x>=16 && x<394 && (article || photo || drag.pitch);
        if (drag.active && drag.pitch) {
            switch (mode) {
            case HOME: drag.start=choice; break;
            case MENU: case LANGUAGES: drag.start=page_action; drag.first=menu_first; break;
            case SETTINGS: drag.start=setting; break;
            case THEMES: drag.start=theme_cell(); break;
            case ADDRESS: drag.start=pad.focus; break;
            case LINKS: drag.start=current()->link; drag.first=current()->first_link; break;
            default: drag.start=directory_index; drag.first=directory_first; break;
            }
        }
    }
    drag.down=pressed;
    if (!drag.active) return;
    if (pressed) {
        int dx=x-drag.x, dy=drag.y-y;
        if (!drag.axis && (abs(dx)>=20 || abs(dy)>=20)) {
            drag.axis = abs(dx)>abs(dy) ? 1 : 2;
            suppress_click=true;
        }
        if (mode==PHOTO) {
            if (!zoomed) {
                if (drag.axis==1) drag.distance=dx;
            } else if (drag.axis) {
                pan_x+=dx;
                pan_y-=dy;
                drag.x=x;
                drag.y=y;
                dirty=true;
            }
            return;
        }
        if (drag.axis==1) drag.distance=dx;
        if (drag.axis==2 && drag.pitch) {
            int steps=(abs(dy)+drag.pitch-32)/drag.pitch;
            scroll_list(dy<0 ? -steps : steps,false);
        } else if (drag.axis==2 && !dirty) {
            Visit *v=current();
            int rows=dy/30;
            if (rows>0 && more) {
                int available=v->next-v->pos;
                if (rows>available) rows=available;
                v->pos+=rows;
            } else if (rows<0 && v->pos>0) {
                if (-rows>v->pos) rows=-v->pos;
                v->pos+=rows;
            } else return;
            drag.y-=30*rows;
            dirty=true;
        }
    } else {
        drag.active=false;
        if (drag.axis==1 && abs(drag.distance)>=56 && !dirty) {
            if (drag.pitch) scroll_list(drag.distance<0 ? 1 : -1,true);
            else if (drag.distance>0) input(PREV);
            else if (mode==PHOTO || more || current()->page->next_batch) input(NEXT);
        }
    }
}

void ui_key(Key key) { input(key); }
void ui_start(void)
{
    library_init();
    lv_obj_set_style_bg_color(lv_screen_active(),COLOR(BG),0);
    lv_obj_set_scrollable(lv_screen_active(),false);
    dirty = true;
}

void ui_tick(void)
{
    if (held && (dirty || !can_hold())) held = false;
    if (held && lv_tick_elaps(pressed_at) >= HOLD_MS) long_action();
    if (!dirty) {
        if (mode == ADDRESS) keypad_tick();
        return;
    }
    dirty = false;
    field = NULL;
    lv_obj_clean(lv_screen_active());
    for (int i=0;i<PHOTO_CACHE;++i) cache[i].visible=false;
    lv_obj_set_style_bg_color(lv_screen_active(),COLOR(BG),0);
    switch (mode) {
    case HOME: home(); break;
    case PHOTO: photo_view(); break;
    case THEMES: theme_picker(); break;
    case SETTINGS: settings(); break;
    case MENU: case LANGUAGES: page_menu(); break;
    case POPULAR: case FAVOURITES: case PROVIDERS: directory(); break;
    case ADDRESS: address(); break;
    case READING: article(current()); break;
    case LINKS: links(current()); break;
    case LOADING: {
        char host[URL_SIZE];
        domain(request.url,host,sizeof(host));
        label(NULL,40,175,330,request.batch > 1 ? "Loading more" : "Opening page",BIG,TEXT,true);
        label(NULL,40,238,330,host,BODY,ACCENT,true);
        button(103,358,204,BACK,"Cancel",NAME,false);
        break;
    }
    case PROBLEM: {
        label(NULL,30,108,350,"Can't open page",BIG,GOLD,true);
        lv_obj_t *msg = label(NULL,40,183,330,error,BODY,TEXT,true);
        lv_label_set_long_mode(msg,LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_height(msg,150);
        if (retryable) {
            button(40,358,158,BACK,"Go back",BODY,false);
            button(212,358,158,OPEN,"Retry",BODY,true);
        } else button(103,358,204,BACK,"Go back",NAME,true);
        break;
    }
    }
}
