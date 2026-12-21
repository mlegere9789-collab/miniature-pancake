#include "dino8/kernel/ux_layout.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

std::string Shortest(double v) {
  char buf[40];
  for (int p = 1; p <= 17; ++p) {
    std::snprintf(buf, sizeof buf, "%.*g", p, v);
    if (std::strtod(buf, nullptr) == v) break;
  }
  return buf;
}

std::string Trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

bool ParseNumber(const std::string& text, double& out) {
  const std::string t = Trim(text);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size() || !std::isfinite(v)) return false;
  out = v;
  return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
AreaLayout::AreaLayout(int width, int height) : width_(std::max(width, kMinSide)), height_(std::max(height, kMinSide)) {
  areas_.push_back({1, {0, 0, width_, height_}});
}

std::optional<AreaRect> AreaLayout::Rect(int id) const {
  for (const Area& a : areas_) if (a.id == id) return a.r;
  return std::nullopt;
}

std::vector<int> AreaLayout::Ids() const {
  std::vector<int> v;
  for (const Area& a : areas_) v.push_back(a.id);
  return v;
}

int AreaLayout::Split(int id, SplitDirection dir, int offset) {
  for (size_t i = 0; i < areas_.size(); ++i) {
    if (areas_[i].id != id) continue;
    const AreaRect r = areas_[i].r;
    const int span = dir == SplitDirection::Horizontal ? r.h : r.w;
    if (offset < kMinSide || span - offset < kMinSide) return 0;
    AreaRect first = r, second = r;
    if (dir == SplitDirection::Horizontal) {
      first.h = offset;
      second.y = r.y + offset;
      second.h = r.h - offset;
    } else {
      first.w = offset;
      second.x = r.x + offset;
      second.w = r.w - offset;
    }
    areas_[i].r = first;
    const int nid = next_id_++;
    areas_.push_back({nid, second});
    return nid;
  }
  return 0;
}

