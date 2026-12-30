// Shared checks of the census35 family: one function per clause group of one Register row. Expected values are in
// data/fam_censusthirtyfive_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_census35_alias.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "fam_censusthirtyfive_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirtyfive {

namespace sq11 = dino8::kernel::cad2d::sq11;
namespace sv = dino8::kernel::cad2d::sv;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

// ------------------------------------------------------------------------------------------------------------------ aliases
inline const AliasCase& AliasFor(const std::vector<AliasCase>& all, const char* row) {
  for (const AliasCase& c : all)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has an alias case").c_str());
  return all.front();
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

inline std::string AliasOfLine(const std::string& line) { return line.substr(0, line.find(',')); }

inline void CheckAliasLookup(const char* row, const std::vector<AliasCase>& all) {
  const AliasCase& c = AliasFor(all, row);
  sq11::AliasTable t;
  const int bad = t.Load(dino8::kernel::cad2d::censusthirtyfivealias::EveryShippedPgpText());
  Ck(bad == 0, row, "load", "the whole shipped alias text reads without a malformed line");
  Ck(t.Has(c.alias), row, c.alias, "the alias is defined");
  Ck(t.Resolve(c.alias) == c.command, row, c.alias, "resolves to " + std::string(c.command) + ", got " + t.Resolve(c.alias));
  Ck(t.Has(c.mixed), row, c.mixed, "a differently cased spelling is defined too");
  Ck(t.Resolve(c.mixed) == c.command, row, c.mixed, "a differently cased spelling resolves to the same command, got " + t.Resolve(c.mixed));
  std::string lower = c.alias;
  for (char& ch : lower) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
  Ck(t.Resolve(lower) == c.command, row, lower.c_str(), "the lower-case spelling resolves to the same command");
}

inline void CheckAliasUnknown(const char* row, const std::vector<AliasCase>& all, const std::vector<SetCase>& sets) {
  const AliasCase& c = AliasFor(all, row);
  sq11::AliasTable t;
  t.Load(dino8::kernel::cad2d::censusthirtyfivealias::EveryShippedPgpText());
  const size_t n = t.Size();
  for (const char* w : {c.unknown_a, c.unknown_b}) {
    Ck(!t.Has(w), row, w, "a word that is not an alias is not an alias");
    std::string up = w;
    for (char& ch : up) ch = static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch);
    Ck(t.Resolve(w) == up, row, w, "a word that is not an alias stays itself, upper-cased");
    Ck(!t.Remove(w), row, w, "removing an alias that does not exist reports false");
  }
  Ck(t.Size() == n, row, c.alias, "unknown words changed nothing");
  Ck(t.Remove(c.alias), row, c.alias, "removing the alias reports true");
  Ck(!t.Has(c.alias) && t.Size() == n - 1, row, c.alias, "the removed alias is gone and the others stay");
  Ck(t.Resolve(c.alias) == c.alias && !t.Remove(c.alias), row, c.alias, "after removal it is an unknown word and cannot be removed again");
  for (const SetCase& s : sets) {
    sq11::AliasTable u;
    const bool ok = u.Set(s.alias, s.command);
    Ck(ok == s.ok, row, s.alias, std::string("definition '") + s.alias + "' -> '" + s.command + "' accepted: " + (ok ? "yes" : "no"));
    Ck(u.Size() == (s.ok ? 1u : 0u), row, s.alias, "a refused definition leaves the table unchanged");
  }
}

