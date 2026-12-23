// SPDX-License-Identifier: GPL-3.0-or-later
#include "library.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef ESP_PLATFORM
#include "nvs.h"
#endif

#include "sites.h"

enum { SITE_COUNT = sizeof(sites)/sizeof(sites[0]) };
static Language language;
static const Link *visible[SITE_COUNT];
static int visible_count;

static void filter_sites(Language selection)
{
    language = selection;
    visible_count = 0;
    for (int i=0; i<SITE_COUNT; ++i)
        if (selection == ALL_SITES || sites[i].language == selection)
            visible[visible_count++] = &sites[i].link;
}

int site_count(void) { return visible_count; }
const Link *site_at(int i) { return i>=0 && i<visible_count ? visible[i] : NULL; }
int language_count(void) { return LANGUAGE_COUNT; }
int site_language(void) { return language; }
const char *language_name(int i) { return languages[i].name; }

const char *compact_address(const char *url)
{
    if (strncmp(url,"https://",8)) return url;
    const char *s = url+8;
    if (!strncmp(s,"www.",4)) s+=4;
    for (int i=0; i<SITE_COUNT; ++i) {
        const char *match = sites[i].alias;
        if (!*match) continue;
        if (!strncmp(match,"www.",4)) match+=4;
        size_t n = strlen(match);
        if (!strncasecmp(s,match,n) && (!s[n] || !strcmp(s+n,"/"))) return sites[i].link.url;
    }
    if (!strcasecmp(s,"theguardian.com/")) return "https://www.theguardian.com/international/rss";
    if (!strcasecmp(s,"youtube.com/")) return "https://m.youtube.com/";
    if (!strcasecmp(s,"facebook.com/")) return "https://m.facebook.com/";
    return url;
}

const Link providers[] = {
    {"https://lite.duckduckgo.com/lite/?q=", "DuckDuckGo Lite"},
    {"https://www.bing.com/search?format=rss&q=", "Bing"},
    {"https://www.google.com/search?q=", "Google"},
    {"https://en.wikipedia.org/wiki/Special:Search?search=", "Wikipedia"}
};
int engine, theme = THEME_BLACK, text_size = TEXT_DEFAULT;
bool qwerty;
static Link slots[FAV_LIMIT];

static bool storage(const char *key, void *value, size_t size, bool write)
{
#ifdef ESP_PLATFORM
    nvs_handle_t n;
    if (nvs_open("dot_reader",write ? NVS_READWRITE : NVS_READONLY,&n) != ESP_OK) return false;
    size_t actual = size;
    esp_err_t rc;
    if (!write) rc = nvs_get_blob(n,key,value,&actual);
    else {
        rc = size ? nvs_set_blob(n,key,value,size) : nvs_erase_key(n,key);
        if (rc == ESP_OK) rc = nvs_commit(n);
    }
    nvs_close(n);
    return rc == ESP_OK && actual == size;
#else
    const char *path = getenv("DOT_READER_STATE");
    if (!path) path = "build-sim";
    char file[1024];
    if (snprintf(file,sizeof(file),"%s/reader-%s.dat",path,key) >= (int)sizeof(file)) return false;
    if (!size) return remove(file) == 0;
    FILE *f = fopen(file,write ? "wb" : "rb");
    if (!f) return false;
    bool ok = (write ? fwrite(value,1,size,f) : fread(value,1,size,f)) == size;
    return fclose(f) == 0 && ok;
#endif
}

bool save_site_language(int index)
{
    if (index<0 || index>=LANGUAGE_COUNT) return false;
    char code[3];
    memcpy(code,languages[index].code,sizeof(code));
    if (!storage("site_lang",code,sizeof(code),true)) return false;
    filter_sites(index);
    return true;
}

bool save_text_size(int size)
{
    if (size<0 || size>=TEXT_SIZES) return false;
    unsigned char value = text_pixels(size);
    if (!storage("text_size",&value,sizeof(value),true)) return false;
    text_size = size;
    return true;
}

