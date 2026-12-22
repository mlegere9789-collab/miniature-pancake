#pragma once

// Outscape wave 27, miscellany: shrinking the point selection of a stroke by one point, and supersampled anti-aliasing of a pixel. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Select less -----------------------------------------------------------------------------------------------------------------------------
// The points of a stroke lie in a row; each point is next to the one before and the one after it (a closed stroke also joins its last point to its first one, an open one has two ends with one neighbour each, and a
// stroke of one point has no neighbour). Select less shrinks the selection by one point at its border: a selected point stays selected only when all its neighbours are selected, and a point that is not selected stays
// unselected. Every point is judged by the selection before the step (the shrinking does not cascade within one step). A selected run that reaches the open end of a stroke keeps its end point, since the end has no
// unselected neighbour; a stroke with nothing selected, or with everything selected, is unchanged.
inline std::vector<bool> SelectLess(const std::vector<bool>& selected, bool closed) {
  const size_t n = selected.size();
  std::vector<bool> out(n, false);
  for (size_t i = 0; i < n; ++i) {
    if (!selected[i]) continue;
    bool keep = true;
    if (i > 0) keep = keep && selected[i - 1];
    if (i + 1 < n) keep = keep && selected[i + 1];
    if (closed && n > 2) {
      if (i == 0) keep = keep && selected[n - 1];
      if (i + 1 == n) keep = keep && selected[0];
    }
    out[i] = keep;
  }
  return out;
}

// ---- Anti-aliasing ---------------------------------------------------------------------------------------------------------------------------
// The value of pixel (px, py), which covers [px, px + 1) x [py, py + 1), is the mean of the shape's indicator (1 inside, 0 outside) over n x n samples on a regular grid at
// (px + (a + 1/2) / n, py + (b + 1/2) / n) for a, b = 0 .. n - 1: the coverage of the pixel as far as the grid resolves it. n below 1 counts as 1 (one sample at the pixel centre: no anti-aliasing, only 0 or 1).
inline double SupersampleCoverage(const std::function<bool(double, double)>& inside, int px, int py, int n) {
  const int m = std::max(n, 1);
  int hits = 0;
  for (int b = 0; b < m; ++b)
    for (int a = 0; a < m; ++a)
      if (inside(px + (a + 0.5) / m, py + (b + 0.5) / m)) ++hits;
  return static_cast<double>(hits) / (static_cast<double>(m) * static_cast<double>(m));
}
// The coverage image of a w x h picture, row-major, top row first; an empty image for a size below 1.
inline std::vector<double> SupersampleImage(const std::function<bool(double, double)>& inside, int w, int h, int n) {
  std::vector<double> img(static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0)));
  for (int y = 0; y < std::max(h, 0); ++y)
    for (int x = 0; x < std::max(w, 0); ++x) img[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = SupersampleCoverage(inside, x, y, n);
  return img;
}

}  // namespace dino8::kernel::outscape
