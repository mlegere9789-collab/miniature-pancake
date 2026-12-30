// Shared checks of the census27 family: one function per data kind, each looping over the cases of one clause group of one Register row.
// Expected values are in data/fam_censustwentyseven_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/census27_sq31.h"
#include "fam_censustwentyseven_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censustwentyseven {

namespace cn = dino8::kernel::census27;
namespace ao = dino8::kernel::animops29;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline std::vector<ao::Curve> MakeCurves(const std::vector<std::vector<KeyRec>>& in) {
  std::vector<ao::Curve> out;
  for (std::size_t c = 0; c < in.size(); ++c) {
    ao::Curve curve;
    curve.extrapolation = static_cast<int>(c % 2);
    curve.selected = c % 2 == 0;
    for (std::size_t i = 0; i < in[c].size(); ++i) {
      ao::Key k;
      k.x = in[c][i].x;
      k.y = in[c][i].y;
      k.lx = k.x - 0.25;
      k.ly = k.y + 1.5;
      k.rx = k.x + 0.25;
      k.ry = k.y - 1.5;
      k.interp = 1 + static_cast<int>(i % 3);
      k.easing = static_cast<int>(i % 3);
      k.left_type = static_cast<int>(i % 5);
      k.right_type = static_cast<int>((i + 2) % 5);
      k.selected = in[c][i].sel != 0;
      curve.keys.push_back(k);
    }
    out.push_back(curve);
  }
  return out;
}

inline std::vector<ao::Curve> RunKeys(int op, const std::vector<ao::Curve>& cv, const std::vector<double>& p) {
  switch (op) {
    case 0: return cn::BoxSelectKeys(cv, static_cast<int>(p.at(0)), p.at(1), p.at(2), p.at(3), p.at(4), static_cast<int>(p.at(5)));
    case 1: return cn::CircleSelectKeys(cv, static_cast<int>(p.at(0)), p.at(1), p.at(2), p.at(3), static_cast<int>(p.at(4)));
    case 2: return cn::LassoSelectKeys(cv, static_cast<int>(p.at(0)), std::vector<double>(p.begin() + 2, p.end()), static_cast<int>(p.at(1)));
    case 3: return cn::SelectLeftRight(cv, p.at(0), static_cast<int>(p.at(1)), static_cast<int>(p.at(2)));
    case 4: return cn::SelectColumn(cv, static_cast<int>(p.at(0)), p.at(1));
    case 5: return cn::SelectMoreKeys(cv);
    case 6: return cn::SelectLessKeys(cv);
    case 7: return cn::SelectLinkedKeys(cv);
    default: return cn::SelectAllKeys(cv, static_cast<int>(p.at(0)));
  }
}

inline std::vector<cn::Chan> MakeChans(const std::vector<ChanRec>& in) {
  std::vector<cn::Chan> out;
  for (const ChanRec& r : in) {
    cn::Chan c;
    c.id = r.id;
    c.kind = r.kind;
    c.group = r.group;
    c.name = r.name;
    c.selected = r.sel != 0;
    c.expanded = r.exp != 0;
    c.visible = r.vis != 0;
    c.locked = r.lock != 0;
    c.muted = r.mute != 0;
    out.push_back(c);
  }
  return out;
}

inline std::vector<cn::Chan> RunChans(int op, const std::vector<cn::Chan>& ch, const std::vector<double>& p, const std::string& s) {
  switch (op) {
    case 0: return cn::SelectAllChans(ch, static_cast<int>(p.at(0)));
    case 1: return cn::BoxSelectChans(ch, static_cast<int>(p.at(0)), static_cast<int>(p.at(1)), static_cast<int>(p.at(2)));
    case 2: return cn::ExpandChans(ch, p.at(0) != 0.0, static_cast<int>(p.at(1)));
    case 3: return cn::SetChanSetting(ch, static_cast<int>(p.at(0)), static_cast<int>(p.at(1)));
    case 4: return cn::HideChans(ch, p.at(0) != 0.0);
    case 5: return cn::RevealChans(ch, p.at(0) != 0.0);
    case 6: return cn::RenameChan(ch, static_cast<int>(p.at(0)), s);
    case 7: return cn::GroupChans(ch, static_cast<int>(p.at(0)), s);
    default: return cn::UngroupChans(ch);
  }
}

