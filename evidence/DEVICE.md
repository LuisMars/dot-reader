# Dot Browser hardware tests

## 00.00.18 with Dot Keyboard 0.4.0

On 23 December 2026 an ESP32-P4 revision 3.2 ran the 4,183,104-byte image at `0x1a00000`. Its SHA-256 was `2b8b8c9631ecd7d15507858036aef87fc282fade915985008cbd79ad9c03e997`. The fast flash failed verification. The automatic full rewrite verified successfully. The first console session timed out during installation. A fresh connection confirmed the `kode dot_reader 00.00.18` banner.

The Dot started with both dictionaries marked **Download**. A selected English and the D-pad and A selected Spanish on a later boot. The Dot downloaded each over Wi-Fi to microSD. English stayed active after restart, with a byte-identical settings screenshot. Spanish and One tap also survived a restart. Switching back to English used the installed copy.

| Web search keys | First suggestion | Live result |
|---|---|---|
| Spanish `626262` | mañana | The search field retained ñ. Ten results included Wiktionary, RAE and Spanish Wikipedia. |
| English `43556` | hello | Ten results included the Wikipedia entry for the song. |

With One tap active for search, address entry still used multi-tap. The keypad entered `j`, QWERTY and the D-pad extended it to `jqw`, and B removed the last letter. Returning to the keypad preserved `jq`. All four heap samples reported zero failed allocations.

One startup logged an SD write CRC error. During the second download KodeOS logged a failed directory creation for the existing dictionary folder. Both files subsequently loaded from the card. The initial console output was incomplete, so the test could not establish whether KodeOS evicted any apps. Console events drove touch and buttons on the device. Captures stayed private. The test ended on Home with both dictionaries installed, multi-tap selected, suggestions off and weekly updates off.

## 00.00.17

On 23 December 2026 an ESP32-P4 revision 3.2 ran Dot Browser from commit `ed787f5`. The app ID remains `dot_reader`. The single 4,161,600-byte image at `0x1a00000` had SHA-256 `e9792fe40ca0ee24a38ddda7d4f4e7cc7922efeb62dfd85c048aa0d13882ba60`. Fast flash verification failed. The automatic full rewrite verified successfully. A fresh console connection confirmed the exact version banner and the Dot Browser home screen.

The Dot fetched the MDN image demo over Wi-Fi. Its 800 × 464 and 480 × 320 JPEGs opened in the gallery. The D-pad zoomed and panned the first photo and moved to the second. A swipe back restored the first screenshot byte for byte. B restored the same reading position. The direct W3C PNG opened at 72 × 48 and B returned to the selected link.

The multi-tap keypad entered `en.wikipedia.org/wiki/Red_panda`. The article loaded its 250 × 166 lead photo automatically from Wikimedia. The gallery reported 20 items. Right displayed the conservation graphic and Left restored the first image. Returning to the article and hiding and restoring images both reproduced the original article screenshot byte for byte. Dark labels on the conservation graphic were hard to read against the Black theme.

Switching to QWERTY, entering `qw` with the D-pad and pressing B left `q`. Switching back to multi-tap preserved the letter. Reopening the editor showed the original keypad. Guide displayed the quotation, highlights, strikethrough, tables and accented text. Left restored the prior Guide page byte for byte.

After a restart the keypad matched the original screenshot. Two further cycles opened both MDN photos and the direct W3C logo. All six captures matched their respective originals. After returning from the PNG, free heap was 30,494,259 bytes on the first cycle and 30,492,855 on the second. Both samples showed 278,047 bytes of free internal memory and zero failed allocations. This was a short test. The browser finished on its original home screen.

The USB console supplied touch and button events. Screenshots remained local. This run did not verify the separate KodeOS launcher icon or physical touch comfort. KodeOS warned about the C5 radio version during startup, although the live requests above succeeded. On a device short of app space, installing the browser can evict other apps without keeping a copy.

## Earlier Dot Reader builds

On 22 December 2026, an ESP32-P4 revision 3.2 ran Dot Reader over its own Wi-Fi connection. The USB console supplied button events and captured the display. The firmware fetched and parsed each page on the Dot. The host simulator was separate.

## 00.00.11

On 23 December 2026 the single image at `0x1a00000` contained 4,032,048 bytes. SHA-256 was `0ad8d1a73d098f00a88fc85a5e90fec6985db66b44808fc7822e1c7848e92a65`. The ESP32-P4 verified the write.

