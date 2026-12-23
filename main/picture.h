// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>

enum { IMAGE_BYTES=512*1024, IMAGE_DISPLAY=384, IMAGE_EDGE=2*IMAGE_DISPLAY, IMAGE_COUNT=16 };
typedef struct {
    uint16_t width, height;
    uint16_t source_width, source_height;
    uint8_t pixels[];  // straight-alpha BGRA for LVGL ARGB8888 on little endian
} Picture;

// Returns one owned allocation, or NULL for unavailable/unsupported images.
#ifdef __cplusplus
extern "C"
#endif
Picture *decode_picture(const void *data, size_t length);
