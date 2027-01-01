// Shared checks of the census57 family: one function per clause of one Register row. Expected values are in
// data/fam_censusfiftyseven_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/bim_parameter_table.h"
#include "dino8/kernel/model_settings_table.h"
#include "data/fam_censusfiftyseven_data.h"
#include "fam_censusfiftyseven_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusfiftyseven {

namespace ms = dino8::kernel::parametertable;
namespace mk = dino8::kernel::modelsettings;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

// A short printable label for an offered text (the long ones are cut).
inline std::string Short(const std::string& s) {
  std::string out;
  for (char ch : s.substr(0, 24)) out += (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) >= 0x7f) ? '?' : ch;
  return out + (s.size() > 24 ? "..." : "");
}

inline std::vector<std::string> Lines(const std::string& text) {
  std::vector<std::string> out;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    if (nl == std::string::npos) nl = text.size();
    out.push_back(text.substr(pos, nl - pos));
    pos = nl + 1;
  }
  return out;
}

inline const RowCase& RowFor(const char* row) {
  for (const RowCase& c : k_rows)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a row case").c_str());
  return k_rows.front();
}

// the first accepted text whose canonical spelling is not the default
inline std::pair<std::string, std::string> Alt(const RowCase& c) {
  for (const auto& a : c.accept)
    if (std::string(a.second) != c.def) return {a.first, a.second};
  return {"", ""};
}

