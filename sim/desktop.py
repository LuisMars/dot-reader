# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the Dot Browser UI and parser with a desktop display and HTTPS transport."""
from concurrent.futures import ThreadPoolExecutor
from ctypes import CDLL, c_void_p, c_char_p, c_size_t, c_int, c_bool, create_string_buffer, string_at
from http.client import HTTPSConnection, HTTPException
from pathlib import Path
import os
import tempfile
import hashlib
import sys
import time
from urllib.parse import urlsplit

out = Path(__file__).resolve().parents[1] / "build-sim"
device = CDLL(str(out / "device.so"))
device.tick.restype = c_void_p
device.pending.restype = c_char_p
device.resolve_url.restype = c_bool
device.deliver.argtypes = [c_char_p, c_char_p, c_size_t, c_int]
device.touch.restype = device.ui_key.restype = device.device_start.restype = device.deliver.restype = None
device.site_at.argtypes=[c_int]
device.site_at.restype=c_char_p  # Link starts with the URL buffer.
if "--test" in sys.argv or "--online" in sys.argv or "--check-sites" in sys.argv:
    state = tempfile.TemporaryDirectory()
    os.environ["DOT_READER_STATE"] = state.name
    os.environ["DOT_TYPING_STATE"] = state.name
    for option in ("DOT_TYPING_SERVER", "DOT_TYPING_SD", "DOT_TYPING_OFFLINE"):
        os.environ.pop(option, None)
device.ui_button.restype = None
device.device_start()
keys = {"Left": 2, "Right": 3, "Up": 0, "Down": 1, "Return": 4, "space": 4, "BackSpace": 5}
HTML, PLAIN, IMAGE = range(3)  # sim/device.c response types


def fetch(url, picture=False):
    try:
        for _ in range(5):
            parts = urlsplit(url.decode("ascii"))
            conn = HTTPSConnection(parts.hostname, parts.port, timeout=4 if picture else 7)
            try:
                path = parts.path + ("?" + parts.query if parts.query else "")
                conn.request("GET", path, headers={"User-Agent": "DotBrowser/0.1 (Kode Dot)",
                                                   "Save-Data": "on", "Accept": "image/jpeg, image/png" if picture else "text/html, text/plain, application/xhtml+xml, application/rss+xml, application/xml, text/xml, image/jpeg, image/png"})
                response = conn.getresponse()
                if response.status in (301, 302, 303, 307, 308):
                    buf = create_string_buffer(512)
                    if not device.resolve_url(url, response.getheader("Location", "").encode(), buf):
                        raise ValueError("Invalid HTTPS redirect.")
                    url = buf.value
                    continue
                if response.status != 200:
                    raise ValueError(f"HTTP {response.status}")
                mime = response.headers.get_content_type()
                if response.getheader("Content-Encoding", "identity").lower() != "identity":
                    raise ValueError("Compressed responses are unsupported.")
                if mime in ("image/jpeg","image/png"):
                    limit=512*1024
                    if device.batch_limit()>limit:
                        raise ValueError("The page changed. Reload it to continue.")
                    if response.length and response.length>limit:
                        raise ValueError("Image exceeds 512 KiB.")
                    data=response.read(limit+1)
                    if len(data)>limit:
                        raise ValueError("Image exceeds 512 KiB.")
                    if response.length:
                        raise ValueError("Incomplete download.")
                    return url,data,len(data),IMAGE
                if picture or mime not in ("text/html", "text/plain", "application/xhtml+xml", "text/xml", "application/rss+xml", "application/xml"):
                    raise ValueError("Open a text, HTML, JPEG or PNG address.")
                body = response.read(device.batch_limit()+1)
                if response.headers.get_content_charset() in ("iso-8859-1", "windows-1252"):
                    body = body.decode("cp1252", "replace").encode()
                return url, body, len(body), PLAIN if mime=="text/plain" else HTML
            finally:
                conn.close()
        raise ValueError("Too many redirects.")
    except (OSError, ValueError, HTTPException) as error:
        return None, str(error).encode()[:120], 0, False


if "--check-sites" in sys.argv:
    device.check_site.argtypes = [c_char_p, c_char_p, c_size_t, c_int]
    sites = [device.site_at(i) for i in range(device.site_count())]
    failures = 0
    with ThreadPoolExecutor(max_workers=4) as workers:
        for site, response in zip(sites, workers.map(fetch, sites)):
            url, body, size, plain = response
            count = device.check_site(*response) if url and plain!=IMAGE else -1
            if count < 0:
                failures += 1
                print("FAIL", site.decode(), "Unreadable first batch" if url else body.decode(errors="replace"))
            else:
                print("OK", site.decode(), size, "bytes,", count, "links")
    print(len(sites)-failures, "of", len(sites), "sites passed")
    sys.exit(int(bool(failures)))


def image(ms=60):
    data = device.tick(ms)
    if data:
        return b"P6\n410 502\n255\n" + string_at(data, 410 * 502 * 3)


def tap(x, y):
    device.touch(x, y, 1)
    device.touch(x, y, 0)
    return image()


def press(name):
    device.ui_key(keys[name])
    return image()


def save(name, frame):
    assert frame
    (out / (name + ".ppm")).write_bytes(frame)


