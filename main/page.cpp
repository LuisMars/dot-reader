// SPDX-License-Identifier: GPL-3.0-or-later
#include "reader.h"
#include "text_style.h"
#include <vector>
#include "HtmlArticleExtractor.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <string>
#include <string_view>

using std::string;
using View = std::string_view;
namespace html = HtmlArticleExtractor;

static string lowercase(string s)
{
    for (char &c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}

bool same_origin(const char *a, const char *b)
{
    if (strncmp(a,"https://",8) || strncmp(b,"https://",8)) return false;
    size_t n=strcspn(a+8,"/?#");
    return n==strcspn(b+8,"/?#") && !strncasecmp(a+8,b+8,n);
}

// A null base means address-bar input. Links must be HTTPS or relative.
bool resolve_url(const char *base, const char *input, char *out)
{
    string s(input);
    s.resize(std::min(s.size(), s.find('#')));
    if (s.empty() || s.size() >= URL_SIZE) return false;
    for (unsigned char c : s) if (c <= 32 || c >= 127 || c == '\\') return false;
    if (s.compare(0, 2, "//") == 0) s = "https:" + s;
    if (lowercase(s.substr(0, 8)) == "https://") {
        s.replace(0, 8, "https://");
    } else if (!base) {
        if (s.find("://") != string::npos) return false;
        s = "https://" + s;
    } else {
        if (s.find(':') < s.find_first_of("/?")) return false;
        string b(base);
        if (b.compare(0, 8, "https://")) return false;
        b.resize(std::min(b.size(), b.find_first_of("?#")));
        if (b.find('/', 8) == string::npos) b += '/';
        if (s[0] == '/') b.resize(b.find('/', 8));
        else if (s[0] != '?') b.resize(b.rfind('/') + 1);
        s = b + s;
    }
    const size_t path = s.find_first_of("/?", 8);
    string origin = s.substr(0, path);
    string host = origin.substr(8);
    size_t colon = host.find(':');
    if (colon != string::npos) {
        string port = host.substr(colon + 1);
        if (port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != string::npos ||
            atoi(port.c_str()) < 1 || atoi(port.c_str()) > 65535) return false;
        host.resize(colon);
    }
    if (host.empty() || host.front() == '.' || host.find("..") != string::npos) return false;
    for (unsigned char c : host) if (!isalnum(c) && c != '.' && c != '-') return false;
    string rest = path == string::npos ? "/" : s.substr(path);
    if (rest.front() == '?') rest.insert(0, "/");
    size_t q = rest.find('?');
    string query = q == string::npos ? "" : rest.substr(q);
    rest.resize(std::min(q, rest.size()));
    string normalized;
    for (size_t i = 1; i <= rest.size();) {
        size_t end = std::min(rest.find('/', i), rest.size());
        string segment = rest.substr(i, end - i);
        if (segment == ".." || segment == ".") {
            if (segment == ".." && !normalized.empty()) normalized.resize(normalized.rfind('/'));
            if (end == rest.size()) normalized += '/';
        } else normalized += "/" + segment;
        i = end + 1;
    }
    s = origin + normalized + query;
    if (s.size() >= URL_SIZE) return false;
    memcpy(out, s.c_str(), s.size() + 1);
    return true;
}

// Keep UTF-8 code points intact at every display buffer boundary.
static string display(View text, size_t limit, bool lines = false)
{
    string result;
    for (size_t i = 0; i < text.size() && result.size() < limit;) {
        unsigned char c = text[i];
        if (c < 128) {
            ++i;
            if (lines && ((c >= 1 && c <= LINK_TARGET) || (c >= LIST_BLOCK && c <= 31) || c == EXTRA_CHANGE)) result += c;
            else if (c == '\n' && lines) result += '\n';
            else if (c <= 32 || c == 127) {
                if (!result.empty() && result.back() != ' ' && result.back() != '\n') result += ' ';
            } else result += c;
            continue;
        }
        size_t n = c < 0xc2 || c > 0xf4 ? 0 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        bool valid = n && i + n <= text.size();
        for (size_t j = 1; valid && j < n; ++j) valid = (text[i+j] & 0xc0) == 0x80;
        unsigned char d = valid ? text[i+1] : 0;
        if (!valid || (c == 0xe0 && d < 0xa0) || (c == 0xed && d >= 0xa0) ||
            (c == 0xf0 && d < 0x90) || (c == 0xf4 && d >= 0x90)) {
            ++i;
            result += '?';
            continue;
        }
        View glyph = text.substr(i, n);
        i += n;
        if (n == 2 && c == 0xcc && !result.empty()) {
            const char *bases = "aeiouAEIOUnNcC";
            const char *pairs = d==0x81 ? "áéíóúÁÉÍÓÚ" : d==0x80 ? "àèìòùÀÈÌÒÙ" :
                d==0x88 ? "äëïöüÄËÏÖÜ" : d==0x82 ? "âêîôûÂÊÎÔÛ" :
                "";
            if (d==0x83) { bases = "aonAON"; pairs = "ãõñÃÕÑ"; }
            if (d==0xa7) { bases = "cC"; pairs = "çÇ"; }
            const char *pos = strchr(bases,result.back());
            if (pos && 2*(size_t)(pos-bases)+1 < strlen(pairs)) {
                result.pop_back();
                result.append(pairs+2*(pos-bases),2);
                continue;
            }
        }
        if (glyph == "’" || glyph == "‘") glyph = "'";
        if (glyph == "“" || glyph == "”") glyph = "\"";
        if (glyph == "–" || glyph == "—") glyph = "-";
        if (glyph == "\xc2\xa0" || glyph == "\u2009" || glyph == "\u202f") glyph = " ";
        if (glyph == "…") glyph = "...";
        if (result.size() + glyph.size() > limit) break;
        result += glyph;
    }
    return result;
}

using html::attribute;

// Keep destinations for the readable article independent of the 60-entry
// directory, which may already be filled by the site's navigation.
struct InlineLinks {
    struct Range { unsigned start, end, offset; };
    string urls = string(1,'\0');
    std::vector<Range> ranges;

    unsigned add(const char *url) {
        size_t length = strlen(url)+1;
        if (urls.size()+length > MAX_TEXT) return 0;
        unsigned offset = urls.size();
        urls.append(url,length);
        return offset;
    }

    // The extractor can select a fragment, remove navigation and reformat
    // tables. Bind the markers only after those transformations are final.
    void bind(string &text) {
        unsigned written=0, offset=0;
        for (size_t i=0; i<text.size(); ++i) {
            unsigned char c=text[i];
            if (c==LINK_TARGET) {
                unsigned value=0;
                for (int j=0; j<5; ++j) {
                    if (i+1>=text.size() || text[i+1]<STYLE_CHANGE || text[i+1]>=32) {
                        value=0;
                        break;
                    }
                    value=(value<<4) | (text[++i]-STYLE_CHANGE);
                }
                offset=value<urls.size() && value && !urls[value-1] ? value : 0;
                continue;
            }
            if (c>=STYLE_CHANGE && c<32) {
                if (!(c&STYLE_LINK)) offset=0;
                else if (offset && (ranges.empty() || ranges.back().offset!=offset || ranges.back().end< written))
                    ranges.push_back({written,written,offset});
            }
            text[written++]=c;
            if (offset && !ranges.empty()) ranges.back().end=written;
        }
        text.resize(written);
    }
};

const char *inline_url(const Page *page, unsigned byte)
{
    if (!page || !page->anchors) return nullptr;
    const auto &links=*page->anchors;
    auto it=std::lower_bound(links.ranges.begin(),links.ranges.end(),byte,
        [](const InlineLinks::Range &r, unsigned pos){ return r.end<=pos; });
    if (it==links.ranges.end() || byte<it->start) return nullptr;
    return links.urls.c_str()+it->offset;
}

static void index_form(Page *p, View doc, View lower, View tag, size_t start)
{
    if (p->form.url[0]) return;
    string method = lowercase(attribute(tag,"method"));
    if (!method.empty() && method != "get") return;
    size_t end = lower.substr(0,start+16384).find("</form",start);
    if (end == View::npos) return;
    string action = attribute(tag,"action");
    if (action.empty()) action = p->source.url;
    char resolved[URL_SIZE];
    if (!resolve_url(p->source.url,action.c_str(),resolved)) return;
    if (!same_origin(resolved,p->source.url)) return;
    string name, prompt;
    View scope = lower.substr(0,end);
    for (size_t i=start; (i=scope.find("<input",i))!=View::npos;) {
        size_t j = scope.find('>',i+6);
        if (j == View::npos) return;
        View input = doc.substr(i+6,j-i-6);
        i = j+1;
        string type = lowercase(attribute(input,"type"));
        if (type == "submit" || type == "button" || type == "hidden") continue;
        if (!name.empty() || !(type.empty() || type=="text" || type=="search")) return;
        name = attribute(input,"name");
        prompt = attribute(input,"placeholder");
        if (prompt.empty()) prompt = attribute(input,"aria-label");
    }
    if (name.empty() || name.size() > 64 || name.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-." ) != string::npos) return;
    string url(resolved);
    url.resize(std::min(url.find('?'),url.size()));
    url += "?" + name + "=";
    if (url.size() >= URL_SIZE) return;
    strcpy(p->form.url,url.c_str());
    strcpy(p->form.title,display(prompt.empty() ? "Search this site" : prompt,143).c_str());
}

// Keep the actual HTTPS destination, rather than a search redirect.
static string search_target(string ref)
{
    size_t i = ref.find("uddg=");
    if (i != string::npos && ref.find("duckduckgo.com/l/?") != string::npos) i += 5;
    else if (!ref.compare(0,7,"/url?q=")) i = 7;
    else return ref;
    string url;
    while (i < ref.size() && ref[i] != '&') {
        if (ref[i] == '%') {
            if (i + 2 >= ref.size() || !isxdigit((unsigned char)ref[i+1]) ||
                !isxdigit((unsigned char)ref[i+2])) return {};
            url += (char)strtol(ref.substr(i+1,2).c_str(),nullptr,16);
            i += 3;
        } else url += ref[i++];
    }
    return url;
}

static string xml_field(View item, const char *tag)
{
    string open = string("<")+tag+">";
    string close = string("</")+tag+">";
    size_t i = item.find(open);
    if (i == View::npos) return {};
    i += open.size();
    size_t j = item.find(close,i);
    if (j == View::npos) return {};
    View value = item.substr(i,j-i);
    while (!value.empty() && isspace((unsigned char)value.front())) value.remove_prefix(1);
    while (!value.empty() && isspace((unsigned char)value.back())) value.remove_suffix(1);
    if (value.size()>=12 && value.substr(0,9)=="<![CDATA[" && value.substr(value.size()-3)=="]]>")
        value = value.substr(9,value.size()-12);
    return string(value.substr(0,4096));
}

static string rss_results(Page *p, View xml)
{
    size_t pos = 0;
    string summary;
    p->anchors = new InlineLinks;
    string name = display(html::plain(xml_field(xml.substr(0,xml.find("<item>")),"title")),143);
    if (!name.empty()) strcpy(p->source.title,name.c_str());
    while (p->count < MAX_LINKS && (pos = xml.find("<item>",pos)) != View::npos) {
        size_t end = xml.find("</item>",pos);
        if (end == View::npos) break;
        View item = xml.substr(pos,end-pos);
        pos = end+7;
        string title = display(html::plain(xml_field(item,"title")),143);
        string url = html::entities(xml_field(item,"link"));
        Link &l = p->links[p->count];
        if (title.empty() || url.compare(0,8,"https://") || url.find(char(0)) != string::npos ||
            !resolve_url(nullptr,url.c_str(),l.url)) continue;
        strcpy(l.title,title.c_str());
        ++p->count;
        summary += char(SECTION_BLOCK);
        html::appendLinkOffset(summary,p->anchors->add(l.url));
        summary += char(STYLE_CHANGE | STYLE_LINK);
        summary += std::to_string(p->count) + ". " + title;
        summary += char(STYLE_CHANGE);
        summary += "\n\n";
        string text = display(html::plain(xml_field(item,"description")),540);
        if (!text.empty() && text!=title) summary += text+"\n\n";
    }
    return summary;
}

static void index_links(Page *p, const string &src)
{
    string lower = lowercase(src);
    View doc(src);
    bool duck = View(p->source.url).find("https://lite.duckduckgo.com/lite/?") == 0;
    bool google = View(p->source.url).find("https://www.google.com/search?") == 0;
    p->results = duck || google;
    for (size_t i = 0; p->count < MAX_LINKS && (i = lower.find('<', i)) != string::npos;) {
        size_t j = lower.find('>', i + 1);
        if (j == string::npos) break;
        size_t start = i + 1;
        i = j + 1;
        View tag = View(lower).substr(start, j-start);
        View name = tag.substr(0, tag.find_first_of(" \n\t\r"));
        if (tag.substr(0, 3) == "!--") {
            size_t end = lower.find("-->", start);
            if (end == string::npos) break;
            i = end + 3;
        } else if (name == "script" || name == "style" || name == "template") {
            size_t end = lower.find("</" + string(name) + ">", i);
            if (end == string::npos) break;
            i = end + name.size() + 3;
        } else if (name == "form" && !p->results) {
            index_form(p,doc,lower,doc.substr(start+4,j-start-4),i);
        } else if (name == "title") {
            size_t end = lower.find("</title>", i);
            if (end == string::npos) continue;
            string title = display(html::plain(doc.substr(i, std::min<size_t>(end-i, 1024))), 143);
            if (!title.empty()) strcpy(p->source.title, title.c_str());
            i = end + 8;
        } else if (name == "a") {
            if (duck && tag.find("result-link") == View::npos) continue;
            size_t end = View(lower).substr(0, i + 4096).find("</a", i);
            if (end == string::npos) continue;
            string ref = attribute(doc.substr(start + 1, j-start-1),"href");
            if (p->results) {
                ref = search_target(ref);
                if (duck && (!ref.compare(0,23,"https://duckduckgo.com/"))) continue;
                if (ref.compare(0,8,"https://") || (google && ref.find("google.com/") != string::npos)) continue;
            }
            if (ref.find('\0') != string::npos) continue;
            Link &l = p->links[p->count];
            if (!resolve_url(p->source.url, ref.c_str(), l.url) || !strcmp(l.url, p->source.url)) continue;
            bool duplicate = false;
            for (int k = 0; k < p->count; ++k) if (!strcmp(p->links[k].url, l.url)) duplicate = true;
            if (duplicate) continue;
            string label = display(html::plain(doc.substr(i, std::min<size_t>(end-i, 1024))), 143);
            if (label.empty()) label = string(l.url + 8).substr(0, 143);
            strcpy(l.title, label.c_str());
            ++p->count;
            i = end + 3;
        }
    }
}

Page *failure(const char *message)
{
    Page *p = (Page *)calloc(1, sizeof(Page));
    if (p) strncpy(p->error, message, sizeof(p->error)-1);
    return p;
}

// A two-column table stays a table. Wider rows become header/value pairs.
static string tables(View input)
{
    if (input.find_first_of("\2\3")==View::npos && input.find("\177|")==View::npos)
        return string(input);
    string out;
    // Views point into the unmodified input. Keep complete header markup so
    // a long UTF-8 header or linked label cannot be cut mid-character.
    std::vector<View> headers;
    bool was_table = false;
    while (!input.empty() && out.size()<MAX_TEXT) {
        size_t end = input.find('\n');
        View line = input.substr(0,end);
        input.remove_prefix(end==View::npos ? input.size() : end+1);
        if (line=="\177|") {
            headers.clear();
            was_table=true;
            continue;
        }
        if (line.empty() && was_table) continue;
        if (line.empty() || (line[0]!=TABLE_ROW && line[0]!=TABLE_HEADER)) {
            if (was_table) {
                headers.clear();
                out += '\n';
            }
            was_table = false;
            out += line;
            if (end != View::npos) out += '\n';
            continue;
        }
        was_table = true;
        bool heading = line[0]==TABLE_HEADER && line.find(TABLE_ROW)==View::npos;
        size_t second=line.find_first_of("\2\3",1);
        bool wide=second!=View::npos && line.find_first_of("\2\3",second+1)!=View::npos;
        if (heading) headers.clear();
        // Keep the existing two-column representation for compact rows.
        // For wider rows, preserve all values, even past the header cache.
        size_t column=0;
        while (!line.empty() && out.size()<MAX_TEXT) {
            line.remove_prefix(1);
            size_t split=line.find_first_of("\2\3");
            View cell=line.substr(0,split);
            while (!cell.empty() && cell.front()==' ') cell.remove_prefix(1);
            while (!cell.empty() && cell.back()==' ') cell.remove_suffix(1);
            if (!wide) {
                if (!column && split==View::npos && cell.empty()) break;
                out += char(column ? CELL_BREAK : heading ? TABLE_HEADER : TABLE_ROW);
                out += cell;
            } else if (heading && column<64) {
                headers.push_back(cell);
            } else {
                out += char(heading ? TABLE_HEADER : TABLE_ROW);
                if (column<headers.size() && !headers[column].empty()) {
                    out += headers[column];
                    out += char(CELL_BREAK);
                }
                out += cell;
                out += '\n';
            }
            ++column;
            if (split==View::npos) break;
            line.remove_prefix(split);
        }
        if (column && (!wide || !heading)) out += '\n';
    }
    if (out.size()>MAX_TEXT) {
        size_t n = MAX_TEXT;
        while (n && (out[n]&0xc0)==0x80) --n;
        out.resize(n);
    }
    return out;
}

static unsigned add_image(Page *p, View attrs);

// Exclude scripts from candidate scoring too. JavaScript strings often contain
// literal HTML tags that would otherwise be selected as a readable block.
static void clean_markup(Page *page, string &src)
{
    string lower = lowercase(src);
    for (size_t i=0; (i=lower.find('<',i)) != string::npos;) {
        View tail = View(lower).substr(i);
        const char *closing = nullptr;
        if (tail.substr(0,7) == "<script") closing = "</script>";
        else if (tail.substr(0,6) == "<style") closing = "</style>";
        else if (tail.substr(0,4) == "<!--") closing = "-->";
        if (!closing) { ++i; continue; }
        size_t end = lower.find(closing,i+1);
        end = end == string::npos ? lower.size() : end + strlen(closing);
        if (tail.substr(0,7) != "<script" ||
            View(lower).substr(i,end-i).find("articlebody") == View::npos)
            std::fill(src.begin()+i,src.begin()+end,' ');
        i = end;
    }
    size_t wiki = lower.find("class=\"mw-content-ltr mw-parser-output\"");
    if (wiki != string::npos) {
        size_t start = lower.find('>',wiki);
        size_t end = lower.find("</main>",wiki);
        if (start != string::npos && end > start) {
            // Wikipedia infoboxes can contain paragraphs and nested tables.
            // Keep their photos in the gallery and show the first one above
            // the lead prose. If there is no lead, retain the original layout.
            unsigned table_depth=0;
            bool before_lead=true;
            View first_photo;
            string article = "<article>";
            size_t stop = std::min(end,src.size());
            for (size_t i=start+1;i<stop;) {
                if (src[i]!='<') { article += src[i++]; continue; }
                size_t first = i++;
                while (i<stop && src[i]!='>' && !isspace((unsigned char)src[i])) ++i;
                View tag = View(src).substr(first,i-first);
                char quote = 0;
                for (; i<stop; ++i) {
                    char c=src[i];
                    if (quote) { if (quote==c) quote=0; }
                    else if (c==39 || c==34) quote=c;
                    else if (c=='>') break;
                }
                if (i==stop) break;
                ++i;
                if (before_lead) {
                    if (tag=="<table") ++table_depth;
                    if (tag=="</table" && table_depth) --table_depth;
                    if (tag=="<img") {
                        View image=View(src).substr(first,i-first);
                        unsigned id=add_image(page,image.substr(4,image.size()-5));
                        if (id && first_photo.empty()) first_photo=image;
                    }
                    View markup=View(lower).substr(first,i-first);
                    if (!table_depth && tag=="<p" && markup.find("mw-empty-elt")==View::npos) {
                        article="<article>";
                        article.append(first_photo);
                        before_lead=false;
                    } else if (first-start>=180000 || tag=="<h2") before_lead=false;
                }
                if (tag=="<sup" && View(lower).substr(first,i-first).find("reference")!=View::npos) {
                    size_t close = lower.find("</sup>",i);
                    if (close<stop) i=close+6;
                } else if (tag=="<a" || tag=="<img") {
                    article.append(src,first,i-first);
                } else if (tag.size()<30) {
                    article += tag;
                    article += '>';
                }
            }
            article += "</article>";
            src.swap(article);
        }
    }
}

// Prefer the smallest width candidate that fills the display. Fall back to
// the widest smaller one, then the ordinary source for density descriptors.
static string image_source(View attrs)
{
    string candidates=attribute(attrs,"srcset");
    View rest=candidates, best;
    if (candidates.find("data:")!=string::npos) rest={};
    unsigned width=0;
    while (!rest.empty()) {
        size_t end=rest.find(',');
        View item=rest.substr(0,end);
        rest.remove_prefix(end==View::npos ? rest.size() : end+1);
        while (!item.empty() && isspace((unsigned char)item.front())) item.remove_prefix(1);
        size_t sep=item.find_first_of(" \t\n");
        if (sep==View::npos || !sep) continue;
        string size(item.substr(sep));
        char *tail=nullptr;
        unsigned long w=strtoul(size.c_str(),&tail,10);
        if (!w || w>16384 || *tail!='w') continue;
        if (!width || (width<IMAGE_DISPLAY ? w>width : w>=IMAGE_DISPLAY && w<width)) {
            width=w;
            best=item.substr(0,sep);
        }
    }
    if (!best.empty()) return string(best);
    string lazy=attribute(attrs,"data-src");
    return lazy.empty() ? attribute(attrs,"src") : lazy;
}

static unsigned add_image(Page *p, View attrs)
{
    for (auto key : {"width","height"}) {
        string size=attribute(attrs,key);
        char *end=nullptr;
        unsigned long n=strtoul(size.c_str(),&end,10);
        if (end!=size.c_str() && !*end && n<24) return 0;
    }
    string src=image_source(attrs);
    char url[URL_SIZE];
    if (src.empty() || src.find('\0')!=string::npos ||
        !resolve_url(p->source.url,src.c_str(),url) || !strcmp(url,p->source.url)) return 0;
    string path=lowercase(string(url).substr(0,strcspn(url,"?")));
    for (auto ext : {".svg",".gif",".avif",".webp",".ico"})
        if (path.size()>=strlen(ext) && !path.compare(path.size()-strlen(ext),strlen(ext),ext)) return 0;
    string alt=display(attribute(attrs,"alt"),143);
    for (int i=0;i<p->image_count;++i)
        if (!strcmp(url,p->images[i].url) && alt==p->images[i].title) return i+1;
    // Image IDs occupy one printable byte after the two-byte marker.
    static_assert('A'+IMAGE_COUNT-1 < 127);
    if (p->image_count>=IMAGE_COUNT) return 0;
    if (p->image_count%8==0) {
        int capacity=std::min(p->image_count+8,int(IMAGE_COUNT));
        Link *larger=(Link *)realloc(p->images,capacity*sizeof(Link));
        if (!larger) return 0;
        p->images=larger;
    }
    Link &photo=p->images[p->image_count++];
    strcpy(photo.url,url);
    strcpy(photo.title,alt.c_str());
    return p->image_count;
}

Page *parse_page(const char *url, const char *data, size_t len, bool plain)
{
    if (len>MAX_BODY) return failure("Page exceeds 512 KiB.");
    return parse_response(url,data,len,plain,false);
}

Page *parse_response(const char *url, const char *data, size_t len, bool plain, bool latin)
{
    if (len > MAX_BODY*MAX_BATCHES) return failure("Page exceeds the reading limit.");
    Page *p = failure("");
    if (!p) return nullptr;
    strncpy(p->source.url, url, URL_SIZE-1);
    string host(url);
    if (host.compare(0, 8, "https://") == 0) host.erase(0, 8);
    strncpy(p->source.title, host.substr(0, host.find('/')).c_str(), 143);
    string src(data, len);
    string meta = lowercase(src.substr(0,2048));
    if (latin || ((meta.find("iso-8859-1") != string::npos || meta.find("windows-1252") != string::npos)
        && meta.find("charset") != string::npos)) {
        src.clear();
        for (size_t i=0; i<len; ++i) {
            unsigned char c = data[i];
            if (c < 128) src += (char)c;
            else if (c < 160) src += c == 0x92 ? 39 : c == 0x96 ? '-' : ' ';
            else { src += (char)(0xc0 | (c>>6)); src += (char)(0x80 | (c&63)); }
        }
    }
    bool bing = View(url).find("https://www.bing.com/search?format=rss&") == 0;
    string text;
    if (plain) text = src;
    else if (bing || lowercase(src.substr(0,1024)).find("<rss")!=string::npos) {
        p->results = bing;
        p->feed = !bing;
        text = rss_results(p,src);
        if (!p->count) {
            strcpy(p->error,"No readable HTTPS links in this feed.");
            return p;
        }
    } else {
        index_links(p,src);
        if (!p->results) {
            clean_markup(p,src);
            p->anchors = new InlineLinks;
            text = html::extractReadableText(src,[&](View attributes, bool image) -> unsigned {
                if (image) return add_image(p,attributes);
                string ref=attribute(attributes,"href");
                char url[URL_SIZE];
                if (ref.empty() || ref.find('\0')!=string::npos ||
                    !resolve_url(p->source.url,ref.c_str(),url) || !strcmp(url,p->source.url)) return 0;
                return p->anchors->add(url);
            });
        }
    }
    if (p->results && !p->count) {
        strcpy(p->error,"No readable HTTPS results. Try a different query or search provider.");
        return p;
    }
    if (p->results) strcpy(p->source.title,"Search results");
    p->clipped = text.size() >= MAX_TEXT;
    if (text.empty() && p->form.url[0]) text = "Use the search field above or press A.";
    if (text.empty() && p->count) text = "Open Links to browse this page.";
    if (text.empty()) strcpy(p->error, "No readable text. This site may need JavaScript.");
    else {
        string shown = display(text, MAX_TEXT, true);
        if (!plain) shown = tables(shown);
        // A table containing only a photo may have no text after layout.
        if (p->image_count && shown.find_first_not_of(" \n\002\003\004")==string::npos)
            shown="\177!A";
        if (p->anchors) p->anchors->bind(shown);
        if (shown.size()>=MAX_TEXT) p->clipped = true;
        if (p->clipped) shown += "\n\n[Text limit reached]";
        p->text = strdup(shown.c_str());
    }
    return p;
}

void discard(Page *p)
{
    if (p) { delete p->anchors; free(p->images); free(p->text); }
    free(p);
}

// Parse a contiguous prefix so a tag, entity or glyph split across two
// downloads is reassembled before article selection and text layout.
Page *parse_batch(const char *url, const char *data, size_t len, bool plain, bool latin, unsigned batch)
{
    if (!batch || batch > MAX_BATCHES) return failure("Invalid page size.");
    size_t limit = batch * MAX_BODY;
    Page *p = parse_response(url,data,std::min(len,limit),plain,latin);
    if (!p || len <= limit || p->clipped) return p;
    if (batch < MAX_BATCHES) {
        p->next_batch = batch+1;
        if (!p->text || !*p->text) {
            free(p->text);
            p->text = strdup("No readable text in this part. Load more to continue.");
            p->error[0] = 0;
        }
    } else if (p->text) {
        string note = string(p->text)+"\\n\\n[End of 2 MiB preview]";
        free(p->text);
        p->text = strdup(note.c_str());
    } else strcpy(p->error,"No readable text in the first 2 MiB.");
    return p;
}
