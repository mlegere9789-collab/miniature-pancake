// Shared checks of the census68 family: one function per clause of one Register row. Expected values are in
// data/fam_censussixtyeight_data.h (written by the Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/blender_options_ext_table.h"
#include "data/fam_censussixtyeight_data.h"
#include "fam_censussixtyeight_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censussixtyeight {

namespace ms = dino8::kernel::modelsettings;
namespace ss = dino8::kernel::blenderoptionsext;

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

inline char KindLetter(ms::Kind k) {
  switch (k) {
    case ms::Kind::Switch: return 'b';
    case ms::Kind::Choice: return 'c';
    case ms::Kind::Whole: return 'i';
    case ms::Kind::Real: return 'r';
    case ms::Kind::Colour: return 'k';
    case ms::Kind::Text: return 't';
  }
  return '?';
}

inline void CheckDeclared(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  ss::SceneModel m;
  Ck(ss::SceneRegistry().size() == all.size(), row, "count", "the registry holds exactly the declared settings, " + std::to_string(all.size()));
  const ms::Spec* sp = ss::FindSceneSpec(c.key);
  Ck(sp != nullptr, row, c.key, "the setting is declared");
  if (sp) {
    Ck(KindLetter(sp->kind) == c.kind, row, c.key, std::string("kind letter ") + c.kind);
    Ck(sp->def == c.def, row, c.key, "default " + std::string(c.def) + ", got " + sp->def);
  }
  Ck(ss::FindSceneSpec(std::string(c.key) + "x") == nullptr, row, c.key, "a longer key is not declared");
  Ck(ss::FindSceneSpec(std::string(c.key).substr(1)) == nullptr, row, c.key, "a shorter key is not declared");
  Ck(m.Has(c.key) && !m.Has("nosuch.key"), row, c.key, "a new model has the setting and no unknown one");
  Ck(m.Get(c.key) == c.def, row, c.key, "a new model holds the default " + std::string(c.def) + ", got " + m.Get(c.key));
  Ck(m.UndoDepth() == 0 && m.RedoDepth() == 0, row, c.key, "a new model has empty lists");
  const std::vector<std::string> lines = Lines(m.Save());
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    Ck(lines[i] == std::string(all[i].key) + "=" + all[i].def, row, all[i].key, "saved line " + std::to_string(i) + " is key=default in key order, got " + lines[i]);
    const ms::Spec* other = ss::FindSceneSpec(all[i].key);
    Ck(other && KindLetter(other->kind) == all[i].kind && other->def == all[i].def, row, all[i].key, "kind and default of every declared setting");
  }
}

inline void CheckAccepts(const char* row) {
  const RowCase& c = RowFor(row);
  for (const auto& a : c.accept) {
    ss::SceneModel m;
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
      ss::SceneModel m;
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
  ss::SceneModel m;
  std::string msg;
  Ck(!m.Set("nosuch.key", "1", msg) && Has(msg, "nosuch.key"), row, "unknown", "a key that is not declared is refused with a message naming it");
  Ck(!m.Set(std::string(c.key) + "x", "1", msg), row, "longer", "a longer key is refused");
}

inline void CheckSaveReload(const char* row) {
  const RowCase& c = RowFor(row);
  const std::vector<Declared>& all = k_declared;
  const auto alt = Alt(c);
  ss::SceneModel m;
  std::string msg;
  Ck(m.Set(c.key, alt.first, msg), row, "alt", "the alternative value is accepted");
  const std::string text = m.Save();
  const std::vector<std::string> lines = Lines(text);
  Ck(lines.size() == all.size(), row, "lines", "one saved line per declared setting");
  for (size_t i = 0; i < lines.size() && i < all.size(); ++i) {
    const std::string want = std::string(all[i].key) + "=" + (std::string(all[i].key) == c.key ? alt.second : std::string(all[i].def));
    Ck(lines[i] == want, row, all[i].key, "saved line " + want + ", got " + lines[i]);
  }
  ss::SceneModel back;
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
    ss::SceneModel m;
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
  ss::SceneModel m;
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
  ss::SceneModel m;
  std::string msg, up = c.token;
  for (char& ch : up) ch = static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch);
  Ck(m.Set(c.key, up, msg), row, c.token, "the row's word is accepted in capitals");
  Ck(m.Get(c.key) == c.token, row, c.token, "stored in lower case, got " + m.Get(c.key));
  Ck(Has(m.Save(), std::string(c.key) + "=" + c.token + "\n"), row, c.token, "written to the saved text");
  Ck(m.UndoDepth() == (std::string(c.token) == c.def ? 0u : 1u), row, c.token, "the undo list reflects whether the word differs from the default");
}

inline bool Near(double got, double want) {
  const double scale = want < 0 ? -want : want;
  const double tol = 1e-12 * (scale > 1.0 ? scale : 1.0);
  return got >= want - tol && got <= want + tol;
}

inline void CheckFieldOfView(const char* row) {
  const RowCase& c = RowFor(row);
  for (const FovCase& f : k_fov) {
    const std::string label = std::string(f.sensor_text) + "/" + f.focal_text;
    const double got = ss::FieldOfViewDegrees(f.sensor, f.focal);
    Ck(Near(got, f.degrees), row, label.c_str(), "field of view " + std::to_string(f.degrees) + ", got " + std::to_string(got));
    if (f.degrees == 0.0) { Ck(got == 0.0, row, label.c_str(), "no angle for a width or focal length that is not positive"); continue; }
    ss::SceneModel m;
    std::string msg;
    Ck(m.Set("camera.sensor_width", f.sensor_text, msg) && m.Set(c.key, f.focal_text, msg), row, label.c_str(), "the sensor width and focal length are accepted: " + msg);
    const double held = m.CameraFieldOfView();
    Ck(Near(held, f.degrees), row, label.c_str(), "the held settings give " + std::to_string(f.degrees) + ", got " + std::to_string(held));
    // an error of one part in a thousand in the angle is not within the comparison
    Ck(!Near(held * 1.001, f.degrees) && !Near(held * 0.999, f.degrees), row, label.c_str(), "the comparison tells a 0.1 percent error apart");
  }
  ss::SceneModel fresh;
  for (const FovCase& f : k_fov)
    if (f.sensor == 36.0 && f.focal == 50.0) Ck(Near(fresh.CameraFieldOfView(), f.degrees), row, "default", "a new model holds the sensor width 36 and focal length 50 and gives their angle");
  std::string msg;
  Ck(!fresh.Set("camera.sensor_width", "0", msg) && Has(msg, "camera.sensor_width"), row, "sensor", "a sensor width of zero is refused with a message naming it");
}

}  // namespace fam_censussixtyeight