inline void CheckAliasRoundTrip(const char* row, const std::vector<AliasCase>& all, const std::vector<FileCase>& files) {
  const AliasCase& c = AliasFor(all, row);
  sq11::AliasTable t;
  t.Load(dino8::kernel::cad2d::censusthirtyfivealias::EveryShippedPgpText());
  const std::string saved = t.Save();
  sq11::AliasTable r;
  Ck(r.Load(saved) == 0, row, "saved", "the saved text reads back without a malformed line");
  Ck(r.Size() == t.Size(), row, "saved", "the same number of aliases after reload");
  Ck(r.Resolve(c.alias) == c.command, row, c.alias, "the alias survives the round trip");
  Ck(r.Save() == saved, row, "saved", "saving the reloaded table gives the same text");
  sq11::AliasTable n;
  Ck(n.Load(std::string(c.noisy_line) + "\n") == 0, row, "noisy", "a line with spaces, odd case and a comment reads cleanly");
  Ck(n.Size() == 1 && n.Resolve(c.alias) == c.command, row, "noisy", "the noisy line defines the alias");
  int fi = 0;
  for (const FileCase& f : files) {
    const std::string label = "file text " + std::to_string(++fi);
    sq11::AliasTable u;
    const int bad = u.Load(f.text);
    Ck(bad == f.bad, row, label.c_str(), "malformed lines reported: " + std::to_string(bad) + ", want " + std::to_string(f.bad));
    if (std::string(f.probe).size()) Ck(u.Resolve(f.probe) == f.resolves_to, row, label.c_str(), "the probe resolves to " + std::string(f.resolves_to));
  }
}

inline void CheckAliasNoShadow(const char* row, const std::vector<AliasCase>& all, int expected_count) {
  const AliasCase& c = AliasFor(all, row);
  sq11::AliasTable before;
  before.Load(dino8::kernel::cad2d::sq23::AllShippedPgpText());
  sq11::AliasTable after;
  after.Load(dino8::kernel::cad2d::censusthirtyfivealias::EveryShippedPgpText());
  Ck(!before.Has(c.alias), row, c.alias, "no earlier shipped alias has this name");
  Ck(after.Size() == before.Size() + static_cast<size_t>(expected_count), row, c.alias, "every new alias adds a new entry, none replaces an earlier one");
  sq11::AliasTable only;
  Ck(only.Load(dino8::kernel::cad2d::censusthirtyfivealias::ModifyAliasPgpText()) == 0, row, "new", "the new text reads cleanly");
  Ck(only.Size() == static_cast<size_t>(expected_count), row, "new", "no alias of the new text is defined twice");
}

inline void CheckAliasOrder(const char* row, const std::vector<AliasCase>& all) {
  const AliasCase& c = AliasFor(all, row);
  sq11::AliasTable t;
  t.Load(dino8::kernel::cad2d::censusthirtyfivealias::EveryShippedPgpText());
  const std::vector<std::string> lines = Lines(t.Save());
  bool ascending = true;
  int rank = 0, mine = -1;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (i > 0 && !(AliasOfLine(lines[i - 1]) < AliasOfLine(lines[i]))) ascending = false;
    for (const AliasCase& a : all)
      if (AliasOfLine(lines[i]) == a.alias) {
        if (std::string(a.alias) == c.alias) mine = rank;
        ++rank;
      }
  }
  Ck(ascending, row, "order", "the saved list is in strictly ascending alphabetical order");
  Ck(rank == static_cast<int>(all.size()), row, "order", "all new aliases are listed");
  Ck(mine == c.rank, row, c.alias, "its place among the new aliases is " + std::to_string(c.rank) + ", got " + std::to_string(mine));
}

// ------------------------------------------------------------------------------------------------------------------ variables
inline sv::Res ResOf(const std::string& n) {
  if (n == "Ok") return sv::Res::Ok;
  if (n == "ReadOnly") return sv::Res::ReadOnly;
  if (n == "BadType") return sv::Res::BadType;
  if (n == "OutOfRange") return sv::Res::OutOfRange;
  return sv::Res::Unknown;
}

inline const VarCase& VarFor(const std::vector<VarCase>& all, const char* row) {
  for (const VarCase& c : all)
    if (std::string(c.row) == row) return c;
  d8test::Check(false, (std::string(row) + " has a variable case").c_str());
  return all.front();
}

inline std::string Lower(std::string s) {
  for (char& ch : s) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
  return s;
}