def swipe(x, y, dx, dy):
    frame = None
    for i in range(9):
        device.touch(x+i*dx//8,y+i*dy//8,1)
        frame = image(40) or frame
    device.touch(x+dx,y+dy,0)
    return image() or frame


def hold_a():
    device.ui_button(4, True)
    frame = image(720)
    device.ui_button(4, False)
    return frame


def feed(body):
    data = body.encode()
    assert device.pending()
    device.deliver(device.pending(), data, len(data), 0)
    return image()


def check_images():
    # Deterministic RGBA strips with an opaque blue, half-alpha red and a clear band.
    import struct
    import zlib
    def chunk(tag, data):
        return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))
    def png(width, height):
        header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
        row = b"\0" + b"\x28\x90\xef\xff"*200 + b"\xfa\x00\x00\x80"*200 + bytes(800)
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR",header) +
                chunk(b"IDAT",zlib.compress(row*height)) + chunk(b"IEND",b""))
    def deliver(data):
        assert device.pending_image() and device.batch_limit()==524288
        device.deliver(device.pending(),data,len(data),0)
        return image()
    def sample(src):
        tap(160,129)
        return feed(f'<article><h1>Colours</h1><img src="{src}" alt="Three bands"><p>After the picture.</p></article>')
    directory=tap(150,355)
    data=png(600,340)
    loading=sample("/bands.png")
    assert device.pending()==b"https://en.wikipedia.org/bands.png",device.pending()
    inline=deliver(data)
    save("bands",inline)
    assert inline!=loading and inline.count(bytes.fromhex("2890ef"))>5000
    full=tap(152,226)
    save("bands-full",full)
    assert full.count(bytes.fromhex("2890ef"))>inline.count(bytes.fromhex("2890ef"))
    rgb=full.split(b"\n",3)[3]
    for x,expected in [(70,bytes.fromhex("2890ef")),(200,b"\x7d\0\0"),(320,bytes(3))]:
        pos=3*(250*410+x)
        assert all(abs(a-b)<=1 for a,b in zip(rgb[pos:pos+3],expected))
    zoom=press("Return")
    assert zoom!=full and press("Left")!=zoom
    assert swipe(120,240,150,0)!=zoom
    assert press("Return")==full
    assert press("BackSpace")==inline and not device.pending()
    # The menu provides the same viewer and a compact alternative.
    hold_a()
    for _ in range(2): press("Down")
    assert press("Return")==full
    assert press("BackSpace")==inline
    hold_a()
    for _ in range(3): press("Down")
    hidden=press("Return")
    assert bytes.fromhex("2890ef") not in hidden
    hold_a()
    for _ in range(3): press("Down")
    assert press("Return")==inline
    assert press("BackSpace")==directory
    remote=sample("https://cdn.example.org/test.jpg")
    save("external",remote)
    assert device.pending()==b"https://cdn.example.org/test.jpg"
    tap(152,226)
    error=deliver(b"not an image")
    save("broken",error)
    press("BackSpace")
    tap(152,226)
    jpeg=(Path(__file__).parent/"fixtures"/"progressive.jpg").read_bytes()
    restored=deliver(jpeg)
    save("progressive",restored)
    rgb=restored.split(b"\n",3)[3]
    assert len({rgb[3*(y*410+200)] for y in range(150,360)})>100 and restored!=error
    press("BackSpace")
    assert press("BackSpace")==directory
    for i,bad in enumerate([data[:80],png(600,1800),png(5000,10),data.ljust(524289,b"0")]):
        sample(f"/bad{i}.png")
        failed=deliver(bad)
        assert not device.pending() and bytes.fromhex("2890ef") not in failed
        assert press("BackSpace")==directory
    # Back while loading, then start a page request before the photo returns.
    sample("/late.png")
    assert press("BackSpace")==directory
    tap(153,277)
    assert device.pending_image()
    deliver(data)
    assert not device.pending_image() and device.pending()==b"https://kode.diy/"
    feed("<article>Next page</article>")
    press("BackSpace")  # Directory now highlights Kode.
    press("BackSpace")
    print("PNG alpha, progressive JPEG, zoom, panning, cache, external images, retry, limits and delayed delivery passed")
    check_gallery(data,jpeg)


def check_gallery(png,jpeg):
    def respond(data, url=None):
        assert device.pending()
        device.deliver(url or device.pending(),data,len(data),IMAGE)
        return image()

    directory=tap(150,355)
    tap(160,129)
    feed("""<article><h1>Gallery</h1>
        <img src="/first" alt="Sea and sky">
        <img src="https://photos.example.org/second" alt="From another site">
        <img src="/third.jpg" alt="Landscape">
        <a href="/original">Full picture</a></article>""")
    assert device.pending_image() and device.pending().endswith(b"/first")
    article=respond(png)
    first=tap(155,226)
    assert first!=article and press("Left")==first
    loading=swipe(285,240,-170,0)
    assert loading!=first and device.pending()==b"https://photos.example.org/second"
    assert tap(73,440)==first
    assert press("Right")==loading
    assert device.pending()==b"https://photos.example.org/second"
    # Move off the second photo while it downloads. Its late arrival must
    # not replace the third, or leave the third waiting indefinitely.
    tap(331,440)
    respond(png)
    assert device.pending()==b"https://en.wikipedia.org/third.jpg"
    third=respond(jpeg)
    assert press("Right")==third and not device.pending()
    zoom=press("Return")
    assert zoom!=third and swipe(285,240,-170,0)!=third and not device.pending()
    assert press("Return")==third
    second=swipe(115,230,150,0)
    assert second!=third and second!=loading and not device.pending()
    save("gallery-second",second)
    press("BackSpace")
    assert device.pending().endswith(b"/first")  # two-entry cache
    assert respond(png)==article

    # Direct image navigation uses the final URL and returns to the same link.
    links=press("Return")
    press("Return")
    assert device.pending().endswith(b"/original") and not device.pending_image()
    direct=respond(jpeg,b"https://pictures.example.net/view?id=42")
    save("direct-image",direct)
    assert direct!=links and not device.pending()
    assert press("Return")!=direct and tap(340,64)==direct
    assert press("BackSpace")==links
    press("Return")
    problem=respond(png[:80])
    assert problem!=direct and not device.pending()
    press("Return")
    assert device.pending().endswith(b"/original")
    assert press("BackSpace")==links
    press("Return")
    respond(jpeg)  # discard the cancelled answer and start the queued one
    assert device.pending().endswith(b"/original")
    assert respond(jpeg,b"https://pictures.example.net/view?id=42")==direct
    assert press("BackSpace")==links
    assert press("BackSpace")==article
    assert press("BackSpace")==directory
    # No article history exists when the first response is a picture.
    tap(160,129)
    root=respond(png)
    assert root.count(bytes.fromhex("2890ef"))>5000
    assert swipe(270,230,-130,0)==root
    assert press("BackSpace")==directory
    # A gallery can be opened from a table with no visible inline photo.
    tap(160,129)
    table=feed('<article><table><tr><td>Report</td><td><img src="//cdn.org/plot.png" alt="Plot"></td></tr></table></article>')
    assert not device.pending()
    hold_a()
    for _ in range(2): press("Down")
    press("Return")
    assert device.pending()==b"https://cdn.org/plot.png"
    respond(png)
    assert press("BackSpace")==table
    assert press("BackSpace")==directory
    # Hidden previews must stay opt-in when changing image hosts.
    tap(160,129)
    feed("""<article><h1>Hidden</h1><img src="/hidden1" alt="One">
            <img src="https://photos.example.org/hidden2" alt="Two"></article>""")
    respond(png)
    hold_a()
    for _ in range(4): press("Down")  # Includes Next page while previews are large.
    hidden=press("Return")
    tap(166,198)
    press("Right")
    assert not device.pending()
    tap(200,302)
    assert device.pending().endswith(b"/hidden2")
    respond(jpeg)
    assert press("BackSpace")==hidden
    hold_a()
    for _ in range(3): press("Down")
    press("Return")
    assert press("BackSpace")==directory
    press("BackSpace")
    # Enter a domain without a file extension. The MIME type decides the view.
    for _ in range(3): home=press("Up")
    press("Return")
    tap(205,183)
    tap(86,441)
    tap(324,443)
    assert device.pending()==b"https://a.com/" and not device.pending_image(),device.pending()
    assert respond(jpeg)!=home
    assert press("BackSpace")==home and not device.pending()
    print("Gallery navigation, automatic CDN loading, hidden previews, delayed loads, direct images, retry and Back passed")


