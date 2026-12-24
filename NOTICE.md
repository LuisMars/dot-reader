# Dot Browser licence notices

## Project origins

Dot Browser is an independent application. The following adaptations were made on 22–23 December 2026.

- **App and simulator.** The build adapts the [Kode app template](https://github.com/kodediy/kode-app-template). The entry point and simulator adapt [Hue Dot](https://github.com/LuisMars/hue-dot). Dot Browser uses these for a reading browser with its own HTTPS client, controls and page layout.
- **Article extraction.** Chris Diana [added the extractor](https://github.com/chrisdiana/crosspoint-reader-rss/commit/41cd5f1aee52377d634ac25b83e7b1d7165fa8d4) in [crosspoint-reader-rss](https://github.com/chrisdiana/crosspoint-reader-rss), a fork of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader). Dot Browser adapted [the source at db90ff8](https://github.com/chrisdiana/crosspoint-reader-rss/tree/db90ff88952abcbb48f0819b8c496d5a857df2fb/lib/HtmlArticleExtractor). Changes include larger text limits, entity decoding, short-page handling, style markers, image placement and inline link destinations. The [implementation](main/HtmlArticleExtractor.cpp), [header](main/HtmlArticleExtractor.h) and [style definitions](main/text_style.h) use the MIT licence. The [upstream MIT notice](main/LICENSE.crosspoint) credits Dave Allie, copyright 2025.

[Dot Keyboard 0.4.0](vendor/dot_keyboard-0.4.0.zip) combines the AstroHopper text and numeric editors with Dot Browser’s address and search controls. The ZIP contains the component’s GPL-3.0-only licence, notices, source code, build scripts and separately licensed dictionaries. Keep it with the corresponding source. The [package installer](tools/keyboard.py) comes from AstroHopper under GPL-3.0-only.

The JPEG and PNG decoder uses [Wuffs v0.4.0-alpha.13](https://github.com/google/wuffs/tree/f2828ab7f9c1df8ae4a0494ca623e69e0d99ef1e) by The Wuffs Authors under the [MIT licence](main/LICENSE.wuffs). The [build script](tools/wuffs.cmake) fetches the unmodified single-file release for the simulator and ESP32-P4. Include it with the corresponding source when distributing binaries.

The [article fonts](main/reader_fonts.c) contain rasterized subsets of Lato Regular, Bold, Italic and Bold Italic by Łukasz Dziedzic under the [SIL Open Font License 1.1](main/LICENSE.lato). The [generator](tools/reader_fonts.py) uses Pillow and Debian's fonts-lato package. Run `python3 tools/reader_fonts.py` from the project directory to regenerate the font data.

## Publishing Dot Browser

Dot Browser’s own code is distributed under [GNU GPL version 3 or later](LICENSE). The additional permission for RFAL and the ST25R3916 driver [below](#additional-permission-under-gnu-gpl-version-3-section-7) also applies to Dot Browser’s own GPL code. Third-party components retain their own terms.

### Sharing source

Keep the GPL, copyright notices, warranty disclaimers, [extractor notice](main/LICENSE.crosspoint), [Wuffs notice](main/LICENSE.wuffs) and [font licence](main/LICENSE.lato) with the code. Identify changes and their dates when publishing a modified version. See [GPL sections 4 and 5](https://spdx.org/licenses/GPL-3.0-or-later.html). The source repository excludes downloaded SDK components.

### Sharing a firmware download

1. Record the exact source revision, configuration, [dependency versions](dependencies.lock), toolchain and build instructions. Check the linked components for that build. The [Kode SDK v0.1.5 notice](https://github.com/kodediy/kode-sdk/blob/v0.1.5/NOTICE.md) covers Kode code, QP/C, the UI fonts, artwork and ST components. Check separately downloaded dependencies as well.
2. For the download method in GPL section 6(d), offer the matching Corresponding Source at no extra charge with clear directions beside the binary. Include required dependency sources and build scripts. A moving branch or dependency list alone cannot identify and supply the whole build. Include installation information where GPL section 6 requires it.
3. Supply the applicable licence texts and notices alongside the download. Where the build uses ST’s RFAL or ST25R3916 code, include the corresponding parts under [ST’s SLA0051](https://github.com/kodediy/kode-sdk/blob/v0.1.5/components/kdrv/rfal/LICENSE.txt) with their notices. The section 7 permission leaves those terms in force.
4. Check [Kode’s trademark guidelines](https://github.com/kodediy/.github/blob/main/TRADEMARKS.md) for the name and artwork. Describe compatibility without implying endorsement.

## Original template notice

## The code of Kode

Copyright (C) 2026 Kode.

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

The file `LICENSE` holds the full text of the GNU General Public License, version 3.

### Additional permission under GNU GPL version 3 section 7

If you modify this Program, or any covered work, by linking or combining it with the RF Abstraction Layer (RFAL) and the ST25R3916 driver of STMicroelectronics (or a modified version of those libraries), containing parts covered by the terms of the STMicroelectronics SLA0051 licence, the licensors of this Program grant you additional permission to convey the resulting work. Corresponding Source for a non-source form of such a combination shall include the source code for the parts of RFAL and of the ST25R3916 driver used as well as that of the covered work.

If you change the code of Kode, you can remove this permission from your version. Section 7 of the GNU General Public License allows this.

### Trademarks, under GNU GPL version 3 section 7(e)

This licence gives no right to use the names Kode, Kode Dot, kodeOS and Kody, or the character Kody, as trademarks. `TRADEMARKS.md` in the repository `kodediy/.github` says how you can use them.

## An app that starts from this template

Your app is your code. The SDK that it links is GPL-3.0-or-later, so your app is too. The SDK's NFC is built on RFAL: give your own code the same additional permission, as this file does, so that your app can be shared with RFAL in it.

## The SDK

The SDK is not in this repository: the ESP-IDF component manager downloads it when you build. Its `NOTICE.md` says which licence applies to each of its parts.


## Dictionary data

Dot Keyboard’s English and Spanish lists are adaptations of [FrequencyWords by Hermit Dave](https://github.com/hermitdave/FrequencyWords), based on OpenSubtitles 2018 via OPUS. The lists are filtered and regrouped for keypad lookup. They carry [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). Keep `source/dictionaries/NOTICE.md` from the keyboard ZIP with redistributed data.
