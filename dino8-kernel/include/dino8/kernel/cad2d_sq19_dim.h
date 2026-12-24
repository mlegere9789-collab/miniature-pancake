#pragma once

// SQ19 drafting: dimension text (header only, namespace dino8::kernel::cad2d::sq19).
//  * the length text of a dimension in feet-and-inches units (engineering: decimal inches, architectural: whole inches and a fraction with a denominator
//    of 2^places) with the zero suppression value of DIMZIN (the low two bits: 0 leaves out zero feet and precisely zero inches, 1 shows both, 2 shows zero
//    feet and leaves out zero inches, 3 shows zero inches and leaves out zero feet);
//  * the tolerance text of a dimension with its own decimal places DIMTDEC, as a symmetrical value or as an upper and a lower deviation (stacked);
//  * the colour index of dimension text from DIMCLRT (0 follows the block, 256 the layer);
//  * moving the text of a linear dimension away from its default place (DIMTMOVE) and putting it back (reset).
// Written from plain arithmetic and plane geometry. Reading used where a rule is not fixed by a formula: inches count as zero only when nothing, not
// even a fraction, is left of them; a length that is zero in both parts shows "0" when both zeros are left out; the leader of moved text joins the
// dimension line (the nearest point of its segment) to the text and exists only while the text is off that line.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/cad2d_sq16_dim.h"
#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq19 {

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Feet and inches.
// `lunits` 3 is engineering (decimal inches with `places` decimals), 4 is architectural (whole inches and a fraction of an inch with denominator
// 2^places, reduced); `places` is cut to 0 to 8. `zin` is DIMZIN; only its low two bits count here. `dsep` replaces the decimal point of engineering inches.
inline std::string FeetInchText(double value, int lunits, int places, int zin, const std::string& dsep = ".") {
  places = std::max(0, std::min(8, places));
  const double a = std::fabs(value);
  long long feet = 0;
  bool inch_zero = false;
  std::string inch;
  if (lunits == 4) {
    const long long den = 1LL << places;
    const long long n = std::llround(a * static_cast<double>(den));
    const long long whole_in = n / den;
    const long long num = n % den;
    feet = whole_in / 12;
    const long long in_whole = whole_in % 12;
    inch_zero = in_whole == 0 && num == 0;
    inch = std::to_string(in_whole);
    if (num != 0) {
      long long g = num, h = den;
      while (h != 0) { const long long t = g % h; g = h; h = t; }
      inch += " " + std::to_string(num / g) + "/" + std::to_string(den / g);
    }
  } else {
    long long scale = 1;
    for (int i = 0; i < places; ++i) scale *= 10;
    const long long t = std::llround(a * static_cast<double>(scale));
    feet = t / (12 * scale);
    const long long rem = t % (12 * scale);
    inch_zero = rem == 0;
    inch = std::to_string(rem / scale);
    if (places > 0) {
      std::string frac = std::to_string(rem % scale);
      frac.insert(0, static_cast<size_t>(places) - frac.size(), '0');
      inch += dsep + frac;
    }
  }
  const int mode = zin & 3;
  const bool show_feet = feet != 0 || mode == 1 || mode == 2;
  const bool show_inch = !inch_zero || mode == 1 || mode == 3;
  std::string body;
  if (show_feet) body += std::to_string(feet) + "'";
  if (show_feet && show_inch) body += "-";
  if (show_inch) body += inch + "\"";
  if (!show_feet && !show_inch) body = "0";
  const bool zero = feet == 0 && inch_zero;
  return (value < 0 && !zero ? "-" : "") + body;
}