bool AreaLayout::Join(int keep, int remove) {
  if (keep == remove) return false;
  int ki = -1, ri = -1;
  for (size_t i = 0; i < areas_.size(); ++i) {
    if (areas_[i].id == keep) ki = static_cast<int>(i);
    if (areas_[i].id == remove) ri = static_cast<int>(i);
  }
  if (ki < 0 || ri < 0) return false;
  const AreaRect a = areas_[ki].r, b = areas_[ri].r;
  AreaRect u;
  if (a.x == b.x && a.w == b.w && (a.y + a.h == b.y || b.y + b.h == a.y)) {
    u = {a.x, std::min(a.y, b.y), a.w, a.h + b.h};
  } else if (a.y == b.y && a.h == b.h && (a.x + a.w == b.x || b.x + b.w == a.x)) {
    u = {std::min(a.x, b.x), a.y, a.w + b.w, a.h};
  } else {
    return false;
  }
  areas_[ki].r = u;
  areas_.erase(areas_.begin() + ri);
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
const char* PaperName(PaperSize p) {
  switch (p) {
    case PaperSize::A0: return "A0";
    case PaperSize::A1: return "A1";
    case PaperSize::A2: return "A2";
    case PaperSize::A3: return "A3";
    case PaperSize::A4: return "A4";
    case PaperSize::A5: return "A5";
    case PaperSize::Letter: return "Letter";
    case PaperSize::Legal: return "Legal";
    case PaperSize::Tabloid: return "Tabloid";
  }
  return "";
}

bool ParsePaper(const std::string& text, PaperSize& out) {
  const std::string t = Lower(Trim(text));
  for (PaperSize p : {PaperSize::A0, PaperSize::A1, PaperSize::A2, PaperSize::A3, PaperSize::A4, PaperSize::A5, PaperSize::Letter, PaperSize::Legal,
                      PaperSize::Tabloid}) {
    if (t == Lower(PaperName(p))) { out = p; return true; }
  }
  return false;
}

std::pair<double, double> PaperMillimetres(PaperSize p) {
  switch (p) {
    case PaperSize::A0: return {841.0, 1189.0};
    case PaperSize::A1: return {594.0, 841.0};
    case PaperSize::A2: return {420.0, 594.0};
    case PaperSize::A3: return {297.0, 420.0};
    case PaperSize::A4: return {210.0, 297.0};
    case PaperSize::A5: return {148.0, 210.0};
    case PaperSize::Letter: return {215.9, 279.4};
    case PaperSize::Legal: return {215.9, 355.6};
    case PaperSize::Tabloid: return {279.4, 431.8};
  }
  return {0.0, 0.0};
}

std::pair<double, double> PageSetup::SheetMillimetres() const {
  const auto s = PaperMillimetres(paper_);
  return orientation_ == Orientation::Portrait ? s : std::make_pair(s.second, s.first);
}

bool PageSetup::SetMargins(const Margins& m) {
  for (double v : {m.left, m.top, m.right, m.bottom}) if (!std::isfinite(v) || v < 0.0) return false;
  const auto s = SheetMillimetres();
  if (m.left + m.right >= s.first || m.top + m.bottom >= s.second) return false;
  margins_ = m;
  return true;
}

PageSetup::Printable PageSetup::PrintableArea() const {
  const auto s = SheetMillimetres();
  return {margins_.left, margins_.top, s.first - margins_.left - margins_.right, s.second - margins_.top - margins_.bottom};
}

void PageSetup::Normalise() {
  const auto s = SheetMillimetres();
  if (margins_.left + margins_.right >= s.first || margins_.top + margins_.bottom >= s.second) margins_ = Margins{};
}

std::string PageSetup::ToText() const {
  return std::string("paper=") + PaperName(paper_) + "\norientation=" + (orientation_ == Orientation::Portrait ? "portrait" : "landscape") +
         "\nmargins=" + Shortest(margins_.left) + "," + Shortest(margins_.top) + "," + Shortest(margins_.right) + "," + Shortest(margins_.bottom) + "\n";
}

bool PageSetup::FromText(const std::string& text, PageSetup& out) {
  PageSetup r;
  bool hp = false, ho = false, hm = false;
  std::istringstream in(text);
  std::string line;
  Margins m;
  while (std::getline(in, line)) {
    line = Trim(line);
    if (line.empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = Trim(line.substr(0, eq)), val = Trim(line.substr(eq + 1));
    if (key == "paper") {
      if (hp || !ParsePaper(val, r.paper_)) return false;
      hp = true;
    } else if (key == "orientation") {
      const std::string v = Lower(val);
      if (ho || (v != "portrait" && v != "landscape")) return false;
      r.orientation_ = v == "portrait" ? Orientation::Portrait : Orientation::Landscape;
      ho = true;
    } else if (key == "margins") {
      if (hm) return false;
      double nums[4];
      size_t pos = 0;
      for (int i = 0; i < 4; ++i) {
        const size_t comma = val.find(',', pos);
        if ((i < 3) != (comma != std::string::npos)) return false;
        if (!ParseNumber(val.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos), nums[i])) return false;
        pos = comma + 1;
      }
      m = {nums[0], nums[1], nums[2], nums[3]};
      hm = true;
    } else {
      return false;
    }
  }
  if (!hp || !ho || !hm || !r.SetMargins(m)) return false;
  out = r;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
VirtualList::VirtualList(int total_rows, int row_height, int viewport_height, int overscan)
    : total_(std::max(total_rows, 0)), row_h_(std::max(row_height, 1)), view_h_(std::max(viewport_height, 0)), overscan_(std::max(overscan, 0)) {}

long long VirtualList::MaxScroll() const {
  const long long content = static_cast<long long>(total_) * row_h_;
  return content > view_h_ ? content - view_h_ : 0;
}

VirtualList::Range VirtualList::Visible(long long scroll) const {
  const long long s = std::min(std::max(scroll, 0LL), MaxScroll());
  long long first = s / row_h_;
  long long last = (s + view_h_ + row_h_ - 1) / row_h_;   // one past the last row that intersects the window
  first = std::max(first - overscan_, 0LL);
  last = std::min(last + overscan_, static_cast<long long>(total_));
  if (last < first) last = first;
  return {static_cast<int>(first), static_cast<int>(last)};
}

std::vector<int> VirtualList::ChangedRows(const std::vector<std::string>& before, const std::vector<std::string>& after) {
  std::vector<int> out;
  const size_t n = std::max(before.size(), after.size());
  for (size_t i = 0; i < n; ++i) {
    if (i >= before.size() || i >= after.size() || before[i] != after[i]) out.push_back(static_cast<int>(i));
  }
  return out;
}

std::vector<int> VirtualList::RowsToRedraw(const std::vector<std::string>& before, const std::vector<std::string>& after, long long scroll) const {
  const VirtualList now(static_cast<int>(after.size()), row_h_, view_h_, overscan_);
  const Range r = now.Visible(scroll);
  std::vector<int> out;
  for (int i : ChangedRows(before, after)) if (i >= r.first && i < r.last) out.push_back(i);
  return out;
}

}  // namespace dino8::kernel::ux
