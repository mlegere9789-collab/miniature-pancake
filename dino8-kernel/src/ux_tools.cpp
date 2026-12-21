#include "dino8/kernel/ux_tools.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cctype>
#include <sstream>

namespace dino8::kernel::ux {

std::string FormatArchitectural(double inches, int denominator, bool suppress_zero_feet, bool suppress_zero_inches) {
  if (!std::isfinite(inches) || denominator < 1 || denominator > 256 || (denominator & (denominator - 1)) != 0) return std::string();
  if (std::fabs(inches) > 1e12) return std::string();
  const long long units = static_cast<long long>(std::floor(std::fabs(inches) * denominator + 0.5));   // nearest 1/denominator, halves up (= away from zero)
  const long long per_foot = 12LL * denominator;
  const long long feet = units / per_foot;
  const long long rem = units % per_foot;
  const long long whole = rem / denominator;
  long long num = rem % denominator, den = denominator;
  while (num != 0 && num % 2 == 0) { num /= 2; den /= 2; }
  const bool zero_inches = whole == 0 && num == 0;
  std::string inch_text;
  if (whole > 0 || num == 0) inch_text = std::to_string(whole);
  if (num != 0) inch_text += (whole > 0 ? " " : "") + std::to_string(num) + "/" + std::to_string(den);
  inch_text += "\"";
  const bool drop_feet = suppress_zero_feet && feet == 0;
  const bool drop_inches = suppress_zero_inches && zero_inches;
  std::string out;
  if (drop_feet && drop_inches) out = "0\"";
  else if (drop_feet) out = inch_text;
  else if (drop_inches) out = std::to_string(feet) + "'";
  else out = std::to_string(feet) + "'-" + inch_text;
  return (units > 0 && inches < 0 ? "-" : "") + out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool ModelStatistics::Resolve(const std::vector<std::string>& names, std::vector<int>& out) const {
  out.clear();
  for (const std::string& n : names) {
    int found = -1;
    for (size_t i = 0; i < defs_.size(); ++i) if (defs_[i].name == n) found = static_cast<int>(i);
    if (found < 0) return false;
    out.push_back(found);
  }
  return true;
}

bool ModelStatistics::DefineComponent(const std::string& name, long long edges, long long faces, const std::vector<std::string>& instances) {
  if (name.empty() || edges < 0 || faces < 0) return false;
  for (const Def& d : defs_) if (d.name == name) return false;
  std::vector<int> ids;
  if (!Resolve(instances, ids)) return false;
  defs_.push_back({name, edges, faces, ids});
  return true;
}

bool ModelStatistics::SetModel(long long edges, long long faces, const std::vector<std::string>& instances) {
  std::vector<int> ids;
  if (edges < 0 || faces < 0 || !Resolve(instances, ids)) return false;
  edges_ = edges;
  faces_ = faces;
  instances_ = ids;
  return true;
}

EntityCounts ModelStatistics::Expand(const std::vector<int>& instances) const {
  EntityCounts c;
  for (int i : instances) {
    const Def& d = defs_[static_cast<size_t>(i)];
    const EntityCounts inner = Expand(d.instances);
    c.edges += d.edges + inner.edges;
    c.faces += d.faces + inner.faces;
    c.components += 1 + inner.components;
  }
  return c;
}

EntityCounts ModelStatistics::Count(bool nested) const {
  if (!nested) return {edges_, faces_, static_cast<long long>(instances_.size())};
  EntityCounts c = Expand(instances_);
  c.edges += edges_;
  c.faces += faces_;
  return c;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<std::vector<std::string>> JournalsToDelete(const std::vector<JournalFile>& files, long long now_s, const CleanupRules& rules) {
  if (rules.max_age_days < 0 || rules.keep_newest < 0 || rules.max_files < 0) return std::nullopt;
  // rank[i] = position of file i when ordered newest first (modified descending, then later in the input first).
  std::vector<size_t> order(files.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
    if (files[a].modified_s != files[b].modified_s) return files[a].modified_s > files[b].modified_s;
    return a > b;
  });
  std::vector<size_t> rank(files.size());
  for (size_t r = 0; r < order.size(); ++r) rank[order[r]] = r;
  std::vector<std::string> out;
  const long long limit = static_cast<long long>(rules.max_age_days) * 86400LL;
  for (size_t i = 0; i < files.size(); ++i) {
    const bool too_old = now_s - files[i].modified_s > limit && rank[i] >= static_cast<size_t>(rules.keep_newest);
    const bool over_cap = rules.max_files > 0 && rank[i] >= static_cast<size_t>(rules.max_files);
    if (too_old || over_cap) out.push_back(files[i].name);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<PerpendicularGuideResult> PerpendicularGuide(double ax, double ay, double bx, double by, double cx, double cy) {
  for (double v : {ax, ay, bx, by, cx, cy}) if (!std::isfinite(v)) return std::nullopt;
  const double ex = bx - ax, ey = by - ay;
  const double len2 = ex * ex + ey * ey;
  if (!(len2 > 0.0)) return std::nullopt;
  PerpendicularGuideResult r;
  r.t = ((cx - ax) * ex + (cy - ay) * ey) / len2;
  r.foot_x = ax + r.t * ex;
  r.foot_y = ay + r.t * ey;
  const double dx = cx - r.foot_x, dy = cy - r.foot_y;
  r.distance = std::sqrt(dx * dx + dy * dy);
  const double len = std::sqrt(len2);
  // Signed distance of the cursor to the line, positive on the left of a -> b: the cross product of the edge direction with (cursor - a).
  const double cross = (ex * (cy - ay) - ey * (cx - ax)) / len;
  const double side = cross >= 0.0 ? 1.0 : -1.0;
  r.dir_x = -ey / len * side;
  r.dir_y = ex / len * side;
  r.on_edge = r.t >= 0.0 && r.t <= 1.0;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
std::optional<PlanView> ZoomToBorder(const PlanView& view, double window_w, double window_h, ScreenRect b) {
  for (double v : {view.centre_x, view.centre_y, view.half_width, view.half_height, window_w, window_h, b.x0, b.y0, b.x1, b.y1}) {
    if (!std::isfinite(v)) return std::nullopt;
  }
  if (!(view.half_width > 0.0) || !(view.half_height > 0.0) || !(window_w > 0.0) || !(window_h > 0.0)) return std::nullopt;
  const double bw = std::fabs(b.x1 - b.x0), bh = std::fabs(b.y1 - b.y0);
  if (!(bw > 0.0) || !(bh > 0.0)) return std::nullopt;
  const double mx = 0.5 * (b.x0 + b.x1), my = 0.5 * (b.y0 + b.y1);
  const double world_per_px_x = 2.0 * view.half_width / window_w, world_per_px_y = 2.0 * view.half_height / window_h;
  const double f = std::min(window_w / bw, window_h / bh);
  PlanView out;
  out.centre_x = view.centre_x + (mx - 0.5 * window_w) * world_per_px_x;
  out.centre_y = view.centre_y - (my - 0.5 * window_h) * world_per_px_y;
  out.half_width = view.half_width / f;
  out.half_height = view.half_height / f;
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
ColumnLayoutResult LayoutColumns(int panel_width, int min_column, int gap, int padding) {
  ColumnLayoutResult r;
  if (panel_width <= 0 || min_column <= 0 || gap < 0 || padding < 0) return r;
  const long long space = static_cast<long long>(panel_width) - 2LL * padding;
  if (space <= 0) return r;
  long long n = (space + gap) / (static_cast<long long>(min_column) + gap);
  if (n < 1) {
    r.too_narrow = true;
    n = 1;
  }
  const long long total = space - static_cast<long long>(gap) * (n - 1);
  const long long base = total / n, extra = total % n;
  for (long long i = 0; i < n; ++i) r.widths.push_back(static_cast<int>(base + (i < extra ? 1 : 0)));
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------------
bool LineWeight::SetPercent(int p) {
  if (p < kMinPercent || p > kMaxPercent) return false;
  percent_ = p;
  return true;
}

int LineWeight::Pixels(double base_px, const UiScale& scale) const {
  if (!std::isfinite(base_px) || !(base_px > 0.0)) return 0;
  const double v = base_px * percent_ * scale.Percent() / 10000.0;
  const long long px = static_cast<long long>(std::floor(v + 0.5));
  return px < 1 ? 1 : static_cast<int>(px);
}

std::string LineWeight::ToText() const { return "line_weight_percent=" + std::to_string(percent_) + "\n"; }

bool LineWeight::FromText(const std::string& text, LineWeight& out) {
  std::istringstream in(text);
  std::string line;
  bool seen = false;
  int value = 0;
  while (std::getline(in, line)) {
    size_t b = 0, e = line.size();
    while (b < e && std::isspace(static_cast<unsigned char>(line[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(line[e - 1]))) --e;
    line = line.substr(b, e - b);
    if (line.empty()) continue;
    const std::string key = "line_weight_percent=";
    if (line.rfind(key, 0) != 0 || seen) return false;
    const std::string num = line.substr(key.size());
    if (num.empty() || num.size() > 6) return false;
    for (char c : num) if (c < '0' || c > '9') return false;
    value = std::stoi(num);
    seen = true;
  }
  if (!seen || value < kMinPercent || value > kMaxPercent) return false;
  out.percent_ = value;
  return true;
}

}  // namespace dino8::kernel::ux