def check_live_photos():
    for index,width in enumerate((800,480)):
        for _ in range(10):
            if device.pending_image(): break
            press("Right")
        assert device.pending_image() and f"{width}w.jpg".encode() in device.pending(),device.pending()
        result=fetch(device.pending(),True)
        assert result[0],result[1][:120]
        print(result[0].decode(),result[2],"bytes")
        device.deliver(*result)
        inline=image()
        save(f"photo{index}",inline)
        full=tap(170,215)
        save(f"expanded{index}",full)
        # Photos have thousands of distinct colours, far more than a status label.
        rgb=full.split(b"\n",3)[3]
        assert len(set(zip(rgb[0::3],rgb[1::3],rgb[2::3])))>4000
        save(f"zoom{index}",press("Return"))
        assert press("BackSpace")==inline and not device.pending()


def check_live_png():
    # A controlled page with an external PNG and a same-origin redirect.
    tap(150,355)
    tap(160,129)
    feed('<article><h1>W3C</h1><img src="https://www.w3.org/Icons/w3c_home.png" alt="W3C logo"></article>')
    assert device.pending_image() and device.pending()==b"https://www.w3.org/Icons/w3c_home.png"
    result=fetch(device.pending(),True)
    assert result[0] and result[1][:4]==b"\x89PNG",result[1][:120]
    print(result[0].decode(),result[2],"bytes")
    device.deliver(*result)
    image()
    frame=tap(165,222)
    save("live-png",frame)
    assert frame.count(bytes.fromhex("ffffff"))>4000
    for _ in range(3): press("BackSpace")


def check_live_wikipedia():
    tap(150,355)
    for name,url in [("en",b"https://en.wikipedia.org/wiki/Red_panda"),
                     ("es",b"https://es.wikipedia.org/wiki/Ailurus_fulgens")]:
        tap(160,129)
        page=fetch(url)
        assert page[0],page[1][:120]
        device.deliver(*page)
        image()
        assert device.pending_image() and b"wikimedia.org/" in device.pending(),device.pending()
        photo=fetch(device.pending(),True)
        assert photo[0] and photo[3]==IMAGE,photo[1][:120]
        device.deliver(*photo)
        inline=image()
        save("wiki-"+name,inline)
        rgb=inline.split(b"\n",3)[3]
        assert len(set(zip(rgb[0::3],rgb[1::3],rgb[2::3])))>4000
        save("wiki-"+name+"-viewer",tap(180,245))
        assert press("BackSpace")==inline and not device.pending()
        press("BackSpace")
        print(url.decode(),"lead image loaded automatically,",photo[2],"bytes")
    press("BackSpace")


def check_style_matrix():
    # Keep the fixture long enough to cross a page even at 18 px.
    from hashlib import sha256
    body="""<article><h2>Reading styles</h2>
        <blockquote><p><b>Every page</b> is a new beginning.</p></blockquote>
        <p>Use <kbd>A</kbd> to follow a <a href="/ridge">link</a>.
        Look for <mark>highlights</mark> and <del>edits</del>.</p><hr>
        <table><caption>Morning departures</caption><tr><th>City</th><th>Time</th></tr>
        <tr><td>León</td><td>09:20</td></tr><tr><td>Ávila</td>
        <td><a href="/p">The later train has a different platform.</a></td></tr></table>
        <p>H<sub>2</sub>O and x<sup>2</sup> <small>in small type</small></p>
        <p>The next train leaves later this evening. Check the station map for a different
        platform before you leave. Look for the information desk just beyond the ticket
        office if you need directions. Please bring your ticket and arrive in time to
        find the right platform.</p></article>"""
    theme=c_int.in_dll(device,"theme")
    size=c_int.in_dll(device,"text_size")
    screens=set()
    tap(150,355)
    for t in range(10):
        for j in range(12):
            theme.value=t
            size.value=j
            tap(148,130)
            frames=[feed(body)]
            screens.add(sha256(frames[0]).digest())
            for _ in range(12):
                new=press("Right")
                if not new or new==frames[-1]: break
                frames.append(new)
            assert 1<len(frames)<12,(t,j,len(frames))
            for frame in reversed(frames[:-1]):
                assert press("Left")==frame,(t,j)
            press("BackSpace")
    assert len(screens)==120
    device.library_init()
    press("BackSpace")
    print("120 distinct layouts and page returns verified")


