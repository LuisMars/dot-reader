// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "reader.h"
#include "text_style.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <sstream>
#include <string>

// One probe per named entry in the WHATWG element index, plus a custom
// element. These are reader extraction checks, not DOM conformance tests.
static void check_elements()
{
    using std::string;
    std::set<string> checked;
    auto parse=[](const string &body) {
        auto page=parse_page("https://example.org/",body.data(),body.size(),false);
        assert(page && page->text && !page->error[0]);
        return page;
    };
    auto group=[&](const char *tags, const string &markup, const string &expect, bool omit=false) {
        std::istringstream names(tags);
        for (string name; names>>name;) {
            assert(checked.insert(name).second);
            string body=markup;
            for (size_t pos; (pos=body.find('@'))!=string::npos;) body.replace(pos,1,name);
            Page *p=parse(body);
            string actual=p->text;
            if (actual.find(expect)==string::npos || (omit && actual.find("Secret")!=string::npos)) {
                fprintf(stderr,"Unexpected extraction for <%s>: %s\n",name.c_str(),p->text);
                assert(false);
            }
            discard(p);
        }
    };
    auto style=[&](const char *tags, int mask) {
        string prefix=mask<16 ? string(1,char(STYLE_CHANGE | mask)) :
            string(1,char(EXTRA_CHANGE))+char('A'+(mask>>4));
        group(tags,"<article><@>Words</@></article>",prefix+"Words");
    };
    style("b strong",STYLE_BOLD);
    style("em i cite dfn var",STYLE_ITALIC);
    style("code kbd samp",STYLE_CODE);
    style("mark",STYLE_MARK);
    style("s del",STYLE_STRIKE);
    style("ins u",STYLE_UNDER);
    style("sub",STYLE_SUB);
    style("sup",STYLE_SUP);
    style("small",STYLE_SMALL);
    group("q","<article><@>Words</@></article>","«\022Words\020»");
    group("blockquote","<article><@><p><strong>Words</strong></p></@></article>","\007\021Words");
    group("h1","<@>Words</@>","\001Words");
    group("h2","<@>Words</@>","\005Words");
    group("h3 h4 h5 h6 dt summary legend","<@>Words</@>","\006Words");
    group("caption figcaption","<@>Words</@>","\017Words");
    group("br","<p>First<@>Second</p>","First\nSecond");
    group("hr","<article>First<@>Second</article>","\177~");
    group("pre","<@>First\nSecond</@>","First\nSecond");
    group("wbr","<p>First<@>Second</p>","FirstSecond");
    group("ol","<@><li>Words</li></@>","1. Words");
    group("ul menu","<@><li>Words</li></@>","• Words");
    group("li","<ul><@>Words</@></ul>","• Words");
    group("img","<article><@ alt='Map of León'></article>","[Map of León]");
    group("picture","<@><source srcset='photo.jpg'><img alt='Words'></@>","[Words]");
    group("table","<@><tr><td>A</td><td>B</td></tr></@>","\002A\004B");
    group("thead tbody tfoot","<table><@><tr><td>A</td><td>B</td></tr></@></table>","\002A\004B");
    group("col colgroup","<table><@><tr><td>Cell</td></tr></table>","\002Cell");
    group("tr","<table><@><td>Cell</td></@></table>","\002Cell");
    group("th","<table><tr><@>Cell</@></tr></table>","\003Cell");
    group("td","<table><tr><@>Cell</@></tr></table>","\002Cell");
    group("head aside footer nav script style template iframe svg datalist",
          "<body><@>Secret</@><p>Visible</p></body>","Visible",true);
    group("area base embed link meta source track","<body><@ title='Secret'><p>Visible</p></body>","Visible",true);
    group("article body main html","<@><p>Words</p></@>","Words");
    group("address dd details dialog fieldset figure header option section textarea button",
          "<article><@>Words</@>Next</article>","Words\n\nNext");
    group("p div","<article><@>Words</@>Next</article>","Words\n\nNext");
    group("abbr audio bdi bdo canvas data dl hgroup label map math meter noscript object optgroup "
          "output progress rp rt ruby search select selectedcontent slot span time video dot-sample",
          "<article><@>Words</@></article>","Words");
    auto p=parse("<head><title>Page title</title></head><body><a href='/next'>Continue</a>"
                 "<form action='/query'><input name='q' type='search'></form></body>");
    assert(!strcmp(p->source.title,"Page title") && p->count==1);
    assert(!strcmp(p->links[0].url,"https://example.org/next"));
    assert(!strcmp(p->form.url,"https://example.org/query?q="));
    discard(p);
    checked.insert({"a","form","input","title"});
    assert(checked.size()==116);
    puts("113 HTML names, SVG, MathML and custom element extraction probes passed");
}
