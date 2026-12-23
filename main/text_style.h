// SPDX-License-Identifier: MIT
#pragma once
// The extractor emits block markers at the start of a line. Inline changes
// encode the entire active mask so nested emphasis survives wrapping.
enum {
    TITLE_BLOCK=1, TABLE_ROW=2, TABLE_HEADER=3, CELL_BREAK=4,
    SECTION_BLOCK=5, MINOR_BLOCK=6, QUOTE_BLOCK=7, LINK_TARGET=8,
    LIST_BLOCK=14, CAPTION_BLOCK=15,
    STYLE_CHANGE=16, STYLE_BOLD=1, STYLE_ITALIC=2, STYLE_LINK=4, STYLE_MARK=8,
    // Extended style changes use DEL followed by a printable mask byte.
    // Keep the link mask separate so URL offsets survive nested tags.
    EXTRA_CHANGE=127, STYLE_CODE=16, STYLE_STRIKE=32, STYLE_UNDER=64,
    STYLE_SMALL=128, STYLE_SUB=256, STYLE_SUP=512
};
