// Pure text helpers (no Arduino headers, so they compile on the host for `pio test -e native`).
#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace dk {

// Map UTF-8 to printable ASCII for the built-in font (curly quotes, dashes, ellipsis, else '?'). Drops '\r', tabs become spaces.
std::string sanitizeAscii(const std::string &s);
// Word-wrap to `cols` columns. Honors '\n', hard-breaks words longer than a line. Blank paragraphs become blank lines.
std::vector<std::string> wrapText(const std::string &s, size_t cols);
// Clip to n bytes (ASCII-only input assumed).
std::string clip(const std::string &s, size_t n);
// Lower-case ASCII copy.
std::string lower(const std::string &s);
// Trim spaces/tabs/CR/LF at both ends.
std::string trim(const std::string &s);
// Split on whitespace.
std::vector<std::string> splitWords(const std::string &s);

}  // namespace dk
