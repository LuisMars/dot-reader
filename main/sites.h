// SPDX-License-Identifier: GPL-3.0-or-later
// Built-in directory. See CONTRIBUTING.md for adding a site or language.
#pragma once
#include "reader.h"

typedef enum { ALL_SITES, EN, ES, LANGUAGE_COUNT } Language;
static const struct { char code[3]; const char *name; } languages[LANGUAGE_COUNT] = {
    [ALL_SITES] = {"", "All"},
    [EN] = {"en", "English"},
    [ES] = {"es", "Español"},
};

// Language, {direct page or feed, display name}, optional full site to shorten.
static const struct { Language language; Link link; const char *alias; } sites[] = {
    {EN, {"https://en.wikipedia.org/wiki/Main_Page", "Wikipedia"}, "en.wikipedia.org"},
    {ES, {"https://es.wikipedia.org/wiki/Wikipedia:Portada", "Wikipedia ES"}, "es.wikipedia.org"},
    {EN, {"https://kode.diy/", "Kode Dot"}, ""},
    {EN, {"https://docs.kode.diy/", "Kode Docs"}, ""},
    {ES, {"https://feeds.bbci.co.uk/mundo/rss.xml", "BBC Mundo"}, "www.bbc.com/mundo"},
    {ES, {"https://elpais.com/rss/elpais/portada.xml", "El País"}, "elpais.com"},
    {EN, {"https://lite.cnn.com/", "CNN Lite"}, "www.cnn.com"},
    {EN, {"https://feeds.bbci.co.uk/news/rss.xml", "BBC News"}, "www.bbc.com/news"},
    {EN, {"https://www.theguardian.com/world/rss", "The Guardian"}, "www.theguardian.com/world"},
    {EN, {"https://www.wired.com/feed/rss", "WIRED"}, "www.wired.com"},
    {EN, {"https://feeds.arstechnica.com/arstechnica/index", "Ars Technica"}, "arstechnica.com"},
    {EN, {"https://techcrunch.com/feed/", "TechCrunch"}, "techcrunch.com"},
    {EN, {"https://www.technologyreview.com/feed/", "MIT Technology Review"}, "www.technologyreview.com"},
    {EN, {"https://www.raspberrypi.com/news/feed/", "Raspberry Pi"}, "www.raspberrypi.com/news"},
    {ES, {"https://www.microsiervos.com/", "Microsiervos"}, ""},
    {EN, {"https://www.nasa.gov/feed/", "NASA"}, "www.nasa.gov"},
    {EN, {"https://hackaday.com/", "Hackaday"}, ""},
    {EN, {"https://blog.arduino.cc/", "Arduino Blog"}, ""},
    {EN, {"https://www.gutenberg.org/browse/scores/top", "Project Gutenberg"}, ""},
    {ES, {"https://espndeportes.espn.com/espn/rss/news", "ESPN Deportes"}, "espndeportes.espn.com"},
    {EN, {"https://feeds.npr.org/1001/rss.xml", "NPR News"}, "www.npr.org"},
    {ES, {"https://www.nasa.gov/es/feed/", "NASA en español"}, "www.nasa.gov/es"},
    {EN, {"https://www.atlasobscura.com/feeds/latest", "Atlas Obscura"}, "www.atlasobscura.com"},
    {ES, {"https://www.xataka.com/index.xml", "Xataka"}, "www.xataka.com"},
    {EN, {"https://www.smithsonianmag.com/rss/latest_articles/", "Smithsonian"}, "www.smithsonianmag.com"},
    {ES, {"https://www.directoalpaladar.com/index.xml", "Directo al Paladar"}, "www.directoalpaladar.com"},
    {EN, {"https://www.quantamagazine.org/feed/", "Quanta Magazine"}, "www.quantamagazine.org"},
    {ES, {"https://www.genbeta.com/index.xml", "Genbeta"}, "www.genbeta.com"},
    {EN, {"https://www.nintendolife.com/feeds/latest", "Nintendo Life"}, "www.nintendolife.com"},
    {ES, {"https://www.espinof.com/index.xml", "Espinof"}, "www.espinof.com"},
    {ES, {"https://docs.kode.diy/es/", "Kode Docs ES"}, ""},
    {ES, {"https://www.muyinteresante.com/feed/", "Muy Interesante"}, "www.muyinteresante.com"},
    {ES, {"https://www.jotdown.es/feed/", "Jot Down"}, "www.jotdown.es"},
    {ES, {"https://www.zendalibros.com/feed/", "Zenda"}, "www.zendalibros.com"},
    {ES, {"https://www.vidaextra.com/index.xml", "VidaExtra"}, "www.vidaextra.com"},
    {ES, {"https://www.diariodelviajero.com/index.xml", "Diario del Viajero"}, "www.diariodelviajero.com"},
    {ES, {"https://www.motorpasion.com/index.xml", "Motorpasión"}, "www.motorpasion.com"},
    {ES, {"https://www.vitonica.com/index.xml", "Vitónica"}, "www.vitonica.com"},
    {ES, {"https://www.eltiempo.com/rss/colombia.xml", "El Tiempo Colombia"}, "www.eltiempo.com/colombia"},
    {ES, {"https://www.fayerwayer.com/arc/outboundfeeds/rss/", "FayerWayer"}, "www.fayerwayer.com"},
};