def check_layout():
    tap(155,350)
    def sample(name,markup):
        tap(160,129)
        frame=feed("<article>"+markup+"</article>")
        save(name,frame)
        return frame
    quotes=sample("quotes",
             '<h2>Reading styles</h2><blockquote><p><strong>Every page</strong> is a new '
             'beginning.</p></blockquote><p>Use <kbd>A</kbd> to follow a <a '
             'href="/ridge">link</a>. Look for <mark>highlights</mark> and '
             '<del>edits</del>.</p><hr><p>H<sub>2</sub>O and x<sup>2</sup> <small>in small '
             'type</small></p>')
    for rgb in ("33284c","c3acff","7ad8ff","ffcf84"):
        assert bytes.fromhex(rgb) in quotes
    press("BackSpace")
    grid=sample("grid",
             '<h2>Train times</h2><table><caption>Morning '
             'departures</caption><thead><tr><th>City</th><th>Time</th></tr></thead><tbody><tr><td>León</td><td>08:20</td></tr><tr><td>Sevilla</td><td>09:10</td></tr><tr><td>Ávila</td><td><a '
             'href="/new">Check times</a></td></tr></tbody></table>')
    press("BackSpace")
    wide=sample("wide",
             '<h2>Train '
             'times</h2><table><tr><th>City</th><th>Time</th><th>Platform</th></tr><tr><td>León</td><td>08:20</td><td>3</td></tr><tr><td>Córdoba</td><td>09:00</td><td>12</td></tr></table>')
    press("BackSpace")
    wrapped=sample("wrapped",
             '<h2>Station '
             'notes</h2><table><tr><th>Stop</th><th>Details</th></tr><tr><td>Córdoba</td><td>Leave '
             'via the south entrance.</td></tr><tr><td>León</td><td><a href="/platform">Use the '
             'lift for platforms 2 and 3.</a></td></tr></table>')
    # The second line of a linked cell remains tappable after wrapping.
    tap(140,337)
    assert device.pending()==b"https://en.wikipedia.org/platform",device.pending()
    feed("<article>Platform directions</article>")
    assert press("BackSpace")==wrapped
    press("BackSpace")
    assert grid!=wide
    essay=sample("essay","<h1>A winter walk</h1><p>We set out before <em>sunrise</em>. "
                 "The frost was still on the pines.</p><blockquote>A robin sang in the quiet "
                 "between our steps.</blockquote><h2>The trail</h2><p>The stream was clear.</p>")
    assert press("Right")!=essay
    assert press("Left")==essay
    press("BackSpace")
    items=sample("items","<h2>On the trail</h2><ol><li><p>Take the <strong>north path</strong> just "
                 "before the bridge.</p></li><li>Follow the river to the <a href='/ridge'>ridge trail</a>.</li>"
                 "</ol><h3>Pack light</h3><ul><li>Water and a warm layer</li><li>A map</li></ul>")
    tap(108,298)
    assert device.pending()==b"https://en.wikipedia.org/ridge"
    feed("<article>Trail map</article>")
    assert press("BackSpace")==items
    press("BackSpace")
    sample("captions","<h1>Río arriba</h1><p>La niebla se levanta sobre el río.</p>"
           "<figure><figcaption>León, al amanecer</figcaption></figure>"
           "<p>Busca la señal <mark>Ruta 3</mark> en la entrada del bosque.</p>")
    press("BackSpace")
    sample("code","<h2>Quick start</h2><p>Use <code>idf.py build</code> to compile.</p>"
           "<dl><dt>Tip</dt><dd>Press <strong>A</strong> to select.<br>Press <strong>B</strong> to go back."
           "</dd></dl><p>Read the <a href='/manual'>full guide</a>.</p>")
    press("BackSpace")
    press("BackSpace")
    print("Structured page layouts, list link taps and page restoration passed")


def check_languages():
    device.language_name.restype=c_char_p
    device.compact_address.restype=c_char_p
    device.save_site_language.restype=c_bool
    def urls():
        rows=[device.site_at(i) for i in range(device.site_count())]
        assert rows and len(set(rows))==len(rows)
        assert all(url.startswith(b"https://") for url in rows)
        return set(rows)

    assert device.site_language()==0
    everything=urls()
    languages={device.language_name(i).decode(): i for i in range(device.language_count())}
    assert not device.save_site_language(-1)
    assert not device.save_site_language(device.language_count())
    subsets=[]
    for lang,index in languages.items():
        if index==0: continue
        assert device.save_site_language(index)
        choices=urls()
        if lang in ("English","Español"):
            assert len(choices)>=20
        subsets.append(choices)
        print(lang,len(choices),"sites")
    assert set.union(*subsets)==everything and sum(map(len,subsets))==len(everything)
    pref=Path(os.environ["DOT_READER_STATE"])/"reader-site_lang.dat"
    pref.write_bytes(b"??\x00")
    device.library_init()
    assert device.site_language()==0
    all_sites=tap(155,350)
    picker=tap(205,61)
    save("languages",picker)
    press("Down")
    assert press("BackSpace")==all_sites
    assert press("Left")==picker
    press("Down")
    en=press("Return")
    save("english",en)
    assert device.site_language()==languages["English"]
    assert pref.read_bytes()==b"en\x00"
    assert device.compact_address(b"https://www.xataka.com/")==b"https://www.xataka.com/index.xml"
    assert device.compact_address(b"https://www.xataka.com/story")==b"https://www.xataka.com/story"
    press("Up")
    tap(340,61)
    tap(176,195)
    es=tap(181,255)
    save("spanish",es)
    assert device.site_language()==languages["Español"]
    assert not device.pending()
    press("Return")
    assert device.pending()==b"https://es.wikipedia.org/wiki/Wikipedia:Portada"
    feed("<article><p>Una página de prueba.</p></article>")
    assert press("BackSpace")==es
    hold_a()
    assert device.favourite_count()==1
    press("BackSpace")
    device.library_init()
    assert device.site_language()==languages["Español"]
    tap(150,355)
    tap(210,61)
    tap(170,134)
    assert device.site_language()==0
    assert device.favourite_count()==1
    press("Down")
    hold_a()
    assert device.favourite_count()==0
    press("BackSpace")
    print("Language filters, D-pad, touch, menu, persistence, favourites and full address lookup passed")


