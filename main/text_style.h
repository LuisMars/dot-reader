// SPDX-License-Identifier: MIT
#pragma once
// The extractor emits block markers at the start of a line. Inline changes
// encode the entire active mask so nested emphasis survives wrapping.
enum {
    TITLE_BLOCK=1, TABLE_ROW=2, TABLE_HEADER=3, CELL_BREAK=4,
    SECTION_BLOCK=5, MINOR_BLOCK=6, QUOTE_BLOCK=7, LINK_TARGET=8,
    LIST_BLOCK=14, CAPTION_BLOCK=15,
    STYLE_CHANGE=16, STYLE_BOLD=1, STYLE_ITALIC=2, STYLE_LINK=4, STYLE_MARK=8
};