inline bool Has(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

inline char KindLetter(mk::Kind k) {
  switch (k) {
    case mk::Kind::Switch: return 'b';
    case mk::Kind::Choice: return 'c';
    case mk::Kind::Whole: return 'i';
    case mk::Kind::Real: return 'r';
    case mk::Kind::Colour: return 'k';
    case mk::Kind::Text: return 't';
  }
  return '?';
}

// The setting builders and the kind rules of the shared table, checked on specs built here with bounds the registry does not use.
// Expected values are written by hand from the rules in the table's header comment, not read from the code.
inline void CheckBuilders(const char* row) {
  struct Offer {
    const char* text;
    const char* want;  // canonical spelling, or nullptr when refused
  };
  auto run = [&](const mk::Spec& sp, const char* name, const std::vector<Offer>& offers) {
    for (const Offer& o : offers) {
      std::string canon = "unset", msg;
      const bool ok = mk::Canonical(sp, o.text, canon, msg);
      const std::string label = std::string(name) + " " + Short(o.text);
      Ck(ok == (o.want != nullptr), row, label.c_str(), o.want ? "the text is accepted" : "the text is refused");
      if (o.want) Ck(canon == o.want, row, label.c_str(), std::string("canonical ") + o.want + ", got " + canon);
      else Ck(Has(msg, sp.key), row, label.c_str(), "the message names the setting, got '" + msg + "'");
    }
  };
  const mk::Spec w = mk::MkWhole("w.k", 5, 3, 9);
  Ck(w.kind == mk::Kind::Whole && w.def == "5" && w.lo == 3 && w.hi == 9 && w.key == "w.k", row, "whole", "the whole number builder keeps kind, default and bounds");
  run(w, "whole", {{"3", "3"}, {"9", "9"}, {"5", "5"}, {"2", nullptr}, {"10", nullptr}, {"-3", nullptr}, {"0", nullptr}, {"+4", "4"}, {"x", nullptr}});
  const mk::Spec rin = mk::MkReal("r.k", 1.5, -5.0, 5.0, false);
  Ck(rin.kind == mk::Kind::Real && rin.def == "1.5" && rin.lo == -5.0 && rin.hi == 5.0 && !rin.lo_excl, row, "real", "the real builder keeps kind, default, bounds and inclusion");
  run(rin, "real", {{"-5", "-5"}, {"5", "5"}, {"0", "0"}, {"-0", "0"}, {"-0.0", "0"}, {"0.25", "0.25"}, {"-5.0001", nullptr}, {"5.0001", nullptr}, {".", nullptr}, {"+", nullptr}, {"-", nullptr}, {"e5", nullptr}, {"", nullptr}, {"1e", nullptr}, {"1.5.2", nullptr}, {"2.", "2"}, {".5", "0.5"},
                        // the nearest doubles around each bound and 5e-13 of the bound beyond it (17 digit texts parse to exactly that double; canonical text is ten digits)
                        {"-5.000000000000001", nullptr}, {"-4.999999999999999", "-5"}, {"-5.0000000000025", nullptr}, {"5.000000000000001", nullptr}, {"4.999999999999999", "5"}, {"5.0000000000025", nullptr}});
  const mk::Spec rex = mk::MkReal("x.k", 2, 0.5, 2.5, true);
  Ck(rex.def == "2" && rex.lo == 0.5 && rex.hi == 2.5 && rex.lo_excl, row, "real", "the exclusive real builder keeps its bounds and exclusion");
  run(rex, "real above", {{"0.5", nullptr}, {"0.50001", "0.50001"}, {"2.5", "2.5"}, {"2.50001", nullptr}, {"0", nullptr},
                              {"0.5000000000000001", "0.5"}, {"0.49999999999999994", nullptr}, {"0.49999999999975", nullptr}, {"2.5000000000000004", nullptr}, {"2.4999999999999996", "2.5"}, {"2.50000000000125", nullptr}});
  const mk::Spec tx = mk::MkText("t.k", "dflt", 5, false);
  Ck(tx.kind == mk::Kind::Text && tx.def == "dflt" && tx.max_len == 5 && !tx.allow_empty, row, "text", "the text builder keeps kind, default, length and emptiness");
  run(tx, "text", {{"abcde", "abcde"}, {"abcdef", nullptr}, {"", nullptr}, {"  ", nullptr}, {" ab ", "ab"}, {"a\001", nullptr}, {"a\177", nullptr}, {"a b", "a b"}});
  const mk::Spec te = mk::MkText("e.k", "", 3, true);
  run(te, "text or empty", {{"", ""}, {"abc", "abc"}, {"abcd", nullptr}});
  const mk::Spec ch = mk::MkChoice("c.k", {"aa", "bb"}, "bb");
  Ck(ch.kind == mk::Kind::Choice && ch.def == "bb" && ch.words.size() == 2 && ch.words[0] == "aa" && ch.words[1] == "bb", row, "choice", "the word list builder keeps kind, default and words");
  run(ch, "choice", {{"AA", "aa"}, {" bb ", "bb"}, {"cc", nullptr}, {"a", nullptr}, {"aab", nullptr}, {"", nullptr}});
  const mk::Spec sw = mk::MkSwitch("s.k", true);
  Ck(sw.kind == mk::Kind::Switch && sw.def == "true" && mk::MkSwitch("s.k", false).def == "false", row, "switch", "the switch builder keeps kind and default");
  run(sw, "switch", {{"ON", "true"}, {"Off", "false"}, {"1", "true"}, {"0", "false"}, {" TRUE\t", "true"}, {"yes", nullptr}, {"", nullptr}, {"2", nullptr}});
  Ck(mk::TrimBlanks("") == "" && mk::TrimBlanks("   ") == "" && mk::TrimBlanks(" \t a b \t ") == "a b" && mk::TrimBlanks("x") == "x" && mk::TrimBlanks(" x") == "x" && mk::TrimBlanks("x ") == "x" && mk::TrimBlanks("\t") == "", row, "trim", "blanks and tabs are removed from both ends only");
  Ck(mk::Lower("AbC1") == "abc1" && mk::Lower("") == "", row, "lower", "letters are lower cased");
  Ck(mk::RealText(0.1) == "0.1" && mk::RealText(25) == "25" && mk::RealText(1234567.5) == "1234567.5" && mk::RealText(1.0 / 3.0) == "0.3333333333", row, "realtext", "real text has ten significant digits");
  Ck(mk::AllDigits("123", 0) && !mk::AllDigits("", 0) && !mk::AllDigits("1", 1) && !mk::AllDigits("1a", 0) && mk::AllDigits("-12", 1) && !mk::AllDigits("12", 3), row, "digits", "digit runs");
}

inline void CheckDeclared(const char* row) {
  CheckBuilders(row);
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  ms::Model m;
  Ck(ms::Registry().size() == all.size(), row, "count", "the registry holds exactly the declared settings, " + std::to_string(all.size()));
  const ms::Spec* sp = ms::FindSpec(c.key);
  Ck(sp != nullptr, row, c.key, "the setting is declared");
  if (sp) {
    Ck(KindLetter(sp->kind) == c.kind, row, c.key, std::string("kind letter ") + c.kind);
    Ck(sp->def == c.def, row, c.key, "default " + std::string(c.def) + ", got " + sp->def);
  }
  Ck(ms::FindSpec(std::string(c.key) + "x") == nullptr, row, c.key, "a longer key is not declared");
  Ck(ms::FindSpec(std::string(c.key).substr(1)) == nullptr, row, c.key, "a shorter key is not declared");
  Ck(m.Has(c.key) && !m.Has("nosuch.key"), row, c.key, "a new model has the setting and no unknown one");
  Ck(m.Get(c.key) == c.def, row, c.key, "a new model holds the default " + std::string(c.def) + ", got " + m.Get(c.key));
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, c.key, "a new model has empty lists");
  const std::vector<std::string> lines = Lines(m.Save());
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    Ck(lines[i] == std::string(all[i].key) + "=" + all[i].def, row, all[i].key, "saved line " + std::to_string(i) + " is key=default in key order, got " + lines[i]);
    const ms::Spec* other = ms::FindSpec(all[i].key);
    Ck(other && KindLetter(other->kind) == all[i].kind && other->def == all[i].def, row, all[i].key, "kind and default of every declared setting");
  }
}