def check_list_gestures():
    # A short swipe stays within the touched row. It must not also tap it.
    sites=tap(155,350)
    shifted=swipe(180,157,0,-40)
    assert shifted and shifted!=sites and not device.pending()
    save("shifted",shifted)
    assert swipe(180,116,0,40)==sites
    assert swipe(180,116,0,40)==sites
    second=press("Right")
    assert press("Left")==sites
    assert swipe(320,218,-192,0)==second
    assert swipe(106,218,192,0)==sites
    # Drag across two rows then tap the first visible one.
    swipe(185,350,0,-145)
    tap(160,134)
    assert device.pending()==b"https://kode.diy/",device.pending()
    article=feed("""<article><h1>Lectura</h1>
        <p>Un <strong>día <em>especial</em></strong> en León.</p>
        <blockquote>¡Qué café!</blockquote>
        <h2>Una lista</h2><ol><li>Uno</li><li>Dos</li></ol>
        <p><mark>Nota</mark> y <a href='/more'>más</a>.</p></article>""")
    save("rich",article)
    menu=tap(340,60)
    assert swipe(165,333,0,-125)!=menu
    assert swipe(165,141,0,125)==menu
    assert press("BackSpace")==article
    press("BackSpace")
    press("BackSpace")
    tap(160,350)
    for i in range(6):
        hold_a()
        if i!=5: press("Down")
    assert device.favourite_count()==6
    press("BackSpace")
    fav=tap(152,273)
    assert swipe(205,300,0,-72)!=fav and not device.pending()
    assert swipe(205,225,0,72)==fav
    for _ in range(6): hold_a()
    assert device.favourite_count()==0
    press("BackSpace")
    providers=tap(165,209)
    assert swipe(205,301,0,-50)!=providers
    assert swipe(205,224,0,50)==providers
    press("BackSpace")
    tap(160,349)
    tap(150,428)
    stories=feed("<rss><channel><title>News</title>"+"".join(
        f"<item><title>Story {i}</title><link>https://example.org/{i}</link></item>"
        for i in range(18))+"</channel></rss>")
    summary=press("BackSpace")
    tap(94,133)
    assert device.pending()==b"https://example.org/0",device.pending()
    feed("<article><h1>First story</h1></article>")
    assert press("BackSpace")==summary
    assert press("Return")==stories
    assert swipe(170,365,0,-90)!=stories
    assert swipe(170,235,0,90)==stories
    for _ in range(3): swipe(310,222,-197,0)
    assert not device.pending()
    tap(148,130)
    assert device.pending()==b"https://example.org/12"
    device.deliver(None,b"Offline",0,0)
    image()
    for _ in range(4): press("BackSpace")
    print("Directory, menu, favourites, providers and feed swipes passed")


