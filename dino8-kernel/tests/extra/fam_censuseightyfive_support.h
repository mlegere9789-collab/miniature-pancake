// Shared checks of the census85 family: one function per clause of one Register row. Expected values are in
// data/fam_censuseightyfive_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/vantage_option_settings.h"
#include "data/fam_censuseightyfive_data.h"
#include "fam_censuseightyfive_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censuseightyfive {

namespace ms = dino8::kernel::vantageoptionsettings;
namespace mt = dino8::kernel::modelsettings;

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

inline char KindLetter(mt::Kind k) {
  switch (k) {
    case mt::Kind::Switch: return 'b';
    case mt::Kind::Choice: return 'c';
    case mt::Kind::Whole: return 'i';
    case mt::Kind::Real: return 'r';
    case mt::Kind::Colour: return 'k';
    case mt::Kind::Text: return 't';
  }
  return '?';
}

inline void CheckDeclared(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  ms::Model m;
  Ck(ms::Registry().size() == all.size(), row, "count", "the registry holds exactly the declared settings, " + std::to_string(all.size()));
  const mt::Spec* sp = ms::FindSpec(c.key);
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
    const mt::Spec* other = ms::FindSpec(all[i].key);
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
  // a second setting, another row's key, is also moved off its default before every load, so that the reset of everything else is pinned
  size_t at = 0;
  for (size_t i = 0; i < k_rows.size(); ++i)
    if (std::string(k_rows[i].key) == c.key) at = i;
  const RowCase& other = k_rows[(at + 1) % k_rows.size()];
  const auto other_alt = Alt(other);
  for (const LoadCase& l : c.loads) {
    ms::Model m;
    std::string msg;
    Ck(m.Set(c.key, alt.first, msg), row, "prepare", "the alternative value is set before loading");
    Ck(m.Set(other.key, other_alt.first, msg), row, "prepare", "a second setting is moved off its default before loading");
    Ck(m.UndoDepth() == 2, row, "prepare", "both changes are in the undo list before loading");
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

namespace vo = dino8::kernel::vantageoptionsettings;

inline std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "n:%.17g", v);
  return b;
}

inline double ArgD(const FuncCase& f, size_t i) { return std::strtod(f.in[i], nullptr); }
inline bool ArgB(const FuncCase& f, size_t i) { return std::string(f.in[i]) == "1"; }

