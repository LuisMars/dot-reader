# HTML reading checks

The [WHATWG element index](https://html.spec.whatwg.org/multipage/indices.html#elements-3) on 23 December 2026 lists 113 named HTML elements after expanding the heading levels. It also lists the SVG and MathML roots and an entry for autonomous custom elements. [The offline probes](../sim/elements.h) cover those 116 cases, using `dot-sample` as a custom element. The checks exercise text extraction, block boundaries, style markers, link destinations and search detection. Dot Browser does not implement a browser DOM or CSS.

Run `./simulator.sh --test` for the probes, [table checks](../sim/test.cpp) and [display tests](../sim/desktop.py). Use Guide → A → HTML5 Test Page for an online example.

## What appears in the reader

| Elements | Reader behaviour |
| --- | --- |
| `html body main article` | Select readable content. A prominent article can take priority over other sections. |
| `head title base link meta style` | Read the document title and check for supported encodings. Head content stays out of the article. Relative links use the final page URL. No stylesheet loading. |
| `header hgroup section address div p br hr wbr` | Text and block breaks, a visible rule for hr and single line breaks for br. The reader chooses its own wrapping points. |
| `h1 h2 h3 h4 h5 h6` | Title, section heading and one smaller heading style for levels 3 through 6. |
| `blockquote q cite` | Inset italic block with a contrasting stripe, inline quotation marks and italic citations. |
| `b strong em i dfn var` | Bold or italic. Nested emphasis is retained across soft wraps. |
| `mark code kbd samp pre` | Highlights and distinct code backgrounds. Preformatted blocks preserve newlines and collapse repeated spaces. |
| `s del u ins sub sup small` | Strike, underline, lowered or raised characters and smaller type. Font size is bounded by the available 18–40 px range. |
| `ul ol menu li dl dt dd` | Bullets, numbering, hanging indents and separated terms and descriptions. Nested lists do not gain additional levels of indentation. |
| `a` | Supported HTTPS links are tappable and listed separately. Page fragments and JavaScript actions are skipped. |
| `figure figcaption picture img` | Captions and inline JPEG or PNG from the fallback `img` element. Width-based `srcset` candidates target 384 px. The reader also supports `data-src` and `src`. Table rows keep the alt text and the gallery includes the pictures. Wikipedia’s first eligible image before the lead paragraph also appears above the article. |
| `table caption col colgroup thead tbody tfoot tr th td` | See the table checks below. |
| `form input search` | A simple same-origin GET search with one supported field can open a keyboard. |
| `details summary dialog button fieldset legend label meter progress optgroup option output select selectedcontent textarea` | Static text, including summaries and expanded details when present. No native controls or interaction. |
| `abbr bdi bdo data span time ruby rt rp` | Inline text without special direction, date, data or ruby layout. |
| `audio canvas map object video` | Available fallback text. No audio, canvas rendering, image maps, plugins or video. |
| `area embed source track` | No media or image-map actions. |
| `noscript slot`, custom elements | Available text children. Scripts and shadow DOM are not run. |
| `nav aside footer script template iframe datalist` | Omitted from ordinary article text. Link indexing is separate, so navigation links may remain in Links. Embedded article metadata can provide fallback prose. |
| `svg math` | SVG drawings are skipped. MathML can yield linear text without mathematical layout. |

## Table checks and limitations

Short unstyled two-column rows use a grid. Long or linked rows wrap as label and value text to keep the link tappable. Wider tables use column headings as labels. A larger table can still hit the page text limit. The parser caches up to 64 column headings and keeps subsequent values in reading order. Section tags and column declarations do not set widths or repeat headers.

The tests cover a caption, headings, accented names, multiple row groups, adjacent tables, 20 columns, long text and links inside cells. A separate case checks that text survives `rowspan` and `colspan`. The reader flattens those spans and does not reconstruct merged cells. Nested tables and complex header relationships can lose structure.

![Simulator samples in Black with a quote and formatting, a compact table, a wider table and a linked cell](styles.png)
