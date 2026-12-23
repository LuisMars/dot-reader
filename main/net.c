// SPDX-License-Identifier: GPL-3.0-or-later
#include "reader.h"
#include "kode.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    char location[URL_SIZE], etag[128];
    unsigned range_start, range_end, total;
    bool plain, picture, unsupported, encoded, latin;
} Headers;

static bool mime(const char *v, const char *type)
{
    size_t n = strlen(type);
    return !strncasecmp(v, type, n) && (!v[n] || v[n] == ';' || v[n] == ' ');
}

static esp_err_t header(esp_http_client_event_t *event)
{
    if (event->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
    Headers *h = event->user_data;
    const char *k = event->header_key, *v = event->header_value;
    if (!k || !v) return ESP_OK;
    if (!strcasecmp(k,"ETag") && v[0]=='"' && strlen(v)<sizeof(h->etag)) strcpy(h->etag,v);
    if (!strcasecmp(k,"Content-Range") &&
        sscanf(v,"bytes %u-%u/%u",&h->range_start,&h->range_end,&h->total)!=3) h->total=0;
    if (!strcasecmp(k, "Location") && strlen(v) < URL_SIZE) strcpy(h->location, v);
    if (!strcasecmp(k, "Content-Type")) {
        h->plain = mime(v, "text/plain");
        h->picture = mime(v,"image/jpeg") || mime(v,"image/png");
        h->latin = strcasestr(v,"iso-8859-1") || strcasestr(v,"windows-1252");
        h->unsupported = !h->plain && !mime(v, "text/html") && !mime(v, "application/xhtml+xml") &&
            !mime(v, "text/xml") && !mime(v, "application/rss+xml") && !mime(v, "application/xml");
    }
    if (!strcasecmp(k, "Content-Encoding")) h->encoded = strcasecmp(v, "identity") != 0;
    return ESP_OK;
}

// Only the network task owns the previous partial response. Retain at most one.
// A strong ETag permits a conditional range request. Otherwise re-read the
// larger prefix from zero to avoid mixing revisions.
static char *partial;
static size_t cached;
static char resource[URL_SIZE], validator[128];

Page *fetch_page(const Job *job, Picture **picture, char image_url[URL_SIZE])
{
    *picture=NULL;
    const char *input = job->url;
    unsigned batch = job->batch ? job->batch : 1;
    if (batch > MAX_BATCHES) return failure("Invalid page size.");
    size_t limit = job->image ? IMAGE_BYTES : batch * MAX_BODY;
    bool resume = !job->image && partial && cached+MAX_BODY == limit && !strcmp(resource,input);
    if (!resume && !job->image) { free(partial); partial=NULL; cached=0; }
    char url[URL_SIZE];
    if (!resolve_url(NULL, input, url)) return failure("Check the web address. Use HTTPS.");
    if (!kode_wifi_is_connected() && !kode_wifi_connect(NULL, NULL))
        return failure("Connect to Wi-Fi in KodeOS and try again.");
    const int64_t deadline = esp_timer_get_time() + (job->image ? 10000000 : 25000000);
    for (int hop = 0; hop <= 4; ++hop) {
        Headers h = {0};
        esp_http_client_config_t config = {
            .url = url, .crt_bundle_attach = esp_crt_bundle_attach,
            .timeout_ms = job->image ? 4000 : 7000, .disable_auto_redirect = true,
            .buffer_size = 4096, .buffer_size_tx = 1024,
            .user_agent = "DotReader/0.1 (Kode Dot)", .event_handler = header, .user_data = &h
        };
        esp_http_client_handle_t c = esp_http_client_init(&config);
        if (!c) return failure("Could not start HTTPS.");
        esp_http_client_set_header(c, "Accept-Encoding", "identity");
        esp_http_client_set_header(c, "Save-Data", "on");
        esp_http_client_set_header(c, "Accept", job->image ? "image/jpeg, image/png" : "text/html, text/plain, application/xhtml+xml, application/rss+xml, application/xml, text/xml, image/jpeg, image/png");
        if (resume) {
            char range[64];
            snprintf(range,sizeof(range),"bytes=%u-%u",(unsigned)cached,(unsigned)limit);
            esp_http_client_set_header(c,"Range",range);
            esp_http_client_set_header(c,"If-Range",validator);
        }
        int64_t size = esp_http_client_open(c, 0) == ESP_OK ? esp_http_client_fetch_headers(c) : -1;
        int status = esp_http_client_get_status_code(c);
        const char *error = NULL;
        char reason[80];
        if (size < 0) error = "HTTPS failed. Check Wi-Fi and the system clock.";
        else if (esp_timer_get_time() >= deadline) error = "Page timed out.";
        else if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            char next[URL_SIZE];
            esp_http_client_cleanup(c);
            if (!resolve_url(url, h.location, next) || (job->image && !same_origin(url,next))) return failure("Redirect requires a valid HTTPS address.");
            resume = false;
            strcpy(url, next);
            continue;
        } else if (status == 206 && (!resume || h.range_start!=cached || h.range_end>limit ||
                   h.range_end>=h.total || h.range_end<cached || strcmp(validator,h.etag))) {
            error = "The page changed. Reload it to continue.";
        } else if (status != 200 && status != 206) {
            snprintf(reason, sizeof(reason), "Website returned HTTP %d.", status);
            error = reason;
        } else if (h.encoded) error = "Compressed responses are unsupported.";
        else if (h.picture) {
            if (batch>1 || status!=200) error = "The page changed. Reload it to continue.";
            else if (size>IMAGE_BYTES) error = "Image exceeds 512 KiB.";
        } else if (job->image || h.unsupported) error = "Open a text, HTML, JPEG or PNG address.";

        char *data = NULL;
        size_t used = status == 206 ? cached : 0;
        if (!error) {
            data = realloc(job->image ? NULL : partial,limit+1);
            if (!data) error = "Not enough memory.";
            else if (!job->image) { partial=NULL; cached=0; }
        }
        while (!error && used <= limit) {
            if (esp_timer_get_time() >= deadline) { error = "Page timed out."; break; }
            size_t left = limit + 1 - used;
            int n = esp_http_client_read(c, data + used, left > 4096 ? 4096 : left);
            if (n <= 0) {
                if (n < 0 || !esp_http_client_is_complete_data_received(c)) error = "Incomplete download.";
                break;
            }
            used += n;
            if (esp_http_client_is_complete_data_received(c)) break;
        }
        esp_http_client_cleanup(c);
        if (!error && status == 206 && (used != h.range_end+1 || (used<=limit && used<h.total)))
            error = "Incomplete page segment.";
        // A navigation can return an image even without a filename suffix.
        // Decode the original response once, off the UI task.
        if (h.picture && !error) {
            if (used>IMAGE_BYTES) error="Image exceeds 512 KiB.";
            else if (!(*picture=decode_picture(data,used))) error="Cannot display this image.";
            else strcpy(image_url,url);
        }
        if (job->image || *picture) {
            free(data);
            return NULL;
        }
        Page *result = error ? failure(error) : parse_batch(url,data,used,h.plain,h.latin,batch);
        if (!error && result && result->next_batch && h.etag[0]) {
            partial=data;
            cached=limit;
            strcpy(resource,url);
            strcpy(validator,h.etag);
        } else free(data);
        return result;
    }
    return failure("Too many redirects.");
}