inline void CheckKeys(const char* row, const std::vector<KCase>& cases, int op, const char* group) {
  int n = 0;
  for (const KCase& c : cases) {
    if (std::string(c.group) != group) continue;
    ++n;
    const std::vector<ao::Curve> in = MakeCurves(c.curves);
    bool threw = false, other = false;
    std::vector<ao::Curve> got;
    try {
      got = RunKeys(op, in, c.p);
    } catch (const std::invalid_argument&) {
      threw = true;
    } catch (...) {
      other = true;
    }
    Ck(!other, row, c.label, "no exception of another type");
    if (c.refused) {
      Ck(threw, row, c.label, "refused with an invalid-argument error");
      continue;
    }
    Ck(!threw, row, c.label, "accepted");
    if (threw) continue;
    Ck(got.size() == in.size(), row, c.label, "curve count kept");
    if (got.size() != in.size()) continue;
    for (std::size_t ci = 0; ci < in.size(); ++ci) {
      Ck(got[ci].keys.size() == in[ci].keys.size() && got[ci].extrapolation == in[ci].extrapolation && got[ci].selected == in[ci].selected, row, c.label, "curve shape and flags kept");
      if (got[ci].keys.size() != in[ci].keys.size()) continue;
      for (std::size_t ki = 0; ki < in[ci].keys.size(); ++ki) {
        const ao::Key& a = got[ci].keys[ki];
        const ao::Key& b = in[ci].keys[ki];
        const std::string at = " curve " + std::to_string(ci) + " key " + std::to_string(ki);
        Ck(a.selected == (c.expect.at(ci).at(ki) != 0), row, c.label, "selected flag" + at);
        Ck(a.x == b.x && a.y == b.y && a.lx == b.lx && a.ly == b.ly && a.rx == b.rx && a.ry == b.ry && a.interp == b.interp && a.easing == b.easing &&
               a.left_type == b.left_type && a.right_type == b.right_type,
           row, c.label, "key data unchanged" + at);
      }
    }
  }
  Ck(n > 0, row, group, "the clause group has cases");
}

inline bool SameChan(const cn::Chan& a, const ChanRec& r) {
  return a.id == r.id && a.kind == r.kind && a.group == r.group && a.name == r.name && a.selected == (r.sel != 0) && a.expanded == (r.exp != 0) &&
         a.visible == (r.vis != 0) && a.locked == (r.lock != 0) && a.muted == (r.mute != 0);
}

inline void CheckChans(const char* row, const std::vector<CCase>& cases, int op, const char* group) {
  int n = 0;
  for (const CCase& c : cases) {
    if (std::string(c.group) != group) continue;
    ++n;
    const std::vector<cn::Chan> in = MakeChans(c.chans);
    bool threw = false, other = false;
    std::vector<cn::Chan> got;
    try {
      got = RunChans(op, in, c.p, c.s);
    } catch (const std::invalid_argument&) {
      threw = true;
    } catch (...) {
      other = true;
    }
    Ck(!other, row, c.label, "no exception of another type");
    if (c.refused) {
      Ck(threw, row, c.label, "refused with an invalid-argument error");
      continue;
    }
    Ck(!threw, row, c.label, "accepted");
    if (threw) continue;
    Ck(got.size() == c.expect.size(), row, c.label, "channel count");
    if (got.size() != c.expect.size()) continue;
    for (std::size_t i = 0; i < got.size(); ++i) Ck(SameChan(got[i], c.expect[i]), row, c.label, "channel " + std::to_string(i) + " (every field)");
  }
  Ck(n > 0, row, group, "the clause group has cases");
}

}  // namespace fam_censustwentyseven
