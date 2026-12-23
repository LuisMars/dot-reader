// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "picture.h"

#define BROWSER_DISPLAY_NAME "Dot Browser"

#ifdef __cplusplus
extern "C" {
#endif

enum { URL_SIZE = 512, MAX_BODY = 512 * 1024, MAX_BATCHES = 4, MAX_LINKS = 60, MAX_TEXT = 256 * 1024 };
typedef struct { char url[URL_SIZE]; unsigned batch; bool image; } Job;
typedef struct { char url[URL_SIZE], title[144]; } Link;
typedef struct {
    Link source, form, links[MAX_LINKS];
    int count;
    bool clipped, feed, results;
    char *text;
    char error[128];
    unsigned next_batch;
    struct InlineLinks *anchors;
    Link *images;
    int image_count;
} Page;
typedef enum { UP, DOWN, PREV, NEXT, OPEN, BACK } Key;

bool same_origin(const char *a, const char *b);
bool resolve_url(const char *base, const char *input, char out[URL_SIZE]);
Page *parse_response(const char *url, const char *data, size_t len, bool plain, bool latin);
Page *parse_page(const char *url, const char *data, size_t len, bool plain);
Page *failure(const char *message);
const char *inline_url(const Page *page, unsigned byte);
void discard(Page *page);
Page *fetch_page(const Job *job, Picture **picture, char image_url[URL_SIZE]);
void ui_picture(Picture *picture);
void ui_open_picture(const char *url, Picture *picture);
Page *parse_batch(const char *url, const char *data, size_t len, bool plain, bool latin, unsigned batch);
void submit(Job job);
void ui_start(void);
void ui_key(Key key);
void ui_touch(int x, int y, bool pressed, bool blocked);
void ui_button(Key key, bool pressed);
void ui_tick(void);
void ui_answer(Page *page);

#ifdef __cplusplus
}
#endif
