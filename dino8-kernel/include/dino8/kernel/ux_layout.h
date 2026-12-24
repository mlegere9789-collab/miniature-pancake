#pragma once

// Layout arithmetic of the interface as pure logic (namespace dino8::kernel::ux):
//  * AreaLayout: the window divided into rectangular areas that can be split in two and joined again;
//  * PageSetup: paper sizes (ISO 216 A series, ANSI Letter, Legal, Tabloid), orientation and margins, and the printable area they leave;
//  * VirtualList: which rows of a long list are drawn for a scroll position, and which rows differ between two versions of the list.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dino8::kernel::ux {

// ---------------------------------------------------------------------------------------------------------------------------------
struct AreaRect { int x = 0, y = 0, w = 0, h = 0; };   // pixels; x to the right, y downwards; the area covers x..x+w-1 and y..y+h-1

enum class SplitDirection { Horizontal, Vertical };   // Horizontal: a horizontal dividing line (the parts lie one above the other); Vertical: side by side

class AreaLayout {
 public:
  static constexpr int kMinSide = 20;   // no area is narrower or lower than this
  // One area, id 1, covering the whole window. A window with a side below kMinSide is raised to kMinSide.
  AreaLayout(int width, int height);
  size_t Count() const { return areas_.size(); }
  std::optional<AreaRect> Rect(int id) const;
  std::vector<int> Ids() const;   // in the order the areas were made
  // Splits an area with a dividing line `offset` pixels from its top (Horizontal) or left edge (Vertical). The first part keeps the id and the offset
  // as its height / width; the second part is a new area (id = one more than the largest id ever used) and gets the rest. Returns the new id, or 0
  // (nothing changes) for an unknown id or an offset that leaves a part smaller than kMinSide.
  int Split(int id, SplitDirection dir, int offset);
  // Joins two areas into one: allowed only when they share a whole side (same x and width and one directly above the other, or same y and height and
  // one directly beside the other). The joined area covers both and keeps the id `keep`; `remove` disappears. False (nothing changes) otherwise, for
  // an unknown id, or the same id twice.
  bool Join(int keep, int remove);

 private:
  struct Area { int id; AreaRect r; };
  std::vector<Area> areas_;
  int next_id_ = 2;
  int width_, height_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
enum class PaperSize { A0, A1, A2, A3, A4, A5, Letter, Legal, Tabloid };
enum class Orientation { Portrait, Landscape };

const char* PaperName(PaperSize p);   // "A0" .. "A5", "Letter", "Legal", "Tabloid"
bool ParsePaper(const std::string& text, PaperSize& out);   // those names in any letter case, blanks around ignored
// The size of the paper in portrait (width, height) in millimetres: A0 is 841 x 1189, and each next size is half the long side (rounded down) by the old
// short side (ISO 216); Letter is 8.5 x 11 in, Legal 8.5 x 14 in and Tabloid 11 x 17 in with 25.4 mm to the inch.
std::pair<double, double> PaperMillimetres(PaperSize p);

struct Margins { double left = 0, top = 0, right = 0, bottom = 0; };   // millimetres, from the paper edge inwards

class PageSetup {
 public:
  void SetPaper(PaperSize p) { paper_ = p; }
  void SetOrientation(Orientation o) { orientation_ = o; }
  PaperSize Paper() const { return paper_; }
  Orientation GetOrientation() const { return orientation_; }
  // Margins of 0 or more; refused (false, unchanged) for a negative or non-finite margin or for margins that leave no printable area on the current paper
  // and orientation (left + right >= width, or top + bottom >= height).
  bool SetMargins(const Margins& m);
  const Margins& GetMargins() const { return margins_; }
  // The sheet as it lies: portrait (width x height), or landscape with the two swapped.
  std::pair<double, double> SheetMillimetres() const;
  // The printable rectangle on the sheet: x, y of its corner nearest the sheet's top left and its width and height.
  struct Printable { double x, y, w, h; };
  Printable PrintableArea() const;
  // Changing paper or orientation after the margins were set can leave them without a printable area: the margins are then cleared to 0.
  void Normalise();
  // "paper=A4", "orientation=landscape", "margins=<left>,<top>,<right>,<bottom>" (shortest text that reads back exactly), in that order.
  std::string ToText() const;
  static bool FromText(const std::string& text, PageSetup& out);   // false (out untouched) unless the three lines are each present once and valid

 private:
  PaperSize paper_ = PaperSize::A4;
  Orientation orientation_ = Orientation::Portrait;
  Margins margins_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class VirtualList {
 public:
  // Rows are `row_height` pixels high (above 0; a smaller value is taken as 1); the window shows `viewport_height` pixels (0 or more); `overscan` extra
  // rows (0 or more) are drawn above and below so scrolling does not show gaps.
  VirtualList(int total_rows, int row_height, int viewport_height, int overscan);
  // The rows drawn when the list is scrolled `scroll` pixels from its top (held to 0 .. the largest scroll that still fills the window, or 0 if the list
  // is shorter than the window): rows first .. last - 1. The rows that intersect the window are those from floor(scroll / row_height) to
  // ceil((scroll + viewport_height) / row_height) - 1, widened by the overscan on both sides and held to 0 .. total_rows.
  struct Range { int first, last; };
  Range Visible(long long scroll) const;
  long long MaxScroll() const;
  // The indices of the rows whose text differs between the two versions of the list, in increasing order; rows past the end of the shorter list count
  // as different.
  static std::vector<int> ChangedRows(const std::vector<std::string>& before, const std::vector<std::string>& after);
  // The rows to redraw after the list changed: the changed rows that lie inside Visible(scroll) of the new list.
  std::vector<int> RowsToRedraw(const std::vector<std::string>& before, const std::vector<std::string>& after, long long scroll) const;

 private:
  int total_, row_h_, view_h_, overscan_;
};

}  // namespace dino8::kernel::ux