inline void CheckAccepts(const char* row) {
  const RowCase& c = RowFor(row);
  for (const auto& a : c.accept) {
    ms::Model m;
    std::string msg;
    const bool ok = m.Set(c.key, a.first, msg);
    Ck(ok, row, Short(a.first).c_str(), "the text is accepted: " + msg);
    Ck(m.Get(c.key) == a.second, row, Short(a.first).c_str(), "stored as " + std::string(a.second) + ", got " + m.Get(c.key));
    if (c.kind == 'i' || c.kind == 'r') Ck(m.Number(c.key) == std::strtod(a.second, nullptr), row, Short(a.first).c_str(), "the number read back equals the stored text");
    Ck(Has(m.Save(), std::string(c.key) + "=" + a.second + "\n"), row, Short(a.first).c_str(), "the saved text carries the canonical line");
    const size_t depth = std::string(a.second) == c.def ? 0 : 1;
    Ck(m.UndoDepth() == depth, row, Short(a.first).c_str(), "the undo list holds " + std::to_string(depth) + " entries");
  }
}

inline void CheckRefuses(const char* row) {
  const RowCase& c = RowFor(row);
  const auto alt = Alt(c);
  for (int from_alt = 0; from_alt < 2; ++from_alt) {
    for (const char* r : c.refuse) {
      ms::Model m;
      std::string msg, msg2;
      if (from_alt) Ck(m.Set(c.key, alt.first, msg2), row, "alt", "the alternative value is accepted first");
      const std::string before = m.Get(c.key);
      const std::string save_before = m.Save();
      const size_t depth = m.UndoDepth();
      const bool ok = m.Set(c.key, r, msg);
      const std::string label = "refused text #" + Short(r);
      Ck(!ok, row, label.c_str(), "the text is refused");
      Ck(Has(msg, c.key), row, label.c_str(), "the message names the setting, got '" + msg + "'");
      Ck(m.Get(c.key) == before, row, label.c_str(), "the stored value is unchanged");
      Ck(m.Save() == save_before, row, label.c_str(), "the saved text is unchanged");
      Ck(m.UndoDepth() == depth && m.RedoDepth() == 0, row, label.c_str(), "the lists are unchanged");
    }
  }
  ms::Model m;
  std::string msg;
  Ck(!m.Set("nosuch.key", "1", msg) && Has(msg, "nosuch.key"), row, "unknown", "a key that is not declared is refused with a message naming it");
  Ck(!m.Set(std::string(c.key) + "x", "1", msg), row, "longer", "a longer key is refused");
}

inline void CheckSaveReload(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  ms::Model m;
  std::string msg;
  Ck(m.Set(c.key, alt.first, msg), row, "alt", "the alternative value is accepted");
  const std::string text = m.Save();
  const std::vector<std::string> lines = Lines(text);
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    const std::string want = std::string(all[i].key) + "=" + (std::string(all[i].key) == c.key ? alt.second : std::string(all[i].def));
    Ck(lines[i] == want, row, all[i].key, "saved line " + want + ", got " + lines[i]);
  }
  ms::Model back;
  Ck(back.Load(text) == 0, row, "load", "the saved text loads without a bad line");
  Ck(back.Get(c.key) == alt.second, row, "load", "the value comes back as " + alt.second + ", got " + back.Get(c.key));
  Ck(back.UndoDepth() == 0 && back.RedoDepth() == 0, row, "load", "a loaded model starts with empty lists");
  Ck(back.Save() == text, row, "load", "the loaded model saves the same text");
}

inline void CheckLoad(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  for (const LoadCase& l : c.loads) {
    ms::Model m;
    std::string msg;
    Ck(m.Set(c.key, alt.first, msg), row, "prepare", "the alternative value is set before loading");
    const int bad = m.Load(l.text);
    const std::string label = "text " + Short(l.text);
    Ck(bad == l.bad, row, label.c_str(), "bad lines " + std::to_string(l.bad) + ", got " + std::to_string(bad));
    Ck(m.Get(c.key) == l.value, row, label.c_str(), "value " + std::string(l.value) + ", got " + m.Get(c.key));
    Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, label.c_str(), "the lists are empty after a load");
    for (const Declared& d : all)
      if (std::string(d.key) != c.key) Ck(m.Get(d.key) == d.def, row, d.key, "every other setting is at its default after a load");
  }
}

