#pragma once
#include <functional>
#include <string>
#include <vector>

// Text fitting for the now-playing panel. All strings are UTF-8; cuts only happen
// between whole characters. Widths come from the caller (the real font on the board).
using Measure = std::function<int(const std::string&)>;

// Keeps only characters the on-screen font has: U+0020-007E, U+00A0-00FF and
// – — ‘ ’ “ ” … (U+2013, 2014, 2018, 2019, 201C, 201D, 2026). Every other character,
// control character or invalid UTF-8 byte becomes one '?'.
// MUST match the glyph list in tools/make_font.py.
std::string sanitizeForFont(const std::string& utf8);

// Returns s if it fits in maxW, else the longest start of it (trailing spaces dropped)
// followed by "…" that fits. "" for empty input.
std::string ellipsize(const std::string& s, int maxW, const Measure& m);

// Word-wraps s to at most 2 lines of maxW. A word wider than a line is split between
// characters. If text is left over, the 2nd line ends in "…". Empty input -> no lines.
std::vector<std::string> wrapTitle(const std::string& s, int maxW, const Measure& m);
