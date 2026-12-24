// Shared checks of the census7 family: one function per clause group, each looping over the cases of one Register row.
// Expected values are in data/fam_censusseven_data.h (Python oracle); nothing here computes an expectation from the code under test.
#pragma once

#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "dino8/kernel/bim4_calc.h"
#include "dino8/kernel/bim8_dimtext.h"
#include "dino8/kernel/cad2d_sq14_plot.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/outscape_camera_model.h"
#include "dino8/kernel/sq28_bim_modify.h"
#include "data/fam_censusseven_data.h"
#include "fam_censusseven_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusseven {

namespace gk = dino8::kernel;
namespace b8 = dino8::kernel::bim8;
namespace bm = dino8::kernel::bim_modify2d;

inline void Ck(bool ok, const char* row, const char* label, const std::string& what) { d8test::Check(ok, famh::Where(row, label, what.c_str()).c_str()); }

inline gk::Point3d P3(const V3& v) { return gk::Point3d(v.x, v.y, v.z); }
inline gk::Vector3d D3(const V3& v) { return gk::Vector3d(v.x, v.y, v.z); }

inline void CheckPoint(const char* row, const char* label, const char* what, const gk::Point3d& got, const V3& want, double tol) {
  famh::CheckNumber(row, label, std::string(what) + " x", got.x, want.x, tol);
  famh::CheckNumber(row, label, std::string(what) + " y", got.y, want.y, tol);
  famh::CheckNumber(row, label, std::string(what) + " z", got.z, want.z, tol);
}