inline bool Reads(const sv::Store& s, const VarCase& c, double num, const std::string& text) {
  if (c.type == 't') {
    std::string v;
    return s.GetText(c.name, v) && v == text;
  }
  double v = 0;
  return s.GetNumber(c.name, v) && v == num;
}

inline std::string ReadText(const sv::Store& s, const VarCase& c) {
  if (c.type == 't') return s.Str(c.name);
  return Num(s.Num(c.name));
}

inline void CheckVarDefault(const char* row, const std::vector<VarCase>& all) {
  const VarCase& c = VarFor(all, row);
  for (bool metric : {false, true}) {
    sv::Store s(metric);
    Ck(Reads(s, c, c.def_number, c.def_text), row, c.name, std::string("the default is ") + (c.type == 't' ? c.def_text : Num(c.def_number).c_str()) + (metric ? " (metric drawing)" : " (imperial drawing)"));
    if (c.type == 't') {
      double v = 0;
      Ck(!s.GetNumber(c.name, v), row, c.name, "a text variable is not read as a number");
    } else {
      std::string v;
      Ck(!s.GetText(c.name, v), row, c.name, "a numeric variable is not read as text");
    }
  }
  sv::Store s(false);
  const std::string low = Lower(c.name);
  Ck(sv::Find(low) != nullptr && sv::Find(c.name) != nullptr, row, c.name, "the name is found in any letter case");
  Ck(sv::Find(std::string(c.name) + "X") == nullptr, row, c.name, "a longer name is not this variable");
  Ck(sv::Find(std::string(c.name).substr(1)) == nullptr, row, c.name, "a shorter name is not this variable");
  Ck(s.SetText(std::string(c.name) + "X", "1") == sv::Res::Unknown, row, c.name, "an unknown name is refused as Unknown");
  Ck(s.SetNumber(std::string(c.name) + "X", 1) == sv::Res::Unknown, row, c.name, "an unknown name is refused as Unknown when set as a number");
  double none = 0;
  std::string none_text;
  Ck(!s.GetNumber("NOSUCHVARIABLE", none) && !s.GetText("NOSUCHVARIABLE", none_text), row, c.name, "an unknown name cannot be read");
  Ck(s.Num("NOSUCHVARIABLE") == 0 && s.Str("NOSUCHVARIABLE").empty(), row, c.name, "the convenience readers give 0 and the empty text for an unknown name");
  if (c.type == 't') Ck(s.Num(c.name) == 0, row, c.name, "the number reader gives 0 for a text variable");
}

inline void CheckVarAccept(const char* row, const std::vector<VarCase>& all) {
  const VarCase& c = VarFor(all, row);
  Ck(!c.accept.empty(), row, c.name, "the accepted list has cases");
  for (const Offer& o : c.accept) {
    for (const std::string& nm : {std::string(c.name), Lower(c.name)}) {
      sv::Store s(false);
      const sv::Res r = s.SetText(nm, o.text);
      Ck(r == sv::Res::Ok, row, o.text, "offered as '" + std::string(o.text) + "' to " + nm + " is accepted");
      Ck(Reads(s, c, o.number, o.stext), row, o.text, "the stored value is " + (c.type == 't' ? std::string(o.stext) : Num(o.number)) + ", got " + ReadText(s, c));
    }
  }
}

inline void CheckVarReject(const char* row, const std::vector<VarCase>& all) {
  const VarCase& c = VarFor(all, row);
  Ck(!c.reject.empty(), row, c.name, "the refused list has cases");
  for (const Offer& o : c.reject) {
    sv::Store s(false);
    if (c.alt >= 0) {
      const Offer& a = c.accept[static_cast<size_t>(c.alt)];
      Ck(s.SetText(c.name, a.text) == sv::Res::Ok, row, o.text, "a first value is stored");
    }
    const sv::Res r = s.SetText(c.name, o.text);
    Ck(r == ResOf(o.res), row, o.text, "offered '" + std::string(o.text) + "' gives " + o.res);
    if (c.alt >= 0) {
      const Offer& a = c.accept[static_cast<size_t>(c.alt)];
      Ck(Reads(s, c, a.number, a.stext), row, o.text, "a refused value leaves the earlier value");
    } else {
      Ck(Reads(s, c, c.def_number, c.def_text), row, o.text, "a refused value leaves the default");
    }
  }
}

