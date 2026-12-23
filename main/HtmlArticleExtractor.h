// SPDX-License-Identifier: MIT
// Adapted December 2026 from Chris Diana’s crosspoint-reader-rss fork.
// See LICENSE.crosspoint for the original MIT notice and ../NOTICE.md for provenance.
#include <string_view>
#pragma once

#include <string>
#include <functional>

namespace HtmlArticleExtractor {
std::string attribute(std::string_view tag, std::string_view key);
std::string plain(std::string_view html);
std::string entities(const std::string& value);

// Return a nonzero offset for an actionable anchor, zero to keep plain text.
void appendLinkOffset(std::string& out, unsigned offset);
using LinkResolver = std::function<unsigned(std::string_view)>;
std::string extractReadableText(const std::string& html, const LinkResolver& resolve = {});

}
