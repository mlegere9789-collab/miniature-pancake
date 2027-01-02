#pragma once

// SQ16 drafting: text search with the bit-coded matching rules of the variable FINDMATCH (header only, namespace dino8::kernel::cad2d::sq16).
//   1 diacritics  : accents must match; without it a letter with an accent equals the plain letter and combining accent marks are skipped;
//   2 wildcards   : the query is a wildcard pattern (# digit, @ letter, . any character that is no letter or digit, * any string, ? any one character, [abc] [a-f] [~abc] sets, the reverse quote
//                   takes the next character literally); without it every character of the query stands for itself;
//   4 whole words : a hit must not cut a word: a hit that starts (ends) with a word character may not have a letter, digit, underscore or other word character just before (after) it;
//   8 match case  : capitals and small letters differ; without it they are equal;
//   16 half/full width: full-width forms of the ASCII characters (U+FF01 to U+FF5E, and the ideographic space) differ from the plain characters; without it they are equal.
// 0 means every rule is off. Text and query are UTF-8; the hits are byte offsets and lengths in the text, leftmost first, each as long as possible, not overlapping.
// Letters with accents are known for the Latin-1 supplement (U+00C0 to U+00FF); a combining accent mark (U+0300 to U+036F) after a letter belongs to that letter in a hit.
// A leading ~ is not a search pattern (finds nothing) when wildcards are on.

#include <cctype>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_text.h"

namespace dino8::kernel::cad2d::sq16 {

constexpr int kFindDiacritics = 1, kFindWildcards = 2, kFindWholeWords = 4, kFindMatchCase = 8, kFindWidth = 16;

namespace fdetail {
struct Cp {
  uint32_t cp = 0;
  size_t begin = 0, end = 0;  // the bytes of the character in the text (a combining mark is part of the character it follows)
};
inline bool Decode(const std::string& s, std::vector<Cp>& out) {
  out.clear();
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    size_t n = 1;
    uint32_t cp = c;
    if (c >= 0xF0 && c <= 0xF4) { n = 4; cp = c & 0x07; }
    else if (c >= 0xE0) { n = 3; cp = c & 0x0F; }
    else if (c >= 0xC2) { n = 2; cp = c & 0x1F; }
    else if (c >= 0x80) return false;
    if (c >= 0xF5 || i + n > s.size()) return false;
    for (size_t k = 1; k < n; ++k) {
      const unsigned char cc = static_cast<unsigned char>(s[i + k]);
      if ((cc & 0xC0) != 0x80) return false;
      cp = (cp << 6) | (cc & 0x3F);
    }
    out.push_back({cp, i, i + n});
    i += n;
  }
  return true;
}
// The plain letter of a Latin-1 letter with an accent (0 when it has none): the base letter of its canonical decomposition.
inline uint32_t PlainLetter(uint32_t cp) {
  if (cp >= 0xC0 && cp <= 0xC5) return 'A';
  if (cp == 0xC7) return 'C';
  if (cp >= 0xC8 && cp <= 0xCB) return 'E';
  if (cp >= 0xCC && cp <= 0xCF) return 'I';
  if (cp == 0xD1) return 'N';
  if (cp >= 0xD2 && cp <= 0xD6) return 'O';
  if (cp >= 0xD9 && cp <= 0xDC) return 'U';
  if (cp == 0xDD) return 'Y';
  if (cp >= 0xE0 && cp <= 0xE5) return 'a';
  if (cp == 0xE7) return 'c';
  if (cp >= 0xE8 && cp <= 0xEB) return 'e';
  if (cp >= 0xEC && cp <= 0xEF) return 'i';
  if (cp == 0xF1) return 'n';
  if (cp >= 0xF2 && cp <= 0xF6) return 'o';
  if (cp >= 0xF9 && cp <= 0xFC) return 'u';
  if (cp == 0xFD || cp == 0xFF) return 'y';
  return 0;
}
inline bool Combining(uint32_t cp) { return cp >= 0x300 && cp <= 0x36F; }
inline bool WordCp(uint32_t cp) {
  if (cp < 0x80) return std::isalnum(static_cast<int>(cp)) != 0 || cp == '_';
  if ((cp >= 0xA0 && cp <= 0xBF) || cp == 0xD7 || cp == 0xF7 || (cp >= 0x2000 && cp <= 0x206F) || (cp >= 0x3000 && cp <= 0x303F)) return false;
  return true;
}
// The characters of `s` after the folds the rules ask for, as one byte each (ASCII as itself, every other character as a byte from 0x80 up taken from `alphabet`), with the byte range of each.
struct Folded {
  std::string chars;
  std::vector<std::pair<size_t, size_t>> range;
  std::vector<bool> word;
};
inline bool Fold(const std::vector<Cp>& in, int rules, std::vector<uint32_t>& alphabet, Folded& out) {
  out = Folded();
  for (const Cp& c : in) {
    uint32_t cp = c.cp;
    if ((rules & kFindWidth) == 0) {
      if (cp >= 0xFF01 && cp <= 0xFF5E) cp -= 0xFEE0;
      else if (cp == 0x3000) cp = 0x20;
    }
    if ((rules & kFindDiacritics) == 0) {
      if (Combining(cp) && !out.chars.empty()) { out.range.back().second = c.end; continue; }
      const uint32_t plain = PlainLetter(cp);
      if (plain) cp = plain;
    }
    if ((rules & kFindMatchCase) == 0) {
      if (cp < 0x80) cp = static_cast<uint32_t>(std::tolower(static_cast<int>(cp)));
      else if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) cp += 0x20;
    }
    char ch = 0;
    if (cp < 0x80) ch = static_cast<char>(cp);
    else {
      size_t k = 0;
      while (k < alphabet.size() && alphabet[k] != cp) ++k;
      if (k == alphabet.size()) {
        if (alphabet.size() >= 128) return false;
        alphabet.push_back(cp);
      }
      ch = static_cast<char>(0x80 + k);
    }
    out.chars.push_back(ch);
    out.range.push_back({c.begin, c.end});
    out.word.push_back(WordCp(cp));
  }
  return true;
}
}  // namespace fdetail