inline void CheckUndoRedo(const char* row) {
  const RowCase& c = RowFor(row);
  ms::Model m;
  int n = 0;
  for (const Step& s : c.script) {
    const std::string label = "step " + std::to_string(n++);
    bool ok = false;
    std::string msg;
    if (s.op == 'S') ok = m.Set(c.key, s.text, msg);
    else if (s.op == 'U') ok = m.Undo();
    else ok = m.Redo();
    Ck(ok == s.ok, row, label.c_str(), std::string("result ") + (s.ok ? "true" : "false"));
    Ck(m.Get(c.key) == s.value, row, label.c_str(), "value " + std::string(s.value) + ", got " + m.Get(c.key));
    Ck(m.UndoDepth() == static_cast<size_t>(s.undo_depth), row, label.c_str(), "undo depth " + std::to_string(s.undo_depth) + ", got " + std::to_string(m.UndoDepth()));
    Ck(m.RedoDepth() == static_cast<size_t>(s.redo_depth), row, label.c_str(), "redo depth " + std::to_string(s.redo_depth) + ", got " + std::to_string(m.RedoDepth()));
  }
}

inline void CheckWord(const char* row) {
  const RowCase& c = RowFor(row);
  ms::Model m;
  std::string msg, up = c.token;
  for (char& ch : up) ch = static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch);
  Ck(m.Set(c.key, up, msg), row, c.token, "the row's word is accepted in capitals");
  Ck(m.Get(c.key) == c.token, row, c.token, "stored in lower case, got " + m.Get(c.key));
  Ck(Has(m.Save(), std::string(c.key) + "=" + c.token + "\n"), row, c.token, "written to the saved text");
  Ck(m.UndoDepth() == (std::string(c.token) == c.def ? 0u : 1u), row, c.token, "the undo list reflects whether the word differs from the default");
}

// ---- the quantity and percentage rows
inline void CheckQuantity(const char* row, bool area) {
  for (const QuantityCase& q : k_quantities) {
    if (q.area != area) continue;
    const std::string label = "text " + Short(q.text);
    double si = 777.0;
    std::string msg;
    const bool ok = area ? ms::ParseArea(q.text, si, msg) : ms::ParseLength(q.text, si, msg);
    Ck(ok == q.ok, row, label.c_str(), q.ok ? "the text is accepted: " + msg : "the text is refused");
    if (q.ok) {
      Ck(si == q.si, row, label.c_str(), "SI value " + std::to_string(q.si) + ", got " + std::to_string(si));
      Ck(std::signbit(si) == std::signbit(q.si), row, label.c_str(), "a zero result carries no minus sign (and a non-zero one keeps its sign)");
      Ck(std::fabs(si - q.si) <= 1e-9 * std::fabs(q.si), row, label.c_str(), "within a relative 1e-9 of the oracle value");
    } else {
      Ck(si == 777.0, row, label.c_str(), "the output is untouched by a refusal");
      Ck(Has(msg, area ? "area" : "length"), row, label.c_str(), "the message names the quantity, got '" + msg + "'");
      Ck(Has(msg, q.reason), row, label.c_str(), std::string("the message gives the reason ") + q.reason + ", got '" + msg + "'");
    }
  }
}

inline void CheckPercent(const char* row) {
  for (const PercentCase& c : k_percents) {
    const std::string label = "case " + std::to_string(&c - &k_percents[0]);
    std::vector<double> out{42.0};
    std::string msg;
    const bool ok = ms::PercentOfTotal(c.values, out, msg);
    Ck(ok == c.ok, row, label.c_str(), c.ok ? "the column is accepted: " + msg : "the column is refused");
    if (c.ok) {
      Ck(out.size() == c.percent.size(), row, label.c_str(), "one percentage per value");
      double sum = 0;
      for (size_t i = 0; i < out.size() && i < c.percent.size(); ++i) {
        Ck(out[i] == c.percent[i], row, label.c_str(), "percentage " + std::to_string(i) + " is " + std::to_string(c.percent[i]) + ", got " + std::to_string(out[i]));
        sum += out[i];
      }
      Ck(std::fabs(sum - 100.0) <= 1e-9, row, label.c_str(), "the percentages add up to one hundred");
    } else {
      Ck(out.size() == 1 && out[0] == 42.0, row, label.c_str(), "the output is untouched by a refusal");
      Ck(Has(msg, "percentage"), row, label.c_str(), "the message names the feature, got '" + msg + "'");
      Ck(Has(msg, c.reason), row, label.c_str(), std::string("the message gives the reason ") + c.reason + ", got '" + msg + "'");
    }
  }
}

}  // namespace fam_censusfiftyseven
