#pragma once

// Parameter-formula engine used by the BIM families: family and global parameter formulas (arithmetic, trigonometric, rounding and
// conditional functions), property expressions (statistical and math functions, logical functions, text search) and CSV lookup tables
// read by a size-lookup function. Pure code over plain values; no geometry.
//
// Conventions (all fixed here, none taken from a vendor program):
//  * Quantities are stored in SI base units (metres, square metres, cubic metres, radians) with a dimension tag. A number written
//    with a unit suffix directly after it ("300mm", "2.5m", "4m2", "1m3", "90deg", "1rad") is converted at parse time. Plain
//    numbers have the dimension Number.
//  * Operators, from the loosest to the tightest binding: comparison (< <= > >= = <>), + -, * /, unary minus, ^ (right associative, so
//    -2^2 = -4 and 2^3^2 = 512). + - need equal dimensions. * and /: a Number scales any dimension; Length*Length = Area,
//    Length*Area = Area*Length = Volume, Area/Length = Length, Volume/Length = Area, Volume/Area = Length, X/X = Number; any other
//    mix is an error. Comparison of numbers needs equal dimensions; texts and booleans compare with = and <> only.
//  * Rounding follows the open spreadsheet formula convention: ROUND is half away from zero, ROUNDUP goes away from zero, ROUNDDOWN
//    towards zero, each with an optional number of decimals (default 0); MROUND is the nearest multiple (half away from zero),
//    MROUNDUP away from zero and MROUNDDOWN towards zero to a multiple; MOD(x, m) = x - m floor(x / m).
//  * Function names are not case sensitive; variable names are.
#include <map>
#include <string>
#include <vector>

namespace dino8::kernel::sq15 {

enum class Dim { Number, Length, Area, Volume, Angle };

struct Value {
  enum class Kind { Number, Text, Bool, Undefined };
  Kind kind = Kind::Undefined;
  double num = 0;
  std::string text;
  bool flag = false;
  Dim dim = Dim::Number;
  static Value Num(double v, Dim d = Dim::Number);
  static Value Txt(const std::string& s);
  static Value Bool(bool b);
  static Value Undef();
};

// A table of rows read from CSV text: the first line holds the column names; every later line is a row with as many fields.
// RFC 4180 quoting: a field in double quotes may hold commas, line breaks and doubled quotes; lines end with LF or CRLF.
struct LookupTable {
  std::vector<std::string> columns;
  std::vector<std::vector<std::string>> rows;
  static bool ParseCsv(const std::string& text, LookupTable& out, std::string& error);
  // Reads a CSV file (binary, bytes as they are) and parses it; false with a message when the file cannot be read.
  static bool LoadFile(const std::string& path, LookupTable& out, std::string& error);
  // Rows are matched on the first keys.size() columns (numbers compare to within 1e-9 relative, texts exactly, the first matching row
  // wins). ok is false for an unknown result column or more keys than columns. found is false when no row matches (the caller then
  // uses its fallback).
  struct Hit {
    bool ok = false;
    bool found = false;
    Value value;
    std::string error;
  };
  Hit Lookup(const std::vector<Value>& keys, const std::string& result_column) const;
};

struct EvalResult {
  bool ok = false;
  std::string error;
  Value value;
};

using Tables = std::map<std::string, LookupTable>;

// Functions: sin cos tan (a Number or Angle argument, in radians), asin acos atan (Number in, Angle out), sqrt (Number, or Area ->
// Length), abs (keeps the dimension), exp ln log (log10) (Number only), pow(x, n) / power(x, n) (n a Number; Length^2 = Area,
// Length^3 = Volume, any dimension^1, a Number to any power), round roundup rounddown (x[, decimals]), mround mroundup mrounddown
// (x, multiple: same dimension), mod (x, m: same dimension, m != 0), sum avg min max (one or more arguments of one dimension),
// if(c, a, b) (only the chosen branch is evaluated), ifs(c1, v1, c2, v2, ...) (the first true condition's value, an undefined value when
// none is true; an odd argument count is an error), and or (one or more booleans, all evaluated), not, xor (two or more: true when an
// odd number are true), isundefined(x), contains(text, part) (case sensitive; the empty part is always found),
// size_lookup(table, result_column, fallback, key1, key2, ...) (the table named in `tables`). Constants: pi, true, false.
EvalResult Evaluate(const std::string& expr, const std::map<std::string, Value>& vars, const Tables* tables = nullptr);

// The variable names a formula reads (identifiers that are not function names, constants or text), sorted, without duplicates.
std::vector<std::string> FormulaIdentifiers(const std::string& expr);

// A parameter is either a constant value or a formula over other parameters.
struct ParamDef {
  std::string name;
  bool is_formula = false;
  std::string formula;
  Value value;
};
struct ParamResult {
  std::map<std::string, EvalResult> results;            // one entry per parameter
  std::vector<std::vector<std::string>> cycles;         // circular groups: names sorted, groups sorted by their first name
};
// Evaluates every parameter after the parameters it reads. A parameter in a circular group, a self-reference included, gets the error
// "circular reference" and every parameter that depends on one gets the error "depends on a circular reference"; a name that is not a
// parameter gives "unknown name"; all other parameters evaluate normally.
ParamResult ResolveParameters(const std::vector<ParamDef>& defs, const Tables* tables = nullptr);

}  // namespace dino8::kernel::sq15