On the Dot, Guide → A opened four links. The [HTML5 Test Page](https://cbracco.github.io/html5-test-page/) loaded over Wi-Fi and showed the heading examples. Right advanced through the remaining heading levels and Left restored the first screenshot byte for byte. The Dot also loaded [A Short Classless Article](https://classless.de/). Its captures showed body text, italic emphasis and wrapped underlined links. The test ended on Home.

The desktop parser found headings, lists, quotations, captions and table rows on both pages. The [simulator samples](reading.png) cover paragraph spacing, list alignment, captions, quotes and code. Regression tests also opened a link on the continuation line of a list item, returned to the same layout, checked the JSON article fallback and exercised all 40 directory destinations over HTTPS.

## 00.00.10

On 23 December 2026 the single image at `0x1a00000` contained 4,029,552 bytes. SHA-256 was `469eab83faae9ab2a2aef3e84b153cd4087b0b13a0f4156d302ac9fbab9d6977`. The ESP32-P4 verified the write.

The Dot kept Black and 32 px text through the update. The only change in the first Guide screenshot was the scroll indicator after adding instructions. Console taps and D-pad presses switched between All (40), English (20) and Español (20). After restarting, the Spanish list matched the earlier capture byte for byte. Switching back to All restored the original list. NPR News loaded ten stories over Wi-Fi.

The desktop simulator checked the Black default, saved choices, invalid settings, language changes and favourites. A live check retrieved and parsed the first batch from all 40 entries. This covers the directory destinations, not every linked article.

## 00.00.01

Recompiling all five app sources produced the same 2,252,000 bytes as the first build. SHA-256 was `f2fb30ab1d898a0a45e5bf4895607537133b1afbf98912b97c686e3145e08782`. The flash plan contained one image at `0x1a00000`. The installer verified the written data.

- Captured Home, the guide, the next page and its link list.
- Opened Example Domain through a link in the guide. The Dot displayed the article text.
- Opened the Hacker News shortcut. The Dot displayed 30 headlines with destination domains.
- Reopened the console, checked the address screen, repeated the guide test and returned via Back. The before and after screenshots matched byte for byte for the reading position, link list, Example Domain and Home.

Screenshots and USB logs stay in the local build directory. These tests cover software input events and screen output. They do not measure physical key feel, touch sensitivity, battery life or peak heap usage.

## 00.00.02

The multi-tap keypad build was 2,235,024 bytes. SHA-256 was `4e4e68eb2eee2fa803168b8588b6370ed6f56aed8006456c3242e4a69d8abcba`. The update used the same single app image address and the installer verified its write.

- Opened the keypad, spelled `example` with the D-pad and A, selected **.com** and moved to **Go**. A screenshot confirmed the address before submission.
- Pressed A to load Example Domain over HTTPS, then B to return to Home. Both screenshots matched the earlier hardware run exactly. All 68 button press and release commands were acknowledged.
- The simulator separately exercised touch, repeated letters, the timeout, **Next**, backspace, case, numbers and symbols. The physical touchscreen was not tested.

## 00.00.03 and 00.00.04

On 23 December 2026 the Dot displayed the theme picker, Paper and Ocean, both keyboards, the domain picker and accented table cells. Ocean persisted across restarts. On version 00.00.04, the first directory page included both Wikipedia editions, Kode Dot and Kode Docs. The Dot loaded kode.diy, English Wikipedia with its search field and 34 BBC Mundo headlines with Spanish summaries.

The 00.00.04 gesture build was 2,285,776 bytes. SHA-256 was `b7a61a42a2a4210669099348cc87634c811813554f5f9568e0beaf4eeb4789a5`. The flash plan contained only `dot_reader.bin` at `0x1a00000`. The installer verified the written data. The test used the Kode USB console to send touch and button events to the physical device.

The separate desktop test obtained readable content from all 20 directory entries. A 1,809,031-byte Wikipedia article produced 56,120, 124,666, 162,986 and 179,139 bytes of text as each 512 KiB step was added. This checks the parser across successive chunks. It does not measure network transfer or peak memory on the device.

- Saved Kode Docs as a temporary favourite. After restarting, the favourites screenshot matched byte for byte. Removed the test entry and verified that the list was empty.
- On the first run, a short upward swipe advanced farther than expected. Two repeat runs passed, including a replay of the original sequence. The cause of the first discrepancy remains unknown.
- On the replay, a 36-pixel upward swipe matched Down by one line. A 230-pixel left swipe matched Right by one page. Up and both reverse swipes returned to the starting screen. All comparisons used identical PNG bytes. The device was left on Home with the USB port released. Physical finger feel remains untested.

## 00.00.05

On 23 December 2026 the single image at `0x1a00000` contained 2,752,304 bytes. SHA-256 was `12cef5989bb8f60f85ce7aedacd68f129ac57ea01e67876e6e6734d57220276a`. The ESP32-P4 installer verified the written data. The tests below used console input and physical display captures.

- Opened the guide and changed Medium to Large using the top-right menu. The screen showed bold and italic phrases, rewrapped text and a table at Large.
- Swiped up on the guide's two links. Focus moved to CNN Lite without opening it. Loaded BBC Mundo over Wi-Fi and swiped from story 1 to 2 of 34. Four stories fit on screen. The summary preserved Spanish accents.
- The first Popular sites run had extra screen changes between injected commands. Its screenshots were insufficient to isolate the effect of each gesture.

The desktop suite checked vertical row movement, horizontal paging, short lists, scrolling across rows without activating them, tapping after a drag, six temporary favourites, feed entries beyond the first twelve, all three text sizes and reflow. The parser processed all four parts of the Wikipedia test including emphasis markers. The full article yielded 187,309 bytes of formatted text.

On the repeat run, the console verified Home and the starting Popular sites screen before issuing gestures. A 40-pixel drag within the first button moved Wikipedia ES to the top without opening a website. The reverse drag restored the original screenshot. A left swipe matched the D-pad Right screenshot byte for byte. The guide after restart matched its previous Large screenshot. The Dot was left on Home with Large selected and the USB port free.

## 00.00.06

On 23 December 2026 the single image at `0x1a00000` contained 2,752,096 bytes. SHA-256 was `cdb978a3461a08941bd7117b085c860f912de6bf6ff835e3a0aea9caac349ae4`. The ESP32-P4 installer verified the written data.

The simulator passed the compact QWERTY checks for row wrapping, vertical column alignment, typing, red B deletion, case, digits and search input. The three compact rows use the D-pad and A. Large controls and the multi-tap keypad still support touch.

On the Dot, USB console taps over Q and P left the keyboard screenshot unchanged. Left wrapped from Q to P. Down twice and Up twice restored the P screenshot byte for byte. D-pad and A entered `plm`, B deleted it, and the uppercase and number layouts both fit. The console entered and erased zero and returned to Home. The port and token were released.

## 00.00.07

On 23 December 2026 the single image at `0x1a00000` contained 2,753,664 bytes. SHA-256 was `28a09c29e63e77d4bcbe8b49e98537e8f7f3dfc8cd0cb3ede80b0094af516dd1`. The ESP32-P4 installer verified the written data.

The simulator followed links with the same label but different destinations, tapped the second line of a wrapped link and opened a feed headline from the summary. Swiping vertically or horizontally on an underlined label did not open a website. Parser tests covered nested emphasis, linked table cells, unsuitable destinations and links beyond the first 60. The full Wikipedia Spain article yielded 1,341 distinct inline destinations in the desktop parser.

On the Dot the USB console swiped up starting on the underlined Example Domain link in Guide. The article moved one line. Up restored the starting screenshot. A tap on the link opened Example Domain over Wi-Fi. Back returned to the original screen byte for byte. Tapping the corresponding row in Links opened the same website, with a matching screenshot. The port and token were released.

## 00.00.08

On 23 December 2026 the single image at `0x1a00000` contained 4,013,440 bytes. SHA-256 was `9560623d6090688b9f5fb640517c40dd330eb3dedce4f849213acab416562021`. The ESP32-P4 installer verified the written data.

The simulator rendered 12 distinct article layouts from 18 through 40 px, reopened every saved size and read the earlier three settings at their original sizes. Tests covered hiding the search field with a swipe or Down, returning with Up, opening search with A or the page menu, and preserving the first text line across size changes while search was offscreen.

The physical Dot showed its earlier 34 px setting. The guide was tested at 40 px and restored to 34 px. The restored screenshot was identical to the guide on 00.00.07. On English Wikipedia, Down moved the search field out of view, leaving the first title visible. Up exactly restored the original screenshot. A swipe starting on the search field matched Down. A opened the Wikipedia search keyboard while the field was offscreen. The first console run ended before the return screenshot.

One follow-up Wikipedia connection failed during the TLS handshake. On retry the Dot loaded Wikipedia, opened search with A and returned with B. The before and after reading screenshots matched byte for byte. The Dot was left on Home with 34 px selected and the USB token free.

## 00.00.09

On 23 December 2026 the single image at `0x1a00000` contained 4,014,336 bytes. SHA-256 was `d55babc81bdb27dec3502cd8e209fa350b5b120ad74cef845878c792de2c0631`. The ESP32-P4 installer verified the written data.

The simulator rendered the [same passage in ten themes](themes.png), confirmed exact black and white background pixels and reloaded all ten choices from the temporary profile. The suite also exercised D-pad selection, swipes, touch, cancel and keyboard layouts. A separate contrast calculation using the RGB565 palette values gave 21 to 1 for regular body text against the page in both monochrome themes. This is a calculation from the digital colours, not a physical measurement of the display.

The hardware captures show the picker and both new monochrome themes. USB console input selected Black by touch and White with the D-pad. Screenshot samples in the reading area were pure black and pure white. After restoring Ocean, the guide matched the original 34 px screenshot byte for byte. The Dot was left on Home with the port and token free.
