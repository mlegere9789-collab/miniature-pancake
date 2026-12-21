#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Exchange of analysis results (solar, shadow, view, carbon ...) as tables and rasters for reports.
//
// CSV follows RFC 4180: records end with CRLF (also the last), fields are separated by commas, a field holding a comma, a double quote, CR or LF is
// enclosed in double quotes and its quotes are doubled, the first record is the header. Numbers are written in the shortest form that reads back as the
// same value (float32 for grid values, double for coordinates), never with a locale-dependent separator.
//
// GeoTIFF is a baseline little-endian TIFF 6.0 file (one uncompressed strip, one 32-bit IEEE float sample per pixel, BlackIsZero) with the GeoTIFF 1.0
// tags: ModelPixelScaleTag (33550) = (cell width, cell height, 0), ModelTiepointTag (33922) = (0, 0, 0, origin x, origin y, 0) tying the outer top-left
// corner of the first pixel, and a GeoKeyDirectoryTag (34735) with GTModelTypeGeoKey (1 projected, 2 geographic), GTRasterTypeGeoKey (1 = pixel is area) and
// ProjectedCSTypeGeoKey (3072) or GeographicTypeGeoKey (2048) = the EPSG code. Cells without data are NaN and, when there are any, the GDAL_NODATA tag
// (42113) says "nan". Pixel rows run from the top (north) row down.
//
// Not covered here (open row D8-FORMA-SPLIT-7801): image outputs (PNG heat maps), tiled or compressed TIFF, several bands, user-defined coordinate
// systems and datum shifts, and the Forma analysis panels that call these.
struct AnalysisGrid {
  int columns = 0;
  int rows = 0;
  double origin_x = 0, origin_y = 0;      // outer top-left corner of cell (0, 0), model units
  double cell_width = 1, cell_height = 1;  // > 0
  std::vector<float> values;               // columns * rows, row by row from the top; NaN = no data
  int epsg = 0;                            // 1..32766
  bool geographic = false;                 // the EPSG code is a geographic coordinate system
  std::string name = "value";              // header of the value column
};

bool ValidateAnalysisGrid(const AnalysisGrid& grid, std::string* error = nullptr);

// Header plus rows of equal width; fails for a row of another width or a field with a NUL byte.
bool WriteCsv(const std::vector<std::string>& header, const std::vector<std::vector<std::string>>& rows, std::string& out, std::string* error = nullptr);

// One record per cell with data: x, y (cell centre) and the value, rows from the top, cells left to right; header "x,y,<name>".
bool AnalysisGridToCsv(const AnalysisGrid& grid, std::string& out, std::string* error = nullptr);

bool SaveAnalysisGeoTiff(const std::string& path, const AnalysisGrid& grid, std::string* error = nullptr);

}  // namespace dino8::kernel