inline void CheckVarNumbers(const char* row, const std::vector<VarCase>& all) {
  const VarCase& c = VarFor(all, row);
  Ck(!c.numbers.empty(), row, c.name, "the numeric setter list has cases");
  for (const NumberOffer& n : c.numbers) {
    sv::Store s(false);
    const sv::Res r = s.SetNumber(c.name, n.value);
    Ck(r == ResOf(n.res), row, Num(n.value).c_str(), "set as the number " + Num(n.value) + " gives " + n.res);
    if (r == sv::Res::Ok && c.type != 't') Ck(s.Num(c.name) == n.value, row, Num(n.value).c_str(), "the number is stored as given");
    if (r != sv::Res::Ok) Ck(Reads(s, c, c.def_number, c.def_text), row, Num(n.value).c_str(), "a refused number leaves the default");
  }
}

inline void CheckVarDrawingText(const char* row, const std::vector<VarCase>& all) {
  const VarCase& c = VarFor(all, row);
  const std::string prefix = std::string(c.name) + "=";
  sv::Store fresh(false);
  const std::string base = fresh.SaveDrawing();
  Ck((base.find("\n" + prefix) != std::string::npos || base.compare(0, prefix.size(), prefix) == 0) == c.saved, row, c.name,
     std::string("the variable is ") + (c.saved ? "" : "not ") + "written into the drawing text");
  const std::string probe = c.alt >= 0 ? std::string(c.accept[static_cast<size_t>(c.alt)].line) : prefix + "Other";
  const int want_applied = c.saved && c.alt >= 0 ? 1 : 0;
  {
    sv::Store s(false);
    Ck(s.LoadDrawing(probe + "\n") == want_applied, row, c.name, "reading its own line applies " + std::to_string(want_applied) + " line");
    Ck(s.LoadDrawing("") == 0, row, c.name, "an empty drawing text applies no line");
  }
  {
    sv::Store s(false);
    Ck(s.LoadDrawing("a line without an equals sign\nNOSUCHVARIABLE=1\nGRIPSIZE=3\n" + probe + "\n") == want_applied, row, c.name,
       "lines that are malformed, unknown or for a session variable are skipped and the reading goes on to its own line");
  }
  if (c.alt >= 0) {
    sv::Store s(false);
    const std::string value = probe.substr(prefix.size());
    const std::string bare = prefix.substr(0, prefix.size() - 1);
    Ck(s.LoadDrawing(bare + "@2=" + value + "\n" + bare + "#1=" + value + "\n") == 0, row, c.name, "a viewport or space key is not applied to a plain variable");
    Ck(Reads(s, c, c.def_number, c.def_text), row, c.name, "such keys leave the plain value at its default");
    Ck(s.LoadDrawing(bare + "@2=" + value + "\n" + bare + "#1=" + value + "\n" + probe + "\n") == want_applied, row, c.name, "such keys do not stop the reading of the lines after them");
    Ck(s.LoadDrawing(bare + "@x=" + value + "\n" + bare + "#=" + value + "\n" + bare + "@2x=" + value + "\n" + probe + "\n") == want_applied, row, c.name,
       "a key whose viewport or space part is not a number is not applied and does not stop the reading of the lines after it");
  }
  {
    // keyed lines belong to the viewport or space variable they name; they restore that key only and leave the current viewport and space alone
    sv::Store s(false);
    Ck(s.SaveDrawing().find("GRIDMODE=") == std::string::npos && s.SaveDrawing().find("LIMMIN=") == std::string::npos, row, c.name,
       "a viewport or space variable is never written as a plain NAME=value line");
    s.SetCurrentViewport(5);
    s.SetCurrentSpace(3);
    Ck(s.LoadDrawing("GRIDMODE@2=0\nLIMMIN#1=2,3\nGRIDMODE@x=0\nLIMMIN#=1,1\n") == 2, row, c.name, "keyed lines are applied to the variable they name and counted");
    Ck(s.CurrentViewport() == 5 && s.CurrentSpace() == 3, row, c.name, "reading keyed lines leaves the current viewport and space as they were");
    const std::string saved = s.SaveDrawing();
    Ck(saved.find("GRIDMODE@2=0\n") != std::string::npos && saved.find("LIMMIN#1=") != std::string::npos, row, c.name, "a keyed line restores the key it names");
    Ck(saved.find("GRIDMODE@5") == std::string::npos && saved.find("LIMMIN#3") == std::string::npos && saved.find("GRIDMODE@0") == std::string::npos, row, c.name,
       "a keyed line does not touch the current viewport or space key");
    s.LoadDrawing("");
    Ck(s.SaveDrawing().find("GRIDMODE@") == std::string::npos && s.SaveDrawing().find("LIMMIN#") == std::string::npos, row, c.name, "a drawing text without them resets keyed variables");
  }
  if (c.saved && c.alt >= 0 && !c.reject.empty()) {
    sv::Store s(false);
    Ck(s.LoadDrawing(prefix + c.reject[0].text + "\n") == 0, row, c.name, "a refused value in the drawing text is not applied");
    Ck(Reads(s, c, c.def_number, c.def_text), row, c.name, "a refused value in the drawing text leaves the default");
  }
  if (c.alt < 0) return;
  const Offer& a = c.accept[static_cast<size_t>(c.alt)];
  sv::Store s(false);
  Ck(s.SetText(c.name, a.text) == sv::Res::Ok, row, a.text, "a value is stored");
  const std::string text = s.SaveDrawing();
  Ck((text.find(a.line) != std::string::npos) == c.saved, row, a.line, std::string("the drawing text ") + (c.saved ? "holds the line " : "does not hold the line ") + a.line);
  sv::Store loaded(false);
  loaded.LoadDrawing(text);
  if (c.saved) {
    Ck(Reads(loaded, c, a.number, a.stext), row, a.text, "the value comes back after reload");
    Ck(loaded.SaveDrawing() == text, row, a.text, "saving the reloaded store gives the same text");
    sv::Store reset(false);
    reset.SetText(c.name, a.text);
    reset.LoadDrawing("");
    Ck(Reads(reset, c, c.def_number, c.def_text), row, a.text, "loading a drawing without the variable resets it to its default");
  } else {
    Ck(Reads(loaded, c, c.def_number, c.def_text), row, a.text, "a session variable is not restored from the drawing text");
    sv::Store keep(false);
    keep.SetText(c.name, a.text);
    keep.LoadDrawing(text);
    Ck(Reads(keep, c, a.number, a.stext), row, a.text, "loading a drawing leaves a session variable as it was");
  }
}

inline void CheckVarReadOnly(const char* row, const std::vector<VarCase>& all) {
  const VarCase& c = VarFor(all, row);
  Ck(c.readonly, row, c.name, "the variable is read-only");
  sv::Store s(false);
  for (const Offer& o : c.reject) {
    Ck(s.SetText(c.name, o.text) == ResOf(o.res), row, o.text, "offered '" + std::string(o.text) + "' gives " + o.res);
    Ck(Reads(s, c, c.def_number, c.def_text), row, o.text, "the value stays the default");
  }
  for (const NumberOffer& n : c.numbers) Ck(s.SetNumber(c.name, n.value) == ResOf(n.res), row, Num(n.value).c_str(), std::string("the number gives ") + n.res);
}

}  // namespace fam_censusthirtyfive
