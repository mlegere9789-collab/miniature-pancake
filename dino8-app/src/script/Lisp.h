// A small AutoLISP-style Lisp dialect (PARITY_MAP.md's "AutoLISP-equivalent
// command scripting language"). It is a SUBSET of AutoLISP, not Autodesk's
// interpreter: dynamic scoping with (defun f (args / locals) ...), the usual
// special forms and list / string / math functions, (command ...) driving the
// app's command line, (defun c:name () ...) defining a new typed command, dotted
// pairs, entity access (entget / entmod / entdel / entnext / entlast, selection
// sets with ssget "X" filter lists, ssadd / ssdel), typed input (getint, getreal,
// getpoint, getstring, getkword, initget: they read the input typed after the
// expression, there is no blocking prompt) and a vl-* subset. Entity names are
// plain integers (the object ids). It has no dependency on the rest of the app:
// the app plugs in through LispHost.
#pragma once

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace dino8::lisp {

struct Value;
using List = std::vector<Value>;
// A COM-style safearray (vlax-make-safearray): the element type code (the VARTYPE numbers), one (lower, upper) bound pair per dimension (at most 16) and the
// elements in row-major order (the first dimension varies slowest). The array has reference semantics: copies of the value share it.
struct SafeArray {
  long long vt = 0;
  std::vector<std::pair<long long, long long>> bounds;
  std::vector<Value> data;
};
struct Func {
  std::vector<std::string> params;
  std::vector<std::string> locals;
  List body;
};

struct Value {
  enum class T { Nil, True, Int, Real, Str, Sym, List, Subr, Lambda, Error, Vla, File };
  T t = T::Nil;
  long long i = 0;               // integer value, entity name (Vla ent), file descriptor number (File)
  double r = 0;
  std::string s;                 // string text, symbol name (lowercase), subr name, error message (Error), VLA object kind (Vla: ent app doc ms)
  std::shared_ptr<List> l;       // list elements
  std::shared_ptr<Func> f;       // lambda
  std::shared_ptr<SafeArray> sa; // a safearray (T::Vla with s == "safearray")
  bool dotted = false;           // a List of exactly two elements printed and taken apart as a dotted pair (a . b)
  bool pickset = false;          // a List that is a selection set: ssadd / ssdel change it in place
};

class LispError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// Thrown by (vl-exit-with-value v) inside an *error* function: ends the handler and makes the top-level evaluation that raised the error return v.
class LispExit : public LispError {
 public:
  explicit LispExit(Value v) : LispError("exit with value"), value(std::move(v)) {}
  Value value;
};

// One DXF-style group of an entity: (code . value) or, for a point, (code x y z).
struct DxfItem {
  enum class K { Str, Real, Int, Point };
  int code = 0;
  K k = K::Str;
  std::string s;
  double x = 0, y = 0, z = 0;    // Real: x; Point: x y z
  long long i = 0;
};

// What the interpreter needs from the application. Unset members make the
// matching function report "not available" instead of crashing.
struct LispHost {
  // (command "Box" "0,0,0" ...): the pieces, "" meaning Enter. Returns false
  // when the command line failed.
  std::function<bool(const std::vector<std::string>&)> command;
  std::function<void(const std::string&)> print;                 // one finished output line
  std::function<std::optional<long long>()> last_entity;         // (entlast)
  std::function<std::vector<long long>()> all_entities;          // (ssget "X")
  std::function<void(const std::string& cmd_name)> on_define_command;  // (defun c:name ...)
  std::function<bool(const std::string& path, std::string& text)> read_file;  // (load "file.lsp")
  // Entity access (entget / entmod / entdel / entnext). Entity names are the object ids.
  std::function<bool(long long id, std::vector<DxfItem>& out)> ent_get;      // false: no such entity
  std::function<std::string(long long id, const std::vector<DxfItem>& items)> ent_mod;  // "" ok, else the reason it was refused
  std::function<bool(long long id)> ent_del;
  std::function<std::optional<long long>(std::optional<long long> after)> ent_next;  // nullopt after: the first entity
  // The next typed input for getint / getreal / getpoint / getstring / getkword (nullopt: none to give).
  // `prompt` and `kind` (i r d p k s) tell an interactive host what to ask for; it may block until the
  // user answers, and throws LispError("Function cancelled") when the user cancels.
  std::function<std::optional<std::string>(const std::string& prompt, char kind)> next_input;
  // (entmake alist): creates the entity; "" when done, otherwise why nothing was made. The new entity is (entlast).
  std::function<std::string(const std::vector<DxfItem>& items)> ent_make;
  std::function<bool(long long id)> ent_upd;                       // (entupd e): redraw; false: no such entity
  // The entity as polylines in the XY plane (a point is a one-vertex polyline), for windowed (ssget "W" ...).
  std::function<bool(long long id, std::vector<std::vector<std::array<double, 2>>>& out)> ent_outline;
  // System variables: getvar fills `out` (false: unknown name); setvar returns "" or why it was refused.
  std::function<bool(const std::string& name, DxfItem& out)> getvar;
  std::function<std::string(const std::string& name, const DxfItem& value)> setvar;
  // Symbol tables (LAYER, BLOCK): record `index` of `table` as DXF groups and its name (a negative entity name
  // for entget); 1 = found, 0 = past the end, -1 = no such table.
  std::function<int(const std::string& table, int index, std::vector<DxfItem>& out, long long& id)> tbl_at;
  // Curve queries for vlax-curve-*: op is startparam, endparam, pointat t, paramatpoint pt, distatparam t,
  // pointatdist d, paramatdist d, closestpoint pt, isclosed. "" when done, else why not (not a curve, out of range).
  std::function<std::string(long long id, const std::string& op, const std::vector<double>& in, std::vector<double>& out)> curve_op;
  // The default drawing directory: the folder a relative file name of open, vl-file-* and the other file functions is taken from.
  // Unset or "" means the process's current directory.
  std::function<std::string()> drawing_dir;
  // The directories (findfile) searches, in order: the support library and the trusted paths. Unset means none.
  std::function<std::vector<std::string>()> support_dirs;
  // (textscr) / (textpage) call it with true, (graphscr) with false. Unset: the platform has no separate text screen and the calls have no effect.
  std::function<void(bool show_text)> text_screen;
  // The current user coordinate system for (trans): its origin and the directions of its X and Y axes in world coordinates (unit, perpendicular; the Z axis is
  // X cross Y). Unset: the user coordinate system is the world system.
  std::function<bool(std::array<double, 3>& origin, std::array<double, 3>& x_axis, std::array<double, 3>& y_axis)> ucs;
  // (command) and (vl-cmdf) with no arguments: the Esc key, which cancels the active command. Unset: the call is refused as "not available here".
  std::function<void()> cancel_command;
  // (acet-sys-keystate vk): the 16-bit state of the virtual key with that code (1 to 254): bit 15 (0x8000) set while the key is down, bit 0 set while it is
  // toggled on (Caps Lock). Unset: no key is down and none is toggled.
  std::function<int(int virtual_key)> key_state;
};

struct OpenFile;   // one file opened by (open ...), defined in Lisp.cpp

class Interp {
 public:
  Interp();
  ~Interp();   // removes the files (vl-filename-mktemp) named, as the application would on exit
  Interp(const Interp&) = delete;
  Interp& operator=(const Interp&) = delete;
  LispHost host;

  // Evaluates every top-level form in `text`; returns the last value. Throws
  // LispError on a syntax or run-time error (forms before it keep their effects).
  Value EvalText(const std::string& text);
  // Calls the user function `name` (e.g. "c:foo") with no arguments.
  Value CallNamed(const std::string& name);
  bool IsDefined(const std::string& name) const;
  // What the program itself has defined, upper case and sorted (the Express Tool LSP lists these on request): commands are the functions named
  // C:NAME, functions every other defun, variables every other symbol that holds a value. The built-in constant PI is not listed.
  enum class SymbolKind { Command, Function, Variable };
  std::vector<std::string> DefinedSymbols(SymbolKind kind) const;
  // How a value prints at the command line (AutoLISP prin1 style).
  static std::string Format(const Value& v, bool quote_strings);

  // Parsing helpers (also used by `read`).
  static List ParseAll(const std::string& text);
  // "(setq n (getint \"n: \")) 5 7": splits a line that starts with "(" into its leading
  // balanced forms and the typed input that follows them (the queue the get* functions
  // read). A line that does not start with "(" or never balances is all `forms`.
  static void SplitInput(const std::string& text, std::string& forms, std::string& rest);

  Value Eval(const Value& v);
  Value Apply(const Value& fn, List args);
  std::map<std::string, Value>& Globals() { return globals_; }

  // Flushes any partial princ line.
  void FlushOutput();

 private:
  friend struct Builtins;
  Value EvalList(const Value& form);
  Value HandleTopError(const LispError& e);
  Value CallUser(const Func& f, List args);
  Value CallTraced(const std::string& name, const Func& f, List args);   // CallUser, printing the entry and the result when `name` is traced
  void Emit(const std::string& text);

  std::map<std::string, Value> globals_;
  bool in_error_handler_ = false;
  std::map<std::string, int> tbl_next_;   // tblnext position per table
  std::vector<long long> dbmod_stack_;    // DBMOD values saved by acad-push-dbmod, newest last
  long long alloc_segment_ = 100;         // the node segment size set by (alloc n)
  // The interpreter's own key store for vl-registry-* and acet-reg-*: upper-cased key path -> (upper-cased value name -> text); the default value has name "".
  std::map<std::string, std::map<std::string, std::string>> registry_;
  std::map<long long, std::shared_ptr<OpenFile>> files_;   // the open file descriptors (Value::T::File, i = the key)
  long long next_file_ = 1;
  std::map<std::string, std::string> cfg_;   // (setcfg) / (getcfg): the configuration values, key = the upper-cased path
  std::map<std::string, std::vector<std::pair<std::string, Value>>> ldata_;   // vlax-ldata-*: dictionary key -> (key, data) entries in storing order
  std::set<std::string> traced_;          // (trace): the names of the functions being traced
  int trace_depth_ = 0;
  std::vector<std::string> temp_names_;   // every name (vl-filename-mktemp) handed out, deleted when the interpreter ends
  long long temp_counter_ = 0;
  std::string ResolvePath(const std::string& name) const;   // a relative name is taken from host.drawing_dir
  int init_bits_ = 0;             // (initget bits "Keyword ...") applies to the next get* call only
  std::string init_kw_;
  std::string out_buf_;
  int depth_ = 0;
  long long steps_ = 0;
};

}  // namespace dino8::lisp