// the helper named by the case run on its arguments, as result tokens
inline std::vector<std::string> RunFunc(const FuncCase& f) {
  const std::string fn = f.fn;
  if (fn == "shutter") return {Num(vo::ShutterSeconds(ArgD(f, 0), ArgD(f, 1)))};
  if (fn == "focal") return {Num(vo::FocalMm(f.in[0]))};
  if (fn == "fov") return {Num(vo::FovDegrees(ArgD(f, 0), ArgD(f, 1)))};
  if (fn == "blur") return {vo::MotionBlurActive(ArgB(f, 0), ArgB(f, 1), ArgB(f, 2), ArgB(f, 3)) ? "1" : "0"};
  if (fn == "idcolour") {
    char b[16];
    std::snprintf(b, sizeof b, "%06X", static_cast<unsigned>(vo::IdColour(static_cast<uint32_t>(std::strtoull(f.in[0], nullptr, 10)))));
    return {b};
  }
  if (fn == "idunique") {
    const uint64_t first = std::strtoull(f.in[0], nullptr, 10), count = std::strtoull(f.in[1], nullptr, 10);
    std::set<uint32_t> seen;
    bool black = false;
    for (uint64_t i = 0; i < count; ++i) {
      const uint32_t c = vo::IdColour(static_cast<uint32_t>(first + i));
      seen.insert(c);
      if (c == 0) black = true;
    }
    return {(seen.size() == count && !black) ? "1" : "0"};
  }
  if (fn == "premul") return {Num(vo::Premultiply(ArgD(f, 0), ArgD(f, 1)))};
  if (fn == "unpremul") return {Num(vo::Unpremultiply(ArgD(f, 0), ArgD(f, 1)))};
  if (fn == "filter") {
    std::vector<vo::AssetEntry> lib;
    for (const LibraryItem& it : k_library) lib.push_back({it.name, it.category});
    std::string out;
    for (size_t i : vo::FilterAssets(lib, f.in[0], f.in[1])) out += (out.empty() ? "" : ",") + std::to_string(i);
    return {out};
  }
  if (fn == "frame") {
    std::array<double, 12> fr;
    fr.fill(-7.25);  // every entry must be written by the helper
    if (!vo::PlaceFrame(ArgD(f, 0), ArgD(f, 1), ArgD(f, 2), ArgD(f, 3), ArgD(f, 4), ArgD(f, 5), fr)) return {"fail"};
    std::vector<std::string> out;
    for (double v : fr) out.push_back(Num(v));
    return out;
  }
  if (fn == "detail") return {vo::DetailUsed(f.in[0], ArgB(f, 1))};
  if (fn == "snap") return {Num(vo::SnapOffset(ArgD(f, 0), ArgD(f, 1)))};
  if (fn == "loop") return {Num(vo::LoopPhase(ArgD(f, 0), ArgD(f, 1)))};
  if (fn == "lod") return {Num(vo::LodBlend(ArgD(f, 0), ArgD(f, 1), ArgD(f, 2)))};
  if (fn == "meshfmt") return {vo::MeshFormatOf(f.in[0])};
  if (fn == "lens") return {vo::LensEffectActive(f.in[0], f.in[1]) ? "1" : "0"};
  if (fn == "tri") {
    std::array<double, 3> w;
    w.fill(-7.25);
    if (!vo::TriplanarWeights(ArgD(f, 0), ArgD(f, 1), ArgD(f, 2), ArgD(f, 3), w)) return {"fail"};
    return {Num(w[0]), Num(w[1]), Num(w[2])};
  }
  if (fn == "reset") {
    std::string msg;
    vo::Model n;
    if (!vo::FindSpec(f.in[0])) return {n.ResetKey(f.in[0]) ? "wrongly accepted" : "unknown"};
    if (!n.Set(f.in[0], f.in[1], msg)) return {"refused"};
    std::vector<std::string> out;
    out.push_back(n.Get(f.in[0]));
    out.push_back(std::to_string(n.UndoDepth()));
    n.ResetKey(f.in[0]);
    out.push_back(n.Get(f.in[0]));
    out.push_back(std::to_string(n.UndoDepth()));
    n.Undo();
    out.push_back(n.Get(f.in[0]));
    n.Redo();
    out.push_back(n.Get(f.in[0]));
    return out;
  }
  return {"no such helper"};
}

inline bool TokenOk(const std::string& got, const std::string& want) {
  if (want.compare(0, 2, "n:") == 0) {
    if (got.compare(0, 2, "n:") != 0) return false;
    const double g = std::strtod(got.c_str() + 2, nullptr), w = std::strtod(want.c_str() + 2, nullptr);
    return std::fabs(g - w) <= 1e-12 + 1e-9 * std::fabs(w);
  }
  return got == want;
}

inline void CheckFuncs(const char* row) {
  int n = 0;
  for (const FuncCase& f : k_funcs) {
    if (std::string(f.row) != row) continue;
    ++n;
    std::string label = std::string(f.fn) + "(";
    for (const char* a : f.in) label += Short(a) + ",";
    label += ")";
    const std::vector<std::string> got = RunFunc(f);
    Ck(got.size() == f.out.size(), row, label.c_str(), "the helper returns " + std::to_string(f.out.size()) + " result tokens, got " + std::to_string(got.size()));
    for (size_t i = 0; i < got.size() && i < f.out.size(); ++i)
      Ck(TokenOk(got[i], f.out[i]), row, label.c_str(), "result " + std::to_string(i) + " wanted " + f.out[i] + ", got " + got[i]);
  }
  Ck(n >= 4, row, "cases", "the row has helper cases");
}

}  // namespace fam_censuseightyfive
