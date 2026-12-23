// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "reader.h"

enum { ENGINE_COUNT = 4, FAV_LIMIT = 20, THEME_BLACK = 5, THEME_COUNT = 10 };
extern const Link providers[ENGINE_COUNT];
int site_count(void);
const Link *site_at(int i);
int language_count(void);
int site_language(void);
const char *language_name(int i);
bool save_site_language(int index);
extern int engine, theme;
enum { TEXT_MIN_PX=18, TEXT_STEP_PX=2, TEXT_SIZES=12, TEXT_DEFAULT=5 };
static inline int text_pixels(int index) { return TEXT_MIN_PX+index*TEXT_STEP_PX; }
extern int text_size;
bool save_text_size(int size);
extern bool qwerty;
void library_init(void);
bool save_preferences(void);
int favourite_count(void);
const Link *favourite(int index);
bool saved(const char *url);
const char *toggle_favourite(const Link *link);
bool search_url(const char *prefix, const char *query, char out[URL_SIZE]);

const char *compact_address(const char *url);
