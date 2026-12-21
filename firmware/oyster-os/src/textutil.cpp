#include "textutil.h"

#include <cctype>

namespace dk {

std::string sanitizeAscii(const std::string &s) {
  std::string o;
  o.reserve(s.size());
  for (size_t i = 0; i < s.size();) {
    unsigned char c = (unsigned char)s[i];
    if (c < 0x80) {
      if (c == '\r') { i++; continue; }
      if (c == '\n' || c == '\t' || (c >= 0x20 && c < 0x7f)) o += (c == '\t') ? ' ' : (char)c;
      i++;
      continue;
    }
    size_t len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : 2;
    if (c == 0xE2 && i + 2 < s.size() && (unsigned char)s[i + 1] == 0x80) {
      switch ((unsigned char)s[i + 2]) {
        case 0x98: case 0x99: o += '\''; break;
        case 0x9C: case 0x9D: o += '"'; break;
        case 0x93: case 0x94: o += '-'; break;
        case 0xA6: o += "..."; break;
        case 0xA2: o += '*'; break;
        default: o += '?';
      }
    } else {
      o += '?';
    }
    i += len;
  }
  return o;
}

std::vector<std::string> wrapText(const std::string &s, size_t cols) {
  std::vector<std::string> lines;
  if (cols == 0) return lines;
  size_t start = 0;
  while (start <= s.size()) {
    size_t nl = s.find('\n', start);
    std::string para = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
    std::string cur;
    size_t i = 0;
    while (i < para.size()) {
      while (i < para.size() && para[i] == ' ') i++;
      size_t j = i;
      while (j < para.size() && para[j] != ' ') j++;
      std::string word = para.substr(i, j - i);
      i = j;
      if (word.empty()) break;
      while (word.size() > cols) {
        if (!cur.empty()) { lines.push_back(cur); cur.clear(); }
        lines.push_back(word.substr(0, cols));
        word = word.substr(cols);
      }
      if (cur.empty()) cur = word;
      else if (cur.size() + 1 + word.size() <= cols) cur += " " + word;
      else { lines.push_back(cur); cur = word; }
    }
    lines.push_back(cur);
    if (nl == std::string::npos) break;
    start = nl + 1;
  }
  return lines;
}

std::string clip(const std::string &s, size_t n) { return s.size() <= n ? s : s.substr(0, n); }

std::string lower(const std::string &s) {
  std::string o = s;
  for (auto &c : o) c = (char)std::tolower((unsigned char)c);
  return o;
}

std::string trim(const std::string &s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
  return s.substr(a, b - a);
}

std::vector<std::string> splitWords(const std::string &s) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    size_t j = i;
    while (j < s.size() && s[j] != ' ' && s[j] != '\t') j++;
    if (j > i) out.push_back(s.substr(i, j - i));
    i = j;
  }
  return out;
}

}  // namespace dk
