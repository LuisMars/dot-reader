# Dot Browser

<img src="appdata/icon.png" width="128" height="128" alt="Dot Browser globe and pointer">

A standalone reading browser for Kode Dot. The ESP32-P4 connects to a site over HTTPS, lays out text and pictures and indexes links locally. It uses KodeOS Wi-Fi settings and the ESP-IDF certificate bundle. No proxy or companion computer is required.

**Using the marketplace build?** Set Wi-Fi and the clock in KodeOS, then try **Popular sites → Wikipedia**. Pages that require JavaScript, cookies or sign-in may not work. Check free app space before installing. KodeOS can remove other apps to make room.

Download the [00.00.18 source package and build configuration](https://github.com/LuisMars/dot-reader/releases/tag/v00.00.18). The release includes the app source, Dot Keyboard, Wuffs, linked managed components and their notices. See [Build and test](#build-and-test) and [licences](NOTICE.md).

![Home, reading, text size and keyboard in the LVGL simulator](evidence/simulator.png)

**Prototype 00.00.18** uses Dot Keyboard 0.4.0 for addresses, web searches and page forms. Images load from any HTTPS host, including Wikipedia’s lead photos. The [physical Kode Dot tests](evidence/DEVICE.md) cover dictionary downloads, English and Spanish predictive searches, multi-tap and QWERTY entry on 00.00.18. Earlier tests on 00.00.17 cover live JPEG and PNG downloads, gallery navigation, zoom and pan. The app supports touch gestures, D-pad reading, a site directory and favourites. The UI uses LVGL, Kode UI fonts, Lato article text and KScreen. See [licences and credits](NOTICE.md).

## App icon

Use the [1024 px RGB cover](appdata/icon.png) for the marketplace. The KodeOS launcher reads the icon separately from the firmware under the existing project ID `dot_reader`. See [icon files, conversion and verification](docs/ICON.md).

![Round previews decoded from the 128 px and 64 px KodeOS icons](evidence/launcher.png)

## Origins and licence

Dot Browser is an independent Kode Dot app built from the [Kode app template](https://github.com/kodediy/kode-app-template), with startup and simulator code adapted from [Hue Dot](https://github.com/LuisMars/hue-dot).

The article extractor comes from [Chris Diana’s RSS fork](https://github.com/chrisdiana/crosspoint-reader-rss) of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader). Dot Browser adapts that component for longer articles, formatting and tappable links. The browser has its own networking, page layout and controls.

Dot Browser’s own code uses [GPL-3.0-or-later](LICENSE) with the [Kode section 7 permission](NOTICE.md#additional-permission-under-gnu-gpl-version-3-section-7). Dot Keyboard uses GPL-3.0-only. The extractor retains its [MIT licence](main/LICENSE.crosspoint) and the article fonts retain the [SIL Open Font License](main/LICENSE.lato). See [credits and publishing instructions](NOTICE.md) before sharing a build.

## Try it

After [building the app](#build-and-test), run `./simulator.sh` to open a desktop window. The simulator runs the same C UI, image decoder and C++ parser. Python supplies the display, touch events and direct HTTPS requests for desktop testing. It needs Python 3 with Tk, GCC and G++, Ninja, CMake and the dependencies from an ESP-IDF build.

- **Open website** starts with an empty address bar. Type a domain or HTTPS URL. The browser adds `https://` to bare domains.
- **Web search** offers DuckDuckGo Lite, Bing, Google and Wikipedia. The last choice is highlighted. Queries go to the selected provider when you press Go. DuckDuckGo Lite and Bing returned clickable results in the desktop test. Google sometimes needs JavaScript. Wikipedia can open the matching article directly.
- **Popular sites** starts with **All** 40 shortcuts. Tap the language at the top or press Left on the first page to choose **English** (20) or **Español** (20). The choice survives a restart. Favourites and typed addresses work across languages. Only the selected site is requested. Some shortcuts open a publisher's lightweight site or RSS feed.
- **Favourites** holds up to 20 pages. On a webpage, open the top-right menu or hold A, then choose Save favourite. On a directory screen, highlight a site and use the top-right menu or hold A to toggle it. Remove also works if a saved site stops loading.
- **Guide** opens local instructions, sample tables and links. Press A to see [the sample pages](#try-a-sample-page) without typing a URL.
- **Settings** opens from the gear at the top right of Home or **Text size** in a page menu. Pick one of 12 sizes from 18 to 40 px in 2 px steps. Use the D-pad to preview the size, then press A to save it. Tapping a size applies it immediately. New installations start at 28 px. Older saved sizes carry over. This changes article text, tables and link titles. The reader keeps the current passage in view when rewrapping the text.
- **Black** is the default for new profiles. Saved choices take precedence. **Settings → Themes** shows five dark themes on the left and five light ones on the right. **Black** and **White** use white text on pure black and black text on pure white, respectively. The other pairs are Mint and Sage, Ocean and Sky, Amber and Paper, Violet and Rose. Tap a swatch, swipe or use the D-pad to preview. Press the top-right checkmark or A to save. Back cancels the preview.

[Compare all ten themes on the same passage](evidence/themes.png)

### Try a sample page

Open **Guide** and press **A**. Select a page with the D-pad and A, or tap its row. B returns to the list.

- [HTML5 Test Page](https://cbracco.github.io/html5-test-page/) by Chris Bracco exercises headings, paragraphs, lists, quotations and tables. Some of its media and interactive controls are unsupported.
- [A Short Classless Article](https://classless.de/) shows the spacing and hierarchy in a longer article. Use Right and Left to turn pages, or swipe the text.
- [MDN image demo](https://mdn.github.io/learning-area/html/multimedia-and-embedding/responsive-images/responsive.html) has two photos. Turn pages with Right until the first photo appears. Tap it, then swipe left for the second photo.
- [W3C logo](https://www.w3.org/Icons/w3c_home.png) opens a PNG directly in the viewer. Press B to return to the link list.
- [Example Domain](https://example.com/) is a quick check for HTTPS and navigation.

![Simulator samples showing a quote, hanging list indents, a caption and inline code](evidence/reading.png)

### Reading styles

Black keeps a pure black page and white body text. Links and table headings use light blue. A shaded panel, quotation mark and purple rule distinguish block quotes. Gold highlights, struck text, superscripts and subscripts remain visible in running text.

[HTML element coverage and table limitations](evidence/HTML.md) describes the extraction checks. The desktop suite also turns pages forward and back in all 120 combinations of theme and text size.

![Black theme with quotations, highlights and three table layouts](evidence/styles.png)

### Site directory

![All sites, the language picker, English and Spanish lists](evidence/sites.png)

Both lists include Wikipedia and Kode documentation. Try NPR News, Atlas Obscura or Quanta Magazine in English, and BBC Mundo, Zenda or Diario del Viajero in Spanish. The filter chooses sources. It leaves articles in their original language.

[Add a site or language](CONTRIBUTING.md) by editing [the directory](main/sites.h). The app counts entries automatically.

### Navigate lists

Drag up or down on rows to scroll. A short drag moves one row. A longer drag moves several. Swipe sideways or use Left and Right for a screenful. Short lists move the highlight. Tap a row or press A to open it. Swiping across a row never confirms a selection.

Popular sites and Favourites show five rows. Links, results and stories show four. The top-right menu holds actions for the current page or selected item. Scroll the menu to see additional commands. The number in the header shows the selected position and total.

### Navigate a page

| Action | D-pad | Touch |
|---|---|---|
| Scroll down one line | Down | Drag the text up about 30 pixels |
| Scroll up one line | Up | Drag the text down about 30 pixels |
| Next page | Right | Swipe left across the text |
| Previous page | Left | Swipe right across the text |

Start gestures on the article text. The thin line at the bottom tracks progress through the loaded text. The header and form field respond to taps. The top-right menu includes **Links** when available, navigation, text size and page actions. B goes back and restores the reading position. Home clears the four-page history.

Paragraphs get more space than ordinary line breaks. Headings stay with the next line when space permits. Wrapped list text lines up with the first word. Quotations use a shaded margin, captions use smaller italics and inline code gets a background. Preformatted blocks preserve line breaks but collapse repeated spaces. The reader uses its own typography and ignores site CSS.

**Tap an image** to enlarge it, or hold A and choose **View image**. When no picture is visible, **View images** opens the gallery from the first picture. It includes photos from tables and Wikipedia infoboxes.

When the article has several photos, the number at the top shows your position. Swipe sideways, tap a bottom arrow or press Left or Right to browse the photos in the loaded article. Tap the picture or press A to toggle 2× zoom. While zoomed, drag or use the D-pad to pan. Press B to return to the same passage.

**Direct JPEG and PNG links** open in the same viewer. You can also enter the address with **Open website**. The server must identify the response as `image/jpeg` or `image/png`. B returns to the previous screen. Viewing a picture leaves all four page history slots available.

**Hide images** in the page menu replaces previews with compact labels until you choose **Show images** or restart. You can still open individual pictures. Moving through the gallery with previews hidden waits for **Load image** before downloading another picture.

Visible previews and the current gallery picture load automatically, including pictures served by a different HTTPS host. This contacts those hosts directly. Image requests can follow up to four HTTPS redirects. The two most recent images stay in memory and are never saved to disk by the reader.

**Tap underlined text** to open its destination. You can tap any line of a wrapped link or a headline in a feed summary. Swiping across a link scrolls the page. Press B to return to the same position. For D-pad navigation, use the menu or A to open the link list.

**More stories** advances through the downloaded feed, up to 60 entries. On long articles, swipe left at the end or choose **Load more** in the menu to request another 512 KiB. If the server supports byte ranges and provides a strong ETag, the Dot can resume the download. Otherwise it downloads a longer copy from the beginning.

A supported single-field GET form on the same origin appears once at the top of the article. Tap the field to search. On long pages, scroll down one line to hide the field and see the article from its first line. Press A or use the site search action in the page menu to enter a query from any reading position. You can also use A to open links on pages without an input. Holding A opens the page menu.

B or Cancel immediately leaves the loading screen. An in-progress connection may need to finish before the next request starts. If loading fails, Retry repeats the request and Back lets you correct an entry.

### Type with the D-pad or touch

Use the keyboard icon beside Go to switch layouts. The simulator maps A to Enter or Space and B to Backspace.

- **QWERTY** fits all 26 letters on screen. Use the D-pad to move the highlight and A to enter a character. Left and Right wrap at the row ends. Up and Down keep your column across the shorter rows. The compact letter, number and symbol rows ignore taps. The larger shortcuts, keyboard switch and Go still accept touch.
- **Multi-tap** accepts both taps and D-pad input.

- Red B erases one character and exits when the field is empty. The back arrow exits immediately. Tap within the field to reposition the cursor. Switching layouts keeps the cursor in place.
- Select **www.** to insert the prefix. Search boxes put a space key in its place. Tap **.com** to insert it, or hold the key with touch or A for a list of 12 endings.
- On the keypad press **2** once for `a`, twice for `b` and three times for `c`. Wait 0.85 seconds or choose Next to type two letters on the same key. The bar under the address shows the time remaining.
- Use **1** for a dot, slash or hyphen. The star key changes case. The hash key switches to digits and then symbols. Press the star key to return to letters.

### Predictive search

Open **Settings → Keyboard**. Choose **English** or **Spanish**. **Download** uses the saved KodeOS Wi-Fi connection and selects that language on success. **Use** selects an installed dictionary offline. Each app remembers its own language and keypad mode. **Suggestions off** keeps the files available to both apps.

On the keypad, switch **Multi-tap** to **One tap** to press one key per letter. Choose a suggested word to insert it. **Next** cycles through more matches. Try `626262` in Spanish for **mañana** or `43556` in English for **hello**. Suggestions apply to web searches. Address entry and page forms keep their existing behavior.

Dot Browser and Sky Dot share the same files in `sd/dot_keyboard/` or `flash/dot_keyboard/`. Downloads prefer microSD and fall back to flash. **Move to SD** copies the active dictionary, verifies it and then removes the flash copy. Removing the card also makes that copy unavailable to the other app.

Each [dictionary](https://github.com/LuisMars/dot-keyboard/tree/main/dictionaries) contains 50,000 entries ranked from subtitles, including names, slang and adult language. Only the active language stays in memory. At startup the app checks for local files and verifies the selected dictionary before using it. **Weekly updates** is off by default. When enabled, the active language can update every seven days over an existing Wi-Fi connection while the app runs. Both apps share the latest verified revision. A failed update keeps the working copy.

Dot Browser keeps the original `dot_reader` app ID and storage so upgrades from Dot Reader retain your settings and favourites. Favourites include the full address, which can contain search terms. The device saves these, the keyboard, theme, text size, site language and search provider in the local `dot_reader` NVS namespace. The simulator uses local files in `build-sim/`. Tests use a temporary profile.

## Build and test

Both builds use the [pinned Dot Keyboard package](vendor/dot_keyboard-0.4.0.zip). It includes the source, tests, build scripts and static libraries for ESP32-P4 and the Linux x86-64 simulator. [The installer](tools/keyboard.py) verifies the package against [the recorded SHA-256](vendor/dot_keyboard.lock) and unpacks it offline. A separate library checkout is optional.

The simulator needs OpenSSL development headers (`libssl-dev` on Debian). It simulates downloads with the English and Spanish files from the pinned ZIP. Set `DOT_TYPING_STATE` to an existing absolute directory in both simulators to test sharing.

The default download directory is `https://raw.githubusercontent.com/LuisMars/dot-keyboard/main/dictionaries/`. For a custom host, serve the unmodified `en.dkw`, `es.dkw`, `en.meta` and `es.meta` directly over HTTPS. Build with `idf.py -DDOT_PACK_BASE=https://example.org/dictionaries/ build`. For offline installation copy the `dot_keyboard` folder from [the microSD bundle](https://github.com/LuisMars/dot-keyboard/releases/download/v0.4.0/dot-keyboard-sd.zip) to the card root.

To update the keyboard, build and test a new ZIP in Dot Keyboard, then run `python3 tools/keyboard.py --pin /path/to/dot_keyboard-X.Y.Z.zip --sha256 DIGEST` with its reviewed digest. Keep the matching ZIP and lock file together.

Activate ESP-IDF 6.1.1 in a Linux shell. The first build fetches [Kode SDK v0.1.5](https://github.com/kodediy/kode-sdk/tree/v0.1.5) and the components in [dependencies.lock](dependencies.lock). The first build or simulator launch also downloads [Wuffs](NOTICE.md) into `.deps/`. [The CMake script](tools/wuffs.cmake) pins the revision and checks its SHA-256 digest.

```bash
git clone https://github.com/LuisMars/dot-reader.git
cd dot-reader
idf.py build
cat build/flash_args
./simulator.sh --test
./simulator.sh --online
./simulator.sh --check-sites
```

The offline suite checks address entry, accents, URL resolution, short and long pages, size limits, inline link taps, repeated labels, wrapped links, history, list and article gestures, all 12 sizes, all 10 themes, saved settings, text reflow, nested emphasis, both keyboards, favourites, forms and loading more text. The long test preserved all 12,626 bytes. The offline image checks cover transparency, progressive JPEG, D-pad and touch zoom, panning, retry, oversized inputs and navigation during downloads. Gallery tests check Back, swipes, delayed downloads, cross-site images, table pictures and hidden previews. The online smoke test requests the four sample pages, both MDN photos, a W3C PNG through both viewer paths, Wikipedia lead photos in English and Spanish and the BBC Mundo feed and saves simulator frames under `build-sim/`. No test opens the USB port. The optional `--check-sites` test requests each site over HTTPS and checks that its first batch parses.

## Install on Kode Dot

**Check the flash plan first.** The only image in `build/flash_args` must be `0x1a00000 dot_reader.bin`. Stop if the address or image differs or another image is listed. Never erase flash. This would wipe KodeOS.

Use a free serial port. Replace `/dev/ttyACM0` with your port. The chip check restarts the Dot.

```bash
python -m esptool --chip esp32p4 -p /dev/ttyACM0 --after hard-reset chip-id
```

Confirm the chip is an ESP32-P4. Installation replaces the active test app. KodeOS can also remove other apps when storage is low. Check free space and keep backups before installing. Wait for KodeOS to finish installing the image before opening a console.

```bash
idf.py -p /dev/ttyACM0 flash
```

## Limits

- UTF-8 HTML and plain text, with basic Latin-1 fallback. The fonts cover Latin-1. The reader lays out two-column tables and breaks wider rows into header and value pairs. Complex markup can confuse reader mode.
- Up to four HTTPS redirects, 511 bytes per address, 2 MiB of source per page in four 512 KiB steps, 256 KiB of extracted text and 256 KiB of inline destination addresses per page. The separate Links menu lists up to 60 unique destinations. Only supported HTTPS destinations are interactive. Same-page fragments and JavaScript actions are skipped. The extractor holds the source in RAM and may shorten long articles. The browser requests uncompressed responses.
- Up to 60 distinct article images per page. JPEG and PNG files must fit within 512 KiB, 1,048,576 pixels, 4096 pixels per side and 3 MiB of decoder workspace. The cache keeps up to 768 pixels on the longest side. The reader skips small icons with declared dimensions under 24 px and uses available alternative text for unsupported formats such as WebP, SVG, AVIF and GIF.
- No JavaScript, media playback, cookies, sign-in or microSD page storage. Forms that require hidden parameters, multiple fields, JavaScript or POST are unsupported. Avoid entering sensitive information. History lasts only while the app runs.