inline int Count(const char* row, const char* group, int n) {
  Ck(n > 0, row, group, "the clause group has cases");
  return n;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// line options
// ---------------------------------------------------------------------------------------------------------------------------------
inline void CheckAngleLineGroup(const char* row, const std::vector<AngleLineCase>& cases, const char* group) {
  int n = 0;
  for (const AngleLineCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    if (c.refuse) {
      bool threw = false;
      try {
        gk::LineFromAngle(P3(c.start), D3(c.reference), c.angle, c.length, D3(c.normal));
      } catch (const std::exception&) {
        threw = true;
      }
      Ck(threw, row, c.label, "the request is refused with an exception");
      continue;
    }
    const ON_Line l = c.default_normal ? gk::LineFromAngle(P3(c.start), D3(c.reference), c.angle, c.length) : gk::LineFromAngle(P3(c.start), D3(c.reference), c.angle, c.length, D3(c.normal));
    CheckPoint(row, c.label, "start", l.from, c.start, 0.0);
    CheckPoint(row, c.label, "end", l.to, c.end, c.tol);
  }
  Count(row, group, n);
}

inline void CheckVerticalLineGroup(const char* row, const std::vector<VerticalLineCase>& cases, const char* group) {
  int n = 0;
  for (const VerticalLineCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    if (c.refuse) {
      bool threw = false;
      try {
        gk::LineVertical(P3(c.start), c.length, D3(c.up));
      } catch (const std::exception&) {
        threw = true;
      }
      Ck(threw, row, c.label, "the request is refused with an exception");
      continue;
    }
    const ON_Line l = c.default_up ? gk::LineVertical(P3(c.start), c.length) : gk::LineVertical(P3(c.start), c.length, D3(c.up));
    CheckPoint(row, c.label, "start", l.from, c.start, 0.0);
    CheckPoint(row, c.label, "end", l.to, c.end, c.tol);
  }
  Count(row, group, n);
}

inline void CheckMidpointLineGroup(const char* row, const std::vector<MidpointLineCase>& cases, const char* group) {
  int n = 0;
  for (const MidpointLineCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const ON_Line l = gk::LineFromMidpoint(P3(c.mid), P3(c.end));
    CheckPoint(row, c.label, "first end", l.from, c.from, c.tol);
    CheckPoint(row, c.label, "last end", l.to, c.end, 0.0);
  }
  Count(row, group, n);
}


// ---------------------------------------------------------------------------------------------------------------------------------
// dimension text (decimal units)
// ---------------------------------------------------------------------------------------------------------------------------------
inline b8::DimTextStyle StyleOf(const DimStyleFields& f) {
  b8::DimTextStyle s;
  s.dimlunit = 2;
  s.dimdec = f.dimdec;
  s.dimrnd = f.dimrnd;
  s.dimlfac = f.dimlfac;
  s.dimzin = f.dimzin;
  s.prefix = f.prefix;
  s.suffix = f.suffix;
  s.dimalt = f.dimalt;
  s.dimaltu = 2;
  s.dimaltd = f.dimaltd;
  s.dimaltf = f.dimaltf;
  s.dimaltrnd = f.dimaltrnd;
  s.dimaltz = f.dimaltz;
  s.altprefix = f.altprefix;
  s.altsuffix = f.altsuffix;
  s.alt_below = f.alt_below;
  return s;
}

inline void CheckDimTextGroup(const char* row, const std::vector<DimTextCase>& cases, const char* group) {
  int n = 0;
  for (const DimTextCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const b8::DimTextStyle s = StyleOf(c.style);
    Ck(b8::StyleValid(s), row, c.label, "the style of the case is valid");
    const std::string primary = b8::LinearText(s, c.measured);
    const std::string alternate = b8::AlternateText(s, c.measured);
    const std::string full = b8::DimensionText(s, c.measured);
    Ck(primary == c.primary, row, c.label, "primary text is '" + primary + "', expected '" + c.primary + "'");
    Ck(alternate == c.alternate, row, c.label, "alternate text is '" + alternate + "', expected '" + c.alternate + "'");
    Ck(full == c.full, row, c.label, "whole text is '" + full + "', expected '" + c.full + "'");
  }
  Count(row, group, n);
}

inline bool SameStyle(const b8::DimTextStyle& a, const b8::DimTextStyle& b) {
  return a.dimlunit == b.dimlunit && a.dimdec == b.dimdec && a.dimrnd == b.dimrnd && a.dimlfac == b.dimlfac && a.dimzin == b.dimzin && a.dimfrac == b.dimfrac && a.prefix == b.prefix &&
         a.suffix == b.suffix && a.dimaunit == b.dimaunit && a.dimadec == b.dimadec && a.dimalt == b.dimalt && a.dimaltu == b.dimaltu && a.dimaltd == b.dimaltd && a.dimaltf == b.dimaltf &&
         a.dimaltrnd == b.dimaltrnd && a.dimaltz == b.dimaltz && a.altprefix == b.altprefix && a.altsuffix == b.altsuffix && a.alt_below == b.alt_below;
}

inline void CheckDimValidGroup(const char* row, const std::vector<DimValidCase>& cases, const char* group) {
  int n = 0;
  for (const DimValidCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    // The harness base style: two decimals, no rounding, factor 1 for the text of 12.3456, and values that the text of a decimal length does not use (so the expected text is the same) in the
    // other fields, so that a copy of a refused field into the target, or a reset of the target, shows.
    b8::DimTextStyle target;
    target.dimfrac = 1;
    target.dimaunit = 1;
    target.dimadec = 3;
    target.dimalt = true;
    target.dimaltd = 3;
    target.dimaltf = 2.0;
    target.dimaltrnd = 0.25;
    target.dimaltz = 4;
    target.altprefix = "a";
    target.altsuffix = "b";
    target.alt_below = true;
    const b8::DimTextStyle before = target;
    b8::DimTextStyle proposed = target;
    const std::string f = c.field;
    if (f == "dimlfac") proposed.dimlfac = c.value;
    else if (f == "dimdec") proposed.dimdec = static_cast<int>(c.value);
    else if (f == "dimrnd") proposed.dimrnd = c.value;
    else if (f == "dimzin") proposed.dimzin = static_cast<int>(c.value);
    else if (f == "dimlunit") proposed.dimlunit = static_cast<int>(c.value);
    else if (f == "dimfrac") proposed.dimfrac = static_cast<int>(c.value);
    else if (f == "dimaunit") proposed.dimaunit = static_cast<int>(c.value);
    else if (f == "dimadec") proposed.dimadec = static_cast<int>(c.value);
    else if (f == "dimaltu") proposed.dimaltu = static_cast<int>(c.value);
    else if (f == "dimaltd") proposed.dimaltd = static_cast<int>(c.value);
    else if (f == "dimaltf") proposed.dimaltf = c.value;
    else if (f == "dimaltrnd") proposed.dimaltrnd = c.value;
    else if (f == "dimaltz") proposed.dimaltz = static_cast<int>(c.value);
    else Ck(false, row, c.label, "unknown field name in the table: " + f);
    const bool taken = b8::SetDimStyle(target, proposed);
    Ck(taken == c.valid, row, c.label, std::string("the proposed style is ") + (c.valid ? "taken" : "refused"));
    if (c.valid) Ck(SameStyle(target, proposed), row, c.label, "a taken style is the proposed style in every field");
    else Ck(SameStyle(target, before), row, c.label, "a refused style leaves every field of the previous style as it was");
    const std::string text = b8::LinearText(target, 12.3456);
    if (std::string(c.text_after) == "*") continue;  // a unit code that changes the format of the number: only the acceptance is pinned
    Ck(text == c.text_after, row, c.label, "text of 12.3456 afterwards is '" + text + "', expected '" + c.text_after + "'");
  }
  Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// polygons, arrays, slope, view angle
// ---------------------------------------------------------------------------------------------------------------------------------
inline void CheckPolygonGroup(const char* row, const std::vector<PolygonCase>& cases, const char* group) {
  int n = 0;
  for (const PolygonCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<bm::Pt> out(3, bm::Pt{9.0, 9.0});  // a refused request must clear it
    const bm::Pt centre{c.centre.x, c.centre.y};
    const bool ok = c.circumscribed ? bm::PolygonCircumscribed(centre, c.radius, c.sides, c.rotation_deg, out) : bm::PolygonInscribed(centre, c.radius, c.sides, c.rotation_deg, out);
    Ck(ok == c.expect_ok, row, c.label, std::string("the polygon is ") + (c.expect_ok ? "given" : "refused"));
    if (!c.expect_ok) {
      Ck(out.empty(), row, c.label, "a refused request leaves the corner list empty");
      continue;
    }
    Ck(static_cast<int>(out.size()) == c.count, row, c.label, "corner count is " + std::to_string(out.size()) + ", expected " + std::to_string(c.count));
    if (static_cast<int>(out.size()) != c.count) continue;
    for (size_t k = 0; k < c.corners.size(); ++k) {
      const size_t i = c.index.empty() ? k : static_cast<size_t>(c.index[k]);
      famh::CheckNumber(row, c.label, "corner " + std::to_string(i) + " x", out[i].x, c.corners[k].x, c.tol);
      famh::CheckNumber(row, c.label, "corner " + std::to_string(i) + " y", out[i].y, c.corners[k].y, c.tol);
    }
  }
  Count(row, group, n);
}

inline void CheckArrayGroup(const char* row, const std::vector<ArrayCase>& cases, const char* group) {
  int n = 0;
  for (const ArrayCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    std::vector<bm::Pt> out(3, bm::Pt{9.0, 9.0});  // a refused request must clear it
    const bool ok = bm::LinearArray(bm::Pt{c.from.x, c.from.y}, bm::Pt{c.to.x, c.to.y}, c.count, c.last_anchor ? bm::ArrayAnchor::LastItem : bm::ArrayAnchor::SecondItem, out);
    Ck(ok == c.expect_ok, row, c.label, std::string("the array is ") + (c.expect_ok ? "given" : "refused"));
    if (!c.expect_ok) {
      Ck(out.empty(), row, c.label, "a refused request leaves the position list empty");
      continue;
    }
    Ck(static_cast<int>(out.size()) == c.expect_count, row, c.label, "item count is " + std::to_string(out.size()) + ", expected " + std::to_string(c.expect_count));
    if (static_cast<int>(out.size()) != c.expect_count) continue;
    for (size_t k = 0; k < c.points.size(); ++k) {
      const size_t i = c.index.empty() ? k : static_cast<size_t>(c.index[k]);
      famh::CheckNumber(row, c.label, "item " + std::to_string(i) + " x", out[i].x, c.points[k].x, c.tol);
      famh::CheckNumber(row, c.label, "item " + std::to_string(i) + " y", out[i].y, c.points[k].y, c.tol);
    }
  }
  Count(row, group, n);
}

inline void CheckSlopeAngleGroup(const char* row, const std::vector<SlopeAngleCase>& cases, const char* group) {
  int n = 0;
  for (const SlopeAngleCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const double got = gk::bim4::SlopeToDegrees(gk::bim4::SlopeFromRiseRun(c.rise, c.run));
    famh::CheckNumber(row, c.label, "angle in degrees", got, c.degrees, c.tol);
  }
  Count(row, group, n);
}

inline void CheckViewAngleGroup(const char* row, const std::vector<ViewAngleCase>& cases, const char* group) {
  int n = 0;
  for (const ViewAngleCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    const gk::outscape::SensorFit fit = c.fit == 1 ? gk::outscape::SensorFit::Horizontal : c.fit == 2 ? gk::outscape::SensorFit::Vertical : gk::outscape::SensorFit::Auto;
    const gk::outscape::FovPair got = gk::outscape::FieldOfViewForFit(c.sensor_mm, c.focal_mm, c.width_px, c.height_px, fit);
    famh::CheckNumber(row, c.label, "horizontal view angle", got.horizontal, c.horizontal_rad, c.tol);
    famh::CheckNumber(row, c.label, "vertical view angle", got.vertical, c.vertical_rad, c.tol);
    const gk::outscape::SensorExtent e = gk::outscape::SensorExtentForFit(c.sensor_mm, c.width_px, c.height_px, fit);
    famh::CheckNumber(row, c.label, "sensor extent along the width", e.widthMm, c.extent_width_mm, c.tol);
    famh::CheckNumber(row, c.label, "sensor extent along the height", e.heightMm, c.extent_height_mm, c.tol);
    if (c.width_px > 0 && c.height_px > 0) Ck(e.fitsWidth == c.fits_width, row, c.label, std::string("the sensor size is laid along the ") + (c.fits_width ? "width" : "height"));
  }
  Count(row, group, n);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// plot scale and sheets
// ---------------------------------------------------------------------------------------------------------------------------------
namespace c2d = dino8::kernel::cad2d;

inline void CheckPlotScaleGroup(const char* row, const std::vector<PlotScaleCase>& cases, const char* group) {
  int n = 0;
  for (const PlotScaleCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double f = -777.0;
    const bool ok = c2d::sq14::ParsePlotScale(c.text, f);
    Ck(ok == c.expect_ok, row, c.label, std::string("the scale text is ") + (c.expect_ok ? "read" : "refused"));
    if (ok && c.expect_ok) famh::CheckNumber(row, c.label, "drawing units per paper unit", f, c.factor, c.tol);
    if (!ok) famh::CheckNumber(row, c.label, "a refused text leaves the result untouched", f, -777.0, 0.0);
  }
  Count(row, group, n);
}

inline void CheckRealTextGroup(const char* row, const std::vector<RealTextCase>& cases, const char* group) {
  int n = 0;
  for (const RealTextCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double v = -777.0;
    const bool ok = c2d::sv::ParseReal(c.text, v);
    Ck(ok == c.expect_ok, row, c.label, std::string("the text is ") + (c.expect_ok ? "read as a number" : "not a number"));
    if (ok && c.expect_ok) famh::CheckNumber(row, c.label, "the number", v, c.value, 0.0);
    if (!ok) famh::CheckNumber(row, c.label, "a refused text leaves the result untouched", v, -777.0, 0.0);
  }
  Count(row, group, n);
}

inline void CheckSheetGroup(const char* row, const std::vector<SheetCase>& cases, const char* group) {
  int n = 0;
  for (const SheetCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    c2d::sq14::PageSetup s;
    s.paper = c.paper;
    s.scale = c.scale;
    s.landscape = c.landscape;
    c2d::sq14::PlotSheet out;
    const bool ok = c2d::sq14::SheetOf(s, out);
    Ck(ok == c.expect_ok, row, c.label, std::string("the sheet is ") + (c.expect_ok ? "given" : "refused"));
    if (!ok || !c.expect_ok) continue;
    famh::CheckNumber(row, c.label, "sheet width", out.paper_w, c.width, c.tol);
    famh::CheckNumber(row, c.label, "sheet height", out.paper_h, c.height, c.tol);
    famh::CheckNumber(row, c.label, "covered width", out.covers_w, c.covers_width, c.tol);
    famh::CheckNumber(row, c.label, "covered height", out.covers_h, c.covers_height, c.tol);
  }
  Count(row, group, n);
}

inline void CheckPaperSizeGroup(const char* row, const std::vector<PaperSizeCase>& cases, const char* group) {
  int n = 0;
  for (const PaperSizeCase& c : cases) {
    if (std::string(c.clause) != group) continue;
    ++n;
    double w = -1.0, h = -1.0;
    const bool ok = c2d::sq14::PaperSizeMm(c.name, w, h);
    Ck(ok == c.expect_ok, row, c.label, std::string("the paper name is ") + (c.expect_ok ? "known" : "refused"));
    if (ok && c.expect_ok) {
      famh::CheckNumber(row, c.label, "width in millimetres", w, c.width, 0.0);
      famh::CheckNumber(row, c.label, "height in millimetres", h, c.height, 0.0);
    }
  }
  Count(row, group, n);
}

}  // namespace fam_censusseven