// The hits of `query` in `text` under `rules`. False for text or query that is not UTF-8 (hits empty). No hits for an empty query, or a wildcard pattern that is not valid or starts with ~.
inline bool FindWithRules(const std::string& text, const std::string& query, int rules, std::vector<std::pair<size_t, size_t>>& hits) {
  using namespace fdetail;
  hits.clear();
  std::vector<Cp> t, q;
  if (!Decode(text, t) || !Decode(query, q)) return false;
  std::vector<uint32_t> alphabet;
  Folded ft, fq;
  if (!Fold(t, rules, alphabet, ft) || !Fold(q, rules, alphabet, fq)) return false;
  if (fq.chars.empty() || ft.chars.empty()) return true;
  std::string pattern;
  if ((rules & kFindWildcards) != 0) {
    if (fq.chars[0] == '~') return true;
    pattern = fq.chars;
  } else {
    for (char c : fq.chars) {
      if (std::string("#@.*?~[]`").find(c) != std::string::npos) pattern.push_back('`');
      pattern.push_back(c);
    }
  }
  std::vector<wild_detail::Tok> toks;
  if (!wild_detail::Parse(pattern, toks)) return true;
  const size_t n = ft.chars.size();
  size_t i = 0;
  while (i < n) {
    size_t best = 0;
    for (size_t len = n - i; len >= 1; --len) {
      if ((rules & kFindWholeWords) != 0) {
        if (i > 0 && ft.word[i - 1] && ft.word[i]) continue;
        if (i + len < n && ft.word[i + len - 1] && ft.word[i + len]) continue;
      }
      if (wild_detail::MatchToks(ft.chars.substr(i, len), toks, true)) { best = len; break; }
    }
    if (best > 0) {
      hits.push_back({ft.range[i].first, ft.range[i + best - 1].second - ft.range[i].first});
      i += best;
    } else {
      ++i;
    }
  }
  return true;
}
// The same with the rules of the variable FINDMATCH.
inline bool FindWithStore(const sv::Store& s, const std::string& text, const std::string& query, std::vector<std::pair<size_t, size_t>>& hits) {
  return FindWithRules(text, query, static_cast<int>(s.Num("FINDMATCH")), hits);
}

}  // namespace dino8::kernel::cad2d::sq16