def check_reading_size():
    path=Path(state.name)/"reader-text_size.dat"
    size=c_int.in_dll(device,"text_size")
    for old,index in enumerate((2,5,8)):
        path.write_bytes(bytes([old]))
        device.library_init()
        assert size.value==index
    frames=set()
    for i in range(12):
        tap(338,55)
        tap(73+(i%4)*88,203+(i//4)*69)
        device.library_init()
        assert size.value==i and path.read_bytes()==bytes([18+i*2])
        frame=tap(165,430)
        if i in (0,5,8,11): save(f"size-{18+2*i}",frame)
        frames.add(frame)
        press("BackSpace")
    assert len(frames)==12
    tap(338,55)
    tap(161,272)
    settings=tap(338,55)
    save("settings",settings)
    assert swipe(150,310,0,-50)!=settings
    assert swipe(150,240,0,50)==settings
    press("Down")
    press("Left")
    press("Return")
    device.library_init()
    assert size.value==8
    large=tap(165,430)
    save("large",large)
    press("Right")
    tap(335,62)
    tap(150,190)  # Text size after Links
    tap(73,203)
    assert size.value==0
    for _ in range(12): press("Up")
    small=press("Up")
    save("small",small)
    assert small!=large
    tap(337,64)
    tap(170,190)
    tap(161,272)
    assert size.value==5
    press("BackSpace")
    print("All 12 text sizes, old settings, restart and mid-article reflow passed")


def check_batches():
    # A tag crosses the 512 KiB boundary. Loading more re-parses the prefix.
    tap(140,355)
    tap(153,277)
    assert device.pending()==b"https://kode.diy/"
    start = b"<article><p>First line.</p>"
    body = start.ljust(524286,b" ")+b"<p>Second line.</p></article>"
    device.deliver(device.pending(),body[:524289],524289,0)
    save("limit",image())
    tap(340,60)
    tap(170,130)
    assert device.batch_limit()==1048576 and device.pending()==b"https://kode.diy/"
    device.deliver(device.pending(),body,len(body),0)
    save("extended",image())
    press("BackSpace")
    press("BackSpace")
    print("Load more across an HTML boundary passed")


def check_themes():
    theme=c_int.in_dll(device,"theme")
    grid=[(5,"black"),(6,"white"),(0,"mint"),(7,"sage"),(1,"ocean"),
          (8,"sky"),(2,"amber"),(4,"paper"),(3,"violet"),(9,"rose")]
    prefs=Path(state.name)/"reader-prefs.dat"
    original=prefs.read_bytes() if prefs.exists() else None
    for invalid in (bytes([0,0,255]), bytes([0])):
        prefs.write_bytes(invalid)
        theme.value=-1
        device.library_init()
        assert theme.value==5
    if original is None:
        prefs.unlink()
    else:
        prefs.write_bytes(original)
    device.library_init()
    tap(340,56)
    black=tap(180,420)
    assert theme.value==5
    mint=press("Down")
    assert theme.value==0
    assert swipe(120,312,0,-53)!=mint and theme.value==1
    assert swipe(120,240,0,53)==mint
    assert swipe(305,274,-180,0)!=mint and theme.value==7
    assert swipe(109,275,190,0)==mint
    assert press("Up")==black
    assert theme.value==5
    assert press("Right")!=black and theme.value==6
    assert press("Left")==black
    press("Right")
    press("BackSpace")
    assert theme.value==5
    press("BackSpace")
    previews=set()
    for i,(id_,name) in enumerate(grid):
        tap(338,55)
        tap(186,422)
        preview=tap(112+(i%2)*174,134+(i//2)*71)
        assert theme.value==id_
        if name=="black": save("themes",preview)
        if name=="white": save("themes-light",preview)
        home=press("Return") if i%2 else tap(341,60)
        if name=="paper": save("paper",home)
        theme.value=-1
        device.library_init()
        assert theme.value==id_
        page=tap(136,428)
        save("theme-"+name,page)
        previews.add(page)
        if name in ("black","white"):
            expected=0 if name=="black" else 255
            assert page.split(b"\n",3)[3][(410*383+24)*3:][:3]==bytes([expected]*3)
            press("BackSpace")
            save("input-"+name,tap(160,133))
        press("BackSpace")
    assert len(previews)==10
    tap(335,56)
    tap(180,420)
    tap(121,133)
    press("Return")
    assert theme.value==5
    print("All 10 themes, pure black and white pixels, touch, swipes, D-pad, cancel and persistence passed")


def check_dictionaries():
    def installed(lang):
        data=(out/"keyboard/dot_keyboard/source/dictionaries"/(lang+".dkw")).read_bytes()
        return Path(state.name)/"dot_keyboard"/(hashlib.sha256(data).hexdigest()[:48]+".dkw")

    def search_digits(digits, query, screenshot):
        press("BackSpace")
        press("BackSpace")
        tap(155,207)
        press("Return")
        for digit in digits:
            k=int(digit)-1
            frame=tap(84+121*(k%3),232+52*(k//3))
        save(screenshot,frame)
        tap(83,180)
        tap(326,445)
        assert device.pending()==b"https://lite.duckduckgo.com/lite/?q="+query,device.pending()
        device.deliver(None,b"Offline",0,0)
        image()
        press("BackSpace")
        tap(76,55)
        press("BackSpace")
        tap(338,55)
        tap(285,421)

    device.typing_value.restype=c_char_p
    tap(338,55)
    save("keyboard-settings",tap(282,421))
    assert device.typing_value(0)==b"Download"
    press("Return")
    assert device.typing_value(0)==b"Active"
    assert installed("en").exists()
    tap(155,191)
    assert device.typing_value(0)==b"Use" and device.typing_value(1)==b"Active"
    assert installed("es").exists()
    save("keyboard-spanish",tap(155,235))
    assert device.typing_value(2)==b"One tap"
    tap(160,396)
    assert device.typing_value(5)==b"On"
    image()
    tap(160,396)
    assert device.typing_value(5)==b"Off"
    search_digits("626262",b"ma%C3%B1ana","keyboard-word")
    os.environ["DOT_TYPING_OFFLINE"]="1"
    try:
        press("Return")
        assert device.typing_value(0)==b"Active" and device.typing_value(1)==b"Use"
        search_digits("43556",b"hello","keyboard-english")
    finally:
        del os.environ["DOT_TYPING_OFFLINE"]
    tap(155,235)
    tap(155,288)
    assert device.typing_value(1)==b"Use" and device.typing_value(2)==b"Multi-tap"
    press("BackSpace")
    press("BackSpace")
    print("Both dictionary downloads, offline switching, English and Spanish predictions and UTF-8 search passed")


def check_browser():
    check_themes()
    tap(140,120)
    # Move the cursor before a.com, switch layouts and insert the prefix.
    tap(205,183)
    tap(84,440)
    tap(42,115)
    tap(258,445)
    tap(200,54)
    tap(258,445)
    tap(325,445)
    assert device.pending()==b"https://www.a.com/",device.pending()
    device.deliver(None,b"Offline",0,0)
    image()
    press("BackSpace")
    tap(75,54)
    tap(140,120)
    # Both touch and D-pad support the .com long press.
    device.touch(84,440,1)
    image(800)
    device.touch(84,440,1)
    image()
    device.touch(84,440,0)
    image()
    tap(205,183)
    tap(325,445)
    assert not device.pending()  # A suffix alone is not a valid host.
    press("BackSpace")
    press("BackSpace")
    press("BackSpace")
    press("BackSpace")
    tap(200,54)
    tap(205,183)
    press("BackSpace")
    tap(205,183)
    press("Left")
    press("Up")
    press("Up")
    endings=hold_a()
    save("domains",endings)
    assert swipe(174,328,0,-65)!=endings
    assert swipe(174,238,0,65)==endings
    tap(205,183)
    tap(325,445)
    assert device.pending() == b"https://www.a.es/",device.pending()
    press("BackSpace")  # Cancel
    device.deliver(None,b"Late error",0,0)
    image()
    tap(75,54)
    tap(140,120)
    keyboard=tap(258,445)
    save("qwerty",keyboard)
    # Compact letters are D-pad only, including the old pan area.
    tap(26,180)
    tap(383,180)
    right_edge=press("Left")
    save("qwerty-right",right_edge)
    assert press("Right")==keyboard
    assert press("Left")==right_edge
    press("Down")
    press("Down")
    press("Up")
    assert press("Up")==right_edge
    press("Return")  # p
    press("Down")
    press("Return")  # l
    press("Down")
    save("qwerty-typed",press("Return"))  # m
    for _ in range(3): press("BackSpace")
    save("qwerty-caps",tap(50,375))
    tap(115,375)
    save("qwerty-digits",press("Left"))
    press("Return")  # 0
    press("BackSpace")
    assert tap(50,375)==keyboard
    # Start on Q, erase using B, type W via the D-pad and open w.com.
    press("Return")
    press("BackSpace")
    press("Right")
    press("Return")
    press("Up")
    press("Up")
    press("Return")
    press("Left")
    press("Return")
    assert device.pending() == b"https://w.com/",device.pending()
    table=feed("""<title>Prueba</title><article><h1>Guía de España</h1>
        <p>¿Caf&eacute; o té? ¡Sí, señor!</p>
        <table><tr><th>Ciudad</th><th>País</th></tr>
        <tr><td>Le&oacute;n</td><td>España</td></tr>
        <tr><td>Par&iacute;s</td><td>Francia</td></tr></table>
        <p>Más texto para leer después de la tabla. El campo de búsqueda queda arriba.</p>
        <form action="/find"><input type="search" name="q" placeholder="Buscar"></form></article>""")
    save("table",table)
    full=press("Down")
    save("no-form",full)
    assert full!=table and press("Up")==table
    assert swipe(167,151,0,-36)==full
    # The search row and first text row share byte offset zero. Changing
    # size on the latter should keep the search field off screen.
    tap(338,64)
    tap(171,188)
    bigger=tap(338,339)
    assert c_int.in_dll(device,"text_size").value==11
    bigger_top=press("Up")
    assert bigger_top!=bigger and press("Down")==bigger
    tap(338,64)
    tap(171,188)
    assert tap(161,272)==full
    search=press("Return")
    assert tap(75,54)==full
    tap(338,64)
    assert tap(172,252)==search
    assert tap(75,54)==full
    assert press("Up")==table
    assert tap(175,133)==search
    assert tap(75,54)==table
    print("Search scrolls away and remains reachable by menu and A")
    save("menu",hold_a())
    press("Return")
    assert device.favourite_count()==1
    device.library_init()
    assert device.favourite_count()==1
    press("Return")
    press("Return")
    press("Up")
    press("Right")
    press("Return")
    press("Down")
    for _ in range(3): press("Left")
    press("Return")
    tap(328,444)
    assert device.pending()==b"https://w.com/find?q=q%20w",device.pending()
    press("BackSpace")
    device.deliver(None,b"Late error",0,0)
    image()
    tap(74,54)
    press("BackSpace")
    save("favourites",tap(150,277))
    press("Return")
    assert device.pending()==b"https://w.com/"
    device.deliver(None,b"Offline",0,0)
    image()
    press("Return")
    assert device.pending()==b"https://w.com/"
    device.deliver(None,b"Offline",0,0)
    image()
    press("BackSpace")
    hold_a()
    assert device.favourite_count()==0
    press("BackSpace")
    save("popular",tap(150,355))
    press("Right")
    tap(152,427)
    assert device.pending()==b"https://www.wired.com/feed/rss"
    device.deliver(None,b"Offline",0,0)
    image()
    press("BackSpace")
    press("BackSpace")
    save("providers",tap(150,203))
    press("Return")
    press('Return')
    tap(204,54)
    press('Down')
    for _ in range(3): press('Left')
    press('Return')
    tap(326,445)
    assert device.pending()==b"https://lite.duckduckgo.com/lite/?q=q%20w",device.pending()
    feed('<a class="result-link" href="//duckduckgo.com/l/?uddg=https%3A%2F%2Fexample.com%2Fpage&amp;rut=xyz">Result</a>')
    press("Return")
    assert device.pending()==b"https://example.com/page", device.pending()
    print("Both keyboards, domains, favourites, cancellation, retry, directory, forms and search passed")


def check_history():
    """Follow more pages than the four history slots and check the restored screens."""
    tap(150,425)
    assert device.pending() == b"https://feeds.bbci.co.uk/mundo/rss.xml"
    positions = []
    for i in range(10):
        body = (f"<title>Page {i}</title><article>" +
                "<p>La lámpara en el salón. More text for paging.</p>" * 55 +
                f'<a href="/news/{i+1}">Next article</a></article>').encode()
        device.deliver(device.pending(), body, len(body), 0)
        image()
        for _ in range(3):
            press("Down")
        positions.append(press("Down"))
        if i < 9:
            press("Return")
            press("Return")
            assert device.pending() == f"https://feeds.bbci.co.uk/news/{i+1}".encode()
    for previous in reversed(positions[-4:-1]):
        press("BackSpace")  # The prior page's links
        assert previous and press("BackSpace") == previous
    press("BackSpace")
    tap(150,425)
    assert device.pending() == b"https://feeds.bbci.co.uk/mundo/rss.xml"
    print("Ten linked pages, four-page history and restored reading positions passed")


if "--test" in sys.argv or "--online" in sys.argv:
    first = image()
    save("home", first)
    assert c_int.in_dll(device,"theme").value==5
    assert first.split(b"\n",3)[3][(410*244+18)*3:][:3]==bytes(3)
    print("New profile starts in Black")
    if "--test" in sys.argv: check_dictionaries()
    save("address", tap(150, 145))
    # Use only the D-pad and A. Begin on 2 and spell example.com.
    for key in ("Right Return Return "            # 3 -> e
                "Down Down Return Return "       # 9 -> x
                "Up Up Left Return "             # 2 -> a
                "Right Down Return "             # 6 -> m
                "Down Right Return "             # 7 -> p
                "Up Right Return Return Return " # 5 -> l
                "Up Right Return Return "        # 3 -> e
                "Right Up Up Return "             # wrap to .com
                "Left Return").split():          # wrap to Go
        press(key)
    assert device.pending() == b"https://example.com/", device.pending()
    device.deliver(None, b"Offline", 0, 0)
    image()
    press("BackSpace")
    # Delete the suffix, append two adjacent letters with a pause and a
    # third with Next, then exercise uppercase, numbers and punctuation.
    for _ in range(4):
        tap(334, 54)
    tap(205,183)
    image(950)
    tap(205,183)
    tap(205,445)
    tap(205,183)
    tap(205,183)
    tap(98,445)
    tap(84,183)
    tap(84,183)
    tap(84,377)
    tap(205,183)
    tap(326,377)
    tap(205,183)
    tap(205,183)
    tap(326,377)
    tap(84,248)
    tap(84,377)
    save("keypad", tap(205,183))
    tap(315,445)
    assert device.pending() == b"https://exampleaab.com/A22?a", device.pending()
    device.deliver(None, b"Offline", 0, 0)
    image()
    press("BackSpace")
    press("BackSpace")
    print("D-pad typing, multi-tap, timeout, Next, delete, uppercase, digits and symbols passed")
    tap(75,54)
    start = tap(150, 431)
    save("reader", start)
    assert start != first
    second = press("Right")
    assert second and second != start
    assert press("Left") == start
    line = press("Down")
    assert line and line != second and line != start
    save("line",line)
    assert press("Up") == start
    assert swipe(205,300,0,-36)==line
    assert swipe(205,240,0,36)==start
    assert swipe(300,225,-180,0)==second
    assert swipe(100,225,180,0)==start
    assert swipe(200,264,6,9) in (None,start)
    # Follow the same underlined link with touch and with the Links menu.
    tap(52,307)  # adjacent plain text
    assert not device.pending()
    assert swipe(180,307,0,-36)==line and not device.pending()
    assert press("Up")==start
    assert swipe(195,307,-113,0)==second and not device.pending()
    assert press("Left")==start
    tap(180,307)
    assert device.pending()==b"https://example.com/",device.pending()
    wrapped=feed("""<article><h1>Links</h1><p><a href="/first">Same</a> /
        <a href="/second"><b>Same</b></a></p>
        <p><a href="/wrapped">Example text running across several lines of a paragraph.</a></p></article>""")
    save("inline",wrapped)
    for x,y,path in [(45,180,b"first"), (174,180,b"second"), (80,260,b"wrapped")]:
        tap(x,y)
        assert device.pending()==b"https://example.com/"+path,(x,y,device.pending())
        feed("<article><h1>Destination</h1></article>")
        assert press("BackSpace")==wrapped
    assert press("BackSpace")==start
    print("Inline links, identical labels, wrapped text, history and swipe cancellation passed")
    print("Line and page controls, vertical and horizontal swipes, touch jitter passed")
    tap(337,64)
    links = tap(180,132)
    save("links", links)
    press("Return")
    assert device.pending() == b"https://example.com/"
    if "--online" in sys.argv:
        result = fetch(device.pending())
        assert result[0], result[1]
        print(result[0].decode(), result[2], "bytes")
        device.deliver(*result)
    else:
        body = "<title>España</title><body>¿Café o té? Un día de sol.</body>".encode()
        device.deliver(device.pending(), body, len(body), 0)
    save("site", image())
    assert press("BackSpace") == links
    for name,url in [("html5",b"https://cbracco.github.io/html5-test-page/"),
                     ("classless",b"https://classless.de/"),
                     ("responsive",b"https://mdn.github.io/learning-area/html/multimedia-and-embedding/responsive-images/responsive.html"),
                     ("direct",b"https://www.w3.org/Icons/w3c_home.png")]:
        selected=press("Down")
        press("Return")
        assert device.pending()==url
        if "--online" in sys.argv:
            result=fetch(url)
            assert result[0],result[1]
            device.deliver(*result)
            frame=image()
            save(name,frame)
            if name=="direct":
                assert result[3]==IMAGE and frame.count(bytes.fromhex("ffffff"))>4000
                assert not device.pending()
            elif name=="responsive":
                check_live_photos()
            elif device.pending_image():
                device.deliver(*fetch(device.pending(),True))
                image()
        else:
            feed("<article><h1>Example</h1></article>")
        assert press("BackSpace")==selected
    assert press("BackSpace") == start
    press("BackSpace")
    tap(160,355)
    tap(150,425)
    assert device.pending() == b"https://feeds.bbci.co.uk/mundo/rss.xml"
    if "--online" in sys.argv:
        result = fetch(device.pending())
        assert result[0], result[1]
        print(result[0].decode(), result[2], "bytes")
        device.deliver(*result)
        stories = image()
        save("stories", stories)
        press("Right")
        press("Down")
        press("Return")
        assert device.pending().startswith(b"https://") and device.pending() != result[0]
        # Check recovery without fetching an arbitrary third-party site.
        device.deliver(None, b"Connection failed", 0, 0)
        image()
        press("BackSpace")
        assert press("Left") == stories
        save("news", press("BackSpace"))
        press("BackSpace")
        check_live_png()
        check_live_wikipedia()
    else:
        device.deliver(None, b"Offline", 0, 0)
        save("error", image())
        press("BackSpace")
        check_history()
        device.deliver(None,b"Offline",0,0)
        image()
        press("BackSpace")
        press("BackSpace")
        check_batches()
        check_images()
        check_layout()
        check_style_matrix()
        check_languages()
        check_list_gestures()
        check_reading_size()
        check_browser()
    print("Reader, pagination, links, history, touch and buttons passed")
    sys.exit()

pool = ThreadPoolExecutor(max_workers=1)
active = None
import tkinter as tk

try:
    root = tk.Tk()
except tk.TclError as exc:
    sys.exit(f"Cannot open the simulator window ({exc}). Run from a desktop terminal or use --test.")
root.title("Dot Browser   /   Simulator")
root.resizable(False, False)
root.configure(bg="black")
screen = tk.Label(root, bg="black", borderwidth=0, highlightthickness=0)
screen.pack(padx=18, pady=(16, 8))
screen.bind("<ButtonPress-1>", lambda e: device.touch(e.x, e.y, 1))
screen.bind("<B1-Motion>", lambda e: device.touch(e.x, e.y, 1))
screen.bind("<ButtonRelease-1>", lambda e: device.touch(e.x, e.y, 0))
def key_event(event, down):
    if event.keysym in keys:
        device.ui_button(keys[event.keysym],down)


root.bind("<KeyPress>", lambda event: key_event(event,True))
root.bind("<KeyRelease>", lambda event: key_event(event,False))
root.bind("<Escape>", lambda e: root.destroy())
controls = tk.Canvas(root, width=410, height=152, bg="black", highlightthickness=0)
controls.pack()


def button(x, y, label, key, color="#242b32", radius=23):
    controls.create_oval(x-radius, y-radius, x+radius, y+radius, fill=color, outline="", tags=key)
    controls.create_text(x, y, text=label, font=("sans", 16, "bold"), fill="white", tags=key)
    controls.tag_bind(key, "<ButtonPress-1>", lambda event: device.ui_button(keys[key],True))
    controls.tag_bind(key, "<ButtonRelease-1>", lambda event: device.ui_button(keys[key],False))


button(110, 30, "↑", "Up")
button(110, 120, "↓", "Down")
button(65, 75, "←", "Left")
button(155, 75, "→", "Right")
button(320, 42, "A", "Return", "#1466d7", 30)
button(277, 106, "B", "BackSpace", "#bc3933", 30)
tk.Label(root, text="Arrows to navigate     Space for A     Backspace for B",
         bg="black", fg="#adb9c2", font=("sans", 10)).pack(pady=(8, 20))
last = time.monotonic()


def update():
    global last, active
    if active and active.done():
        device.deliver(*active.result())
        active = None
    if active is None and device.pending():
        active = pool.submit(fetch, device.pending(), bool(device.pending_image()))
    now = time.monotonic()
    data = image(max(1, int(1000 * (now-last))))
    last = now
    if data:
        screen.photo = tk.PhotoImage(data=data, format="PPM")
        screen.configure(image=screen.photo)
    root.after(16, update)


update()
root.mainloop()