void library_init(void)
{
    char code[3];
    Language selected = ALL_SITES;
    if (storage("site_lang",code,sizeof(code),false))
        for (int i=1; i<LANGUAGE_COUNT; ++i)
            if (!memcmp(code,languages[i].code,sizeof(code))) selected = (Language)i;
    filter_sites(selected);
    unsigned char size;
    text_size = TEXT_DEFAULT;
    if (storage("text_size",&size,sizeof(size),false)) {
        // Versions 05 through 07 saved an index into the 22, 28, 34 px list.
        int pixels = size<3 ? 22+6*size : size;
        if (pixels>=TEXT_MIN_PX && pixels<=text_pixels(TEXT_SIZES-1) &&
            (pixels-TEXT_MIN_PX)%TEXT_STEP_PX==0)
            text_size=(pixels-TEXT_MIN_PX)/TEXT_STEP_PX;
    }
    theme = THEME_BLACK;
    unsigned char settings[3];
    if (storage("prefs",settings,sizeof(settings),false)) {
        engine = settings[0] < ENGINE_COUNT ? settings[0] : 0;
        qwerty = settings[1] == 1;
        if (settings[2] < THEME_COUNT) theme = settings[2];
    }
    for (int i=0; i<FAV_LIMIT; ++i) {
        char key[16], url[URL_SIZE];
        snprintf(key,sizeof(key),"fav%u",(unsigned)i);
        Link *l = &slots[i];
        if (!storage(key,l,sizeof(*l),false) ||
            !memchr(l->title,0,sizeof(l->title)) || !memchr(l->url,0,sizeof(l->url)) ||
            !resolve_url(NULL,l->url,url) || strcmp(l->url,url)) memset(l,0,sizeof(*l));
    }
}

bool save_preferences(void)
{
    unsigned char settings[3] = {(unsigned char)engine,qwerty,(unsigned char)theme};
    return storage("prefs",settings,sizeof(settings),true);
}

int favourite_count(void)
{
    int n = 0;
    for (int i=0; i<FAV_LIMIT; ++i) if (slots[i].url[0]) ++n;
    return n;
}

const Link *favourite(int index)
{
    for (int i=0; i<FAV_LIMIT; ++i) if (slots[i].url[0] && index-- == 0) return &slots[i];
    return NULL;
}

static int find_slot(const char *url)
{
    for (int i=0; i<FAV_LIMIT; ++i) if (!strcmp(slots[i].url,url)) return i;
    return -1;
}

bool saved(const char *url) { return find_slot(url) >= 0; }

const char *toggle_favourite(const Link *link)
{
    int index = find_slot(link->url);
    bool add = index < 0;
    if (add) index = find_slot("");
    if (index < 0) return "Favourites full. Remove one first.";
    char key[16];
    snprintf(key,sizeof(key),"fav%u",(unsigned)index);
    Link record = {0};
    if (add) {
        strcpy(record.url,link->url);
        strcpy(record.title,link->title);
    }
    if (!storage(key,&record,add ? sizeof(record) : 0,true)) return "Could not update favourites.";
    slots[index] = record;
    return NULL;
}

bool search_url(const char *prefix, const char *query, char out[URL_SIZE])
{
    const char *hex = "0123456789ABCDEF";
    while (*query == ' ') ++query;
    if (!*query) return false;
    strcpy(out,prefix);
    size_t used = strlen(out);
    for (; *query; ++query) {
        unsigned char c = *query;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || strchr("-._~",c)) {
            if (used+1 >= URL_SIZE) return false;
            out[used++] = c;
        } else {
            if (used+3 >= URL_SIZE) return false;
            out[used++] = '%';
            out[used++] = hex[c>>4];
            out[used++] = hex[c&15];
        }
    }
    out[used] = 0;
    return true;
}
