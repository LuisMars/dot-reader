// SPDX-License-Identifier: GPL-3.0-or-later
#include "reader.h"
#include "text_style.h"
#include "elements.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

int main()
{
    const char *base = "https://example.org/a/b?old";
    char url[URL_SIZE];
    assert(resolve_url(nullptr,"example.org",url) && !strcmp(url,"https://example.org/"));
    for (auto s : {"http://insecure.org","https://user@domain.org", "javascript:alert(1)",
                   "file:///x", "https://host:99999/", "https://a.org\\b", "abc\r\nHost:x", "#skip"}) {
        assert(!resolve_url(base,s,url));
        assert(!resolve_url(nullptr,s,url));
    }
    assert(resolve_url(base,"../c#section",url) && !strcmp(url,"https://example.org/c"));
    assert(resolve_url(base,"?q=1",url) && !strcmp(url,"https://example.org/a/b?q=1"));
    assert(resolve_url(base,"//host.net:8443",url) && !strcmp(url,"https://host.net:8443/"));
    assert(resolve_url(base,"/dir/./a/../",url) && !strcmp(url,"https://example.org/dir/"));
    auto read = [base](const std::string &s, bool plain=false) {
        Page *p = parse_page(base, s.data(), s.size(), plain);
        assert(p && !p->error[0] && p->text);
        return p;
    };
    assert(same_origin(base,"https://EXAMPLE.org/p.jpg"));
    assert(!same_origin(base,"https://example.org.evil/p.jpg"));
    assert(!same_origin(base,"https://example.org:8080/p.jpg"));
    Page *photos=read(R"(<article><picture><img src="full.jpg"
        srcset="s.jpg 240w, big.jpg 900w, fit.jpg 400w" alt="Café &amp; té"></picture>
        <img src="data:image/gif;base64,abc" data-src="/actual.png">
        <img src="x.jpg" width="1"><img src="http://unsafe.org/1.jpg">
        <img src="icon.SVG?x" alt="Diagram"><img src="//cdn.org/img.png">
        <img src="fallback.jpg" srcset="data:image/png;base64,abc 500w">
        <img src="/actual.png"></article>)");
    assert(photos->image_count==4 && strstr(photos->text,"\177!A"));
    assert(!strcmp(photos->images[0].url,"https://example.org/a/fit.jpg"));
    assert(!strcmp(photos->images[0].title,"Café & té"));
    assert(!strcmp(photos->images[1].url,"https://example.org/actual.png"));
    assert(strstr(photos->text,"Diagram") && !strcmp(photos->images[2].url,"https://cdn.org/img.png"));
    assert(!strcmp(photos->images[3].url,"https://example.org/a/fallback.jpg"));
    discard(photos);
    photos=read("<article><a href='/details'><img src='art.jpg' alt='Drawing'></a>"
                "<figcaption>c.&#8201;1820</figcaption><a href='/more'>More</a></article>");
    assert(!strncmp(photos->text,"\177!A",3) && strstr(photos->text,"c. 1820"));
    assert(photos->count==2 && !strcmp(photos->links[0].url,"https://example.org/details"));
    const char *moreText=strstr(photos->text,"More");
    assert(moreText && !strcmp(inline_url(photos,moreText-photos->text),"https://example.org/more"));
    discard(photos);
    std::string gallery="<article>";
    for (int i=0;i<IMAGE_COUNT+1;++i) gallery+="<img alt='extra' src='/"+std::to_string(i)+".jpg'>";
    photos=read(gallery+"</article>");
    assert(photos->image_count==IMAGE_COUNT && strstr(photos->text,"extra"));
    for (int i=0;i<IMAGE_COUNT;++i) {
        std::string marker="\177!";
        marker+=char('A'+i);
        assert(strstr(photos->text,marker.c_str()));
    }
    discard(photos);
    photos=read(R"(<main><div class="mw-content-ltr mw-parser-output">
        <p class="mw-empty-elt"></p>
        <table class="infobox"><tr><td><img width="12" src="/icon.png">
        <a href="/file"><img src="//thumb.wikimedia.org/panda.jpg" alt="Panda"></a>
        <table><tr><td><p>Metadata</p></td></tr></table>
        <p>More metadata</p><img src="//maps.wikimedia.org/map.png"></td></tr></table>
        <p id="lead">Red panda</p><figure><img src="/forest.jpg"></figure>
        </div></main>)");
    assert(photos->image_count==3 && !strcmp(photos->images[0].url,"https://thumb.wikimedia.org/panda.jpg"));
    assert(!strcmp(photos->images[1].url,"https://maps.wikimedia.org/map.png"));
    assert(!strncmp(photos->text,"\177!A",3) && strstr(photos->text,"Red panda") && strstr(photos->text,"\177!C"));
    assert(!strstr(photos->text,"metadata") && !strstr(photos->text,"\177!B"));
    discard(photos);
    photos=read("<article><table><tr><td>Report</td><td><img src='//cdn.org/plot.png' alt='Plot'></td></tr></table></article>");
    assert(photos->image_count==1 && strstr(photos->text,"Report\004[Plot]"));
    assert(!strstr(photos->text,"\177!"));
    discard(photos);
    photos=read("<article><table><tr><td><img src='/photo.jpg'></td></tr></table></article>");
    assert(photos->image_count==1 && !strcmp(photos->text,"\177!A"));
    discard(photos);
    Page *p = read("<title>Espa&ntilde;a</title><body><p>¿Café o t&eacute;?</p></body>");
    assert(!strcmp(p->source.title,"España") && !strcmp(p->text,"¿Café o té?"));
    discard(p);
    p = read("<body><script><a href='bad'>test</a></script><!--<a href='no'>no</a>-->"
             "<A class=a HREF='../next?a=1&amp;b=2'><b>Más</b> aquí</A>"
             "<a href='/next?a=1&amp;b=2'>again</a><a href='http://abc'>bad</a></body>");
    assert(p->count == 1 && !strcmp(p->links[0].url,"https://example.org/next?a=1&b=2"));
    assert(!strcmp(p->links[0].title,"Más aquí"));
    auto target = [](const Page *page, const char *label) {
        const char *start = strstr(page->text,label);
        assert(start);
        return inline_url(page,(unsigned)(start-page->text));
    };
    assert(!strcmp(target(p,"Más"),p->links[0].url));
    assert(!strcmp(target(p,"aquí"),p->links[0].url));
    assert(!strcmp(target(p,"again"),p->links[0].url));
    assert(!target(p,"bad"));
    discard(p);
    p = read("<article><a href='/one'>Here</a> then <a href='/two'>Here</a>"
             "<a>Missing</a><a href='#frag'>Local</a><u>Decorated</u>"
             "<table><tr><td>Cell</td><td><a href='/three'>Open</a></td></tr></table></article>");
    assert(!strcmp(target(p,"Here"),"https://example.org/one"));
    const char *second=strstr(strstr(p->text,"Here")+4,"Here");
    assert(second && !strcmp(inline_url(p,second-p->text),"https://example.org/two"));
    assert(!target(p,"then") && !target(p,"Missing") && !target(p,"Local") && !target(p,"Decorated"));
    assert(!strcmp(target(p,"Open"),"https://example.org/three"));
    discard(p);
    std::string body = "First marker. ";
    for (int i=0; i<900; ++i) body += "I like books. ";
    body += "Last marker.";
    p = read("<body><nav>junk</nav><article><p>" + body + "</p></article></body>");
    assert(body == p->text && !p->clipped);
    printf("Long article retained all %zu bytes\n",body.size());
    discard(p);
    p = read(std::string(MAX_TEXT-1,'a')+"é!",true);
    assert(p->clipped && !strchr(p->text,'\xc3') && strstr(p->text,"[Text limit reached]"));
    discard(p);
    p = read("<h1>literal</h1>\n2 < 4",true);
    assert(!strcmp(p->text,"<h1>literal</h1>\n2 < 4"));
    discard(p);
    p = parse_page(base,"",MAX_BODY+1,false);
    assert(p->error[0] && !p->text);
    discard(p);
    std::string anchors;
    for (int i=0; i<100; ++i) anchors += "<a href='/"+std::to_string(i)+"'>Test</a>";
    p = read(anchors);
    assert(p->count == MAX_LINKS);
    assert(!strcmp(inline_url(p,strlen(p->text)-2),"https://example.org/99"));
    discard(p);
    p = read("<main><h1>Fran&ccedil;ais</h1><p>&iquest;Caf&eacute;? N&ordm; 2, té, Espa&ntilde;a.</p><table><tr><th>City</th><th>Country</th><th>Time</th></tr><tr><td>León</td><td>España</td><td>12</td></tr></table></main>");
    assert(strstr(p->text,"Français") && strstr(p->text,"¿Café? Nº 2, té, España.") && strstr(p->text,"City\4León"));
    discard(p);
    p = read("<article><h1>Título</h1><h2>Dos</h2><h4>Tres</h4>"
             "<strong>uno <i>dos</i></strong><blockquote>café</blockquote>"
             "<ol><li>Primero</li><li>Segundo</li></ol><ul><li>Más</li></ul></article>");
    assert(strstr(p->text,"\001Título") && strstr(p->text,"\005Dos") && strstr(p->text,"\006Tres"));
    assert(strstr(p->text,"\021uno \023dos\021\020") && strstr(p->text,"\007café"));
    assert(strstr(p->text,"1. Primero") && strstr(p->text,"2. Segundo") && strstr(p->text,"• Más"));
    discard(p);
    p = read("<main><article><h2>Plan</h2><ol><li><p>First line</p></li></ol></article>"
             "<article><dt>Label</dt><dd>Description<br>Second</dd></article>"
             "<article><figcaption>Photo</figcaption><pre>one\ntwo</pre></article></main>");
    assert(strstr(p->text,"1. First line") && strchr(p->text,LIST_BLOCK));
    assert(strstr(p->text,"Label\n\nDescription\nSecond"));
    assert(strchr(p->text,CAPTION_BLOCK) && strstr(p->text,"Photo") && strstr(p->text,"one\ntwo"));
    discard(p);
    p = read("<script type='application/ld+json'>{\"articleBody\":\""+body+"\"}</script>"
             "<article><h1>Heading</h1><p>"+body+"</p><a href='/more'>Details</a></article>");
    assert(p->text[0]==TITLE_BLOCK && !strcmp(target(p,"Details"),"https://example.org/more"));
    discard(p);
    p = read("<script type='application/ld+json'>{\"articleBody\":\""+body+"\"}</script>"
             "<article><h1>Teaser</h1></article>");
    assert(strstr(p->text,"Last marker."));
    discard(p);
    p = read("<form method=post><input name=test></form><p>Post</p>");
    assert(!p->form.url[0]); discard(p);
    p = read("<form action=\"https://elsewhere.org/\"><input name=x></form><p>External</p>");
    assert(!p->form.url[0]); discard(p);
    p = read("<form><input type=password name=p></form><p>Password</p>");
    assert(!p->form.url[0]); discard(p);
    puts("URLs, entities, accents, link extraction, plaintext and size limits passed");
    check_elements();
    p=read("<table><tr><th>Old</th><th>B</th><th>C</th></tr><tr><td>1</td><td>2</td><td>3</td></tr></table>"
           "<table><tr><td>X</td><td>Y</td><td>Z</td></tr></table>");
    assert(strstr(p->text,"Old\0041") && strstr(p->text,"X") && !strstr(p->text,"Old\004X"));
    discard(p);
    std::string wide="<table><tr>";
    for (int i=1;i<=20;i++) wide+="<th>H"+std::to_string(i)+"</th>";
    wide+="</tr><tr>";
    for (int i=1;i<=20;i++) wide+="<td>V"+std::to_string(i)+"</td>";
    p=read(wide+"</tr></table>");
    assert(strstr(p->text,"H20\004V20"));
    discard(p);
    p=read("<table><caption>Trains</caption><thead><tr><th>City</th><th>Time</th></tr></thead>"
           "<tbody><tr><td rowspan='2'>León</td><td><a href='/times'><kbd>Check</kbd></a></td></tr>"
           "<tr><td>Late</td></tr></tbody><tfoot><tr><td colspan='2'>End</td></tr></tfoot></table>");
    assert(strstr(p->text,"Trains") && strstr(p->text,"León") && strstr(p->text,"Late") && strstr(p->text,"End"));
    assert(!strcmp(target(p,"Check"),"https://example.org/times"));
    discard(p);
}