// The primary length text of a dimension in any linear unit style: `lunits` 2 is decimal (DIMDEC places, DIMDSEP, DIMZIN bits 4 and 8), 3 and 4 are
// feet and inches with DIMDEC places and the DIMZIN suppression of zero feet and zero inches.
inline std::string DimLengthText(const sv::Store& s, double measured, double lfac, int lunits, int dec) {
  if (lunits == 3 || lunits == 4) return FeetInchText(sq16::RoundDimensionValue(s, measured * lfac), lunits, dec, static_cast<int>(s.Num("DIMZIN")), s.Str("DIMDSEP"));
  return sq16::PrimaryMeasurementText(s, measured, lfac, dec);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Tolerance text.
struct ToleranceText {
  bool symmetric = false;
  std::string upper, lower;  // deviation: the signed upper and lower values; symmetric: upper holds the value after the plus-minus sign
  std::string mtext;         // what the dimension text shows: "+-value", or the upper over the lower as a stacked pair
};
// The tolerance of a dimension with the upper value `tp` (DIMTP) and the lower value `tm` (DIMTM): the numbers have DIMTDEC places and use DIMDSEP.
// Equal values give one symmetrical tolerance, "\xC2\xB1" and the value. Different values give the upper deviation over the lower one: the upper keeps the sign
// of tp (a plus for a positive value), the lower is the negative of tm (a minus for a positive tm, a plus for a negative one); a deviation of zero has no
// sign. The pair is stacked without a bar in the multiline text code "\S<upper>^<lower>;".
inline ToleranceText DimToleranceText(const sv::Store& s, double tp, double tm) {
  const int places = static_cast<int>(s.Num("DIMTDEC"));
  const std::string dsep = s.Str("DIMDSEP");
  const int zin = static_cast<int>(s.Num("DIMTZIN")) & 12;  // bit 4 leaves out the zero before the separator, bit 8 the zeros after the last non-zero place
  auto num = [&](double v) { return sq16::DimNumber(std::fabs(v), places, dsep, zin); };
  auto signed_num = [&](double v) { return std::string(v > 0 ? "+" : v < 0 ? "-" : "") + num(v); };
  ToleranceText t;
  if (tp == tm) {
    t.symmetric = true;
    t.upper = num(tp);
    t.mtext = "\xC2\xB1" + t.upper;
    return t;
  }
  t.upper = signed_num(tp);
  t.lower = signed_num(-tm);
  t.mtext = "\\S" + t.upper + "^" + t.lower + ";";
  return t;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// DIMCLRT: the colour index the text of a dimension is drawn in. 0 takes the colour of the block or object that holds the dimension, 256 the colour of its
// layer, 1 to 255 are the colour themselves.
inline int DimTextColorIndex(const sv::Store& s, int block_color, int layer_color) {
  const int c = static_cast<int>(s.Num("DIMCLRT"));
  if (c == 0) return block_color;
  if (c == 256) return layer_color;
  return c;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Dimension text away from its default place. A linear dimension measures from `a` to `b`; its dimension line is the segment from a to b moved by `offset`
// to the left of the direction a to b. The text starts at the middle of the dimension line.
struct LinearDimGeom {
  P2 a, b;
  double offset = 0;
};
struct DimTextPlacement {
  bool ok = false;        // false for a refused mode or a dimension of no length
  P2 text;                // where the text is
  double offset = 0;      // the offset of the dimension line afterwards
  bool leader = false;
  P2 leader_from, leader_to;  // the leader runs from the dimension line to the text
};

inline P2 DefaultDimTextPoint(const LinearDimGeom& g) {
  const P2 mid{(g.a.x + g.b.x) / 2, (g.a.y + g.b.y) / 2};
  const double len = Dist(g.a, g.b);
  if (!(len > 0)) return mid;
  return {mid.x - g.offset * (g.b.y - g.a.y) / len, mid.y + g.offset * (g.b.x - g.a.x) / len};
}

// Moves the text to `to`. DIMTMOVE 0: the dimension line goes with the text, to the side of the measured line on which the text now is (the new offset is the
// distance of `to` from the line a-b measured to the left); no leader. 1: the dimension line stays and a leader joins it to the text while the text is off the line.
// 2: the text moves freely, the dimension line stays, no leader. Other values are refused.
inline DimTextPlacement MoveDimensionText(const LinearDimGeom& g, int dimtmove, P2 to) {
  DimTextPlacement r;
  const double len = Dist(g.a, g.b);
  if (dimtmove < 0 || dimtmove > 2 || !(len > 0)) return r;
  const double ux = (g.b.x - g.a.x) / len, uy = (g.b.y - g.a.y) / len;
  const double nx = -uy, ny = ux;
  r.ok = true;
  r.text = to;
  r.offset = g.offset;
  if (dimtmove == 0) {
    r.offset = (to.x - g.a.x) * nx + (to.y - g.a.y) * ny;
    return r;
  }
  if (dimtmove == 1) {
    const P2 s0{g.a.x + g.offset * nx, g.a.y + g.offset * ny};
    const double t = std::max(0.0, std::min(len, (to.x - s0.x) * ux + (to.y - s0.y) * uy));
    const P2 foot{s0.x + t * ux, s0.y + t * uy};
    if (Dist(foot, to) > 1e-9) {
      r.leader = true;
      r.leader_from = foot;
      r.leader_to = to;
    }
  }
  return r;
}

// Puts the text back at the middle of the dimension line, as it is now, and removes the leader.
inline DimTextPlacement ResetDimensionText(const LinearDimGeom& g) {
  DimTextPlacement r;
  if (!(Dist(g.a, g.b) > 0)) return r;
  r.ok = true;
  r.text = DefaultDimTextPoint(g);
  r.offset = g.offset;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// The in-place text editor of a dimension. In it "<>" stands for the measurement and "[]" for the alternate units. A dimension keeps the text the user typed
// (empty: the text is generated). Opening the editor on a dimension without typed text shows its generated text as markers: "<>", and "<> []" when the dimension
// has alternate units; with typed text the editor shows that text as it is. Writing back: text that is empty or is exactly the markers of the generated text clears
// the typed text (the dimension follows its measurement again); any other text is kept as typed.
struct DimTextRecord {
  std::string user_text;
  bool alt_units_on = false;
};
inline std::string OpenDimensionTextEditor(const DimTextRecord& d) {
  if (!d.user_text.empty()) return d.user_text;
  return d.alt_units_on ? "<> []" : "<>";
}
inline void WriteBackDimensionText(DimTextRecord& d, const std::string& edited) {
  const std::string generated = d.alt_units_on ? "<> []" : "<>";
  if (edited.empty() || edited == generated) d.user_text.clear();
  else d.user_text = edited;
}
// The text the dimension shows: the typed text with its markers filled in, or the generated text (with the alternate units in brackets when it has them).
inline std::string ShownDimensionText(const DimTextRecord& d, const std::string& primary, const std::string& alternate, const sq16::DimTextStyle& st) {
  return sq16::ComposeDimensionText(d.user_text.empty() ? std::string(d.alt_units_on ? "<> []" : "<>") : d.user_text, primary, alternate, st);
}

}  // namespace dino8::kernel::cad2d::sq19
