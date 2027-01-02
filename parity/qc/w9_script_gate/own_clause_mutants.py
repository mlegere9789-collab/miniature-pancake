#!/usr/bin/env python3
"""own clause-driven mutants of Lisp.cpp: compile one variant at a time against the mini test runner."""
import subprocess, sys, os, json, re
W='/tmp/claude-0/s/182825443961/scratchpad/w/sq9-script'
M='/tmp/claude-0/s/182825443961/scratchpad/mini9'
src=open(W+'/dino8-app/src/script/Lisp.cpp').read()
# (row, name, old, new)
MUT=[
 ("0233","max real flag dropped",'''      for (const Value& v : a) { NeedNum("max", v); real |= v.t == Value::T::Real; if (D(v) > D(m)) m = v; }
      return real ? Real(D(m)) : m;''','''      for (const Value& v : a) { NeedNum("max", v); real |= v.t == Value::T::Real; if (D(v) > D(m)) m = v; }
      return m;'''),
 ("0233","max of nothing is 1",'''    t["max"] = [](Interp&, List& a) {
      if (a.empty()) return Int(0);''','''    t["max"] = [](Interp&, List& a) {
      if (a.empty()) return Int(1);'''),
 ("0233","max real flag only from the first argument",'''      for (const Value& v : a) { NeedNum("max", v); real |= v.t == Value::T::Real; if (D(v) > D(m)) m = v; }''','''      for (const Value& v : a) { NeedNum("max", v); real = real || (&v == &a[0] && v.t == Value::T::Real); if (D(v) > D(m)) m = v; }'''),
 ("0238","min real flag dropped",'''      for (const Value& v : a) { NeedNum("min", v); real |= v.t == Value::T::Real; if (D(v) < D(m)) m = v; }
      return real ? Real(D(m)) : m;''','''      for (const Value& v : a) { NeedNum("min", v); real |= v.t == Value::T::Real; if (D(v) < D(m)) m = v; }
      return m;'''),
 ("0238","min skips the last argument",'''      for (const Value& v : a) { NeedNum("min", v); real |= v.t == Value::T::Real; if (D(v) < D(m)) m = v; }''','''      for (const Value& v : a) { NeedNum("min", v); real |= v.t == Value::T::Real; if (&v != &a.back() && D(v) < D(m)) m = v; }'''),
 ("0140","cos in degrees",'''Real(std::cos(NeedNum("cos", a[0])))''','''Real(std::cos(NeedNum("cos", a[0]) * 3.14159265358979323846 / 180))'''),
 ("0140","cos integer argument gives integer",'''t["cos"] = [](Interp&, List& a) { NeedArgs("cos", a, 1, 1); return Real(std::cos(NeedNum("cos", a[0]))); };''','''t["cos"] = [](Interp&, List& a) { NeedArgs("cos", a, 1, 1); const double r = std::cos(NeedNum("cos", a[0])); return a[0].t == Value::T::Int && r == std::floor(r) ? Int(static_cast<long long>(r)) : Real(r); };'''),
 ("0123","atoi rounds",'''Int(std::atoll(NeedStr("atoi", a[0]).c_str()))''','''Int(std::llround(std::atof(NeedStr("atoi", a[0]).c_str())))'''),
 ("0123","atoi accepts numbers",'''t["atoi"] = [](Interp&, List& a) { NeedArgs("atoi", a, 1, 1); return Int(std::atoll(NeedStr("atoi", a[0]).c_str())); };''','''t["atoi"] = [](Interp&, List& a) { NeedArgs("atoi", a, 1, 1); if (IsNum(a[0])) return Int(static_cast<long long>(D(a[0]))); return Int(std::atoll(NeedStr("atoi", a[0]).c_str())); };'''),
 ("0114","append skips nil arguments in the middle",'''t["append"] = [](Interp&, List& a) { List l; for (const Value& v : a) for (const Value& x : NeedList("append", v)) l.push_back(x); return MakeList(l); };''','''t["append"] = [](Interp&, List& a) { List l; for (size_t k = 0; k < a.size(); ++k) { if (k > 0 && k + 1 < a.size() && IsNil(a[k])) continue; if (k + 1 == a.size() && a.size() > 2 && IsList(a[k]) && a[k].l->size() == 1) continue; for (const Value& x : NeedList("append", a[k])) l.push_back(x); } return MakeList(l); };'''),
 ("0114","append flattens nested lists",'''for (const Value& x : NeedList("append", v)) l.push_back(x); return MakeList(l); };''','''for (const Value& x : NeedList("append", v)) { if (IsList(x) && x.l->size() == 1 && !x.dotted) l.push_back((*x.l)[0]); else l.push_back(x); } return MakeList(l); };'''),
 ("0120","assoc matches the second element too",'''if (IsList(e) && !e.l->empty() && Equal(a[0], (*e.l)[0])) return e;''','''if (IsList(e) && !e.l->empty() && (Equal(a[0], (*e.l)[0]) || (e.l->size() > 1 && !e.dotted && Equal(a[0], (*e.l)[1])))) return e;'''),
 ("0120","assoc returns the last match",'''      for (const Value& e : NeedList("assoc", a[1])) if (IsList(e) && !e.l->empty() && Equal(a[0], (*e.l)[0])) return e;
      return Nil();''','''      Value hit = Nil();
      for (const Value& e : NeedList("assoc", a[1])) if (IsList(e) && !e.l->empty() && Equal(a[0], (*e.l)[0])) hit = e;
      return hit;'''),
 ("0164","equal strings case-insensitive",'''    case Value::T::Str: case Value::T::Sym: case Value::T::Subr: return a.s == b.s;''','''    case Value::T::Str: case Value::T::Sym: case Value::T::Subr: return Lower(a.s) == Lower(b.s);'''),
 ("0164","equal fuzz ignored for lists",'''      for (size_t k = 0; k < a.l->size(); ++k) if (!Equal((*a.l)[k], (*b.l)[k], fuzz)) return false;''','''      for (size_t k = 0; k < a.l->size(); ++k) if (!Equal((*a.l)[k], (*b.l)[k], 0)) return false;'''),
 ("0164","equal ignores list length",'''      if (a.dotted != b.dotted || a.l->size() != b.l->size()) return false;''','''      if (a.dotted != b.dotted || a.l->size() > b.l->size()) return false;'''),
 ("0251","prin1 to file adds a newline",'''        std::fwrite(text.data(), 1, text.size(), f.fp);
      } else {
        in.Emit(text);''','''        std::fwrite(text.data(), 1, text.size(), f.fp); std::fputc('\\n', f.fp);
      } else {
        in.Emit(text);'''),
 ("0251","prin1 prints princ form",'''const std::string text = Interp::Format(a[0], true);
      if (a.size() == 2) {''','''const std::string text = Interp::Format(a[0], false);
      if (a.size() == 2) {'''),
 ("0251","prin1 returns the text not the value",'''        in.Emit(text);
      }
      return a[0];''','''        in.Emit(text);
        return Str(text);
      }
      return a[0];'''),
 ("0537","collate matchCase inverted",'''const bool match_case = a.size() == 3 && !IsNil(a[2]);''','''const bool match_case = a.size() == 3 && IsNil(a[2]);'''),
 ("0537","collate folds to upper case (order of [ \\ ] ^ _ against letters)",'''match_case ? a[0].s : Lower(a[0].s), y = match_case ? a[1].s : Lower(a[1].s);''','''match_case ? a[0].s : Upper(a[0].s), y = match_case ? a[1].s : Upper(a[1].s);'''),
 ("0537","collate reports length order first",'''const int c = x.compare(y);''','''const int c = x.size() != y.size() ? (x.size() < y.size() ? -1 : 1) : x.compare(y);'''),
 ("0182","getenv lower-cases the value",'''return v ? Str(v) : Nil();
    };
    // (vl-filename-mktemp''','''return v ? Str(Lower(v)) : Nil();
    };
    // (vl-filename-mktemp'''),
 ("0182","getenv returns empty string for unset",'''return v ? Str(v) : Nil();
    };
    // (vl-filename-mktemp''','''return v ? Str(v) : Str("");
    };
    // (vl-filename-mktemp'''),
 ("0333","mktemp prefers TEMP over TMP",'''else if (const char* e = std::getenv("TMP"); e && *e) dir = e;
      else if (const char* e2 = std::getenv("TEMP"); e2 && *e2) dir = e2;''','''else if (const char* e = std::getenv("TEMP"); e && *e) dir = e;
      else if (const char* e2 = std::getenv("TMP"); e2 && *e2) dir = e2;'''),
 ("0333","mktemp pattern directory beats the directory argument",'''      if (std::optional<std::string> d = opt(1)) dir = *d;
      else if (LastSep(pattern) != std::string::npos) dir = pattern.substr(0, LastSep(pattern));''','''      if (LastSep(pattern) != std::string::npos) dir = pattern.substr(0, LastSep(pattern));
      else if (std::optional<std::string> d = opt(1)) dir = *d;'''),
 ("0333","mktemp ignores the pattern extension",'''      const std::string ext = opt(2).value_or(pat_ext);''','''      const std::string ext = opt(2).value_or("");'''),
 ("0333","mktemp names are not deleted",'''  for (const std::string& n : temp_names_) { std::error_code ec; std::filesystem::remove(n, ec); }''','''  for (const std::string& n : temp_names_) { std::error_code ec; (void)n; (void)ec; }'''),
 ("0170","findfile searches the last directory first",'''        for (const std::string& d : in.host.support_dirs()) {
          const fs::path p = fs::path(d) / name;''','''        std::vector<std::string> dirs = in.host.support_dirs(); std::reverse(dirs.begin(), dirs.end());
        for (const std::string& d : dirs) {
          const fs::path p = fs::path(d) / name;'''),
 ("0170","findfile with a path prefix also searches the directories",'''        const fs::path p = in.ResolvePath(name);
        return fs::exists(p, ec) ? full(p) : Nil();''','''        const fs::path p = in.ResolvePath(name);
        if (fs::exists(p, ec)) return full(p);
        if (in.host.support_dirs) for (const std::string& d : in.host.support_dirs()) { const fs::path q = fs::path(d) / name; if (fs::exists(q, ec)) return full(q); }
        return Nil();'''),
 ("0170","findfile returns the name as given",'''auto full = [](const fs::path& p) { std::error_code e; return Str(fs::absolute(p, e).lexically_normal().string()); };''','''auto full = [](const fs::path& p) { return Str(p.string()); };'''),
 ("0040","load onfailure returns nil",'''        if (a.size() == 2) return a[1];   // (load "f" onfailure)''','''        if (a.size() == 2) return Nil();   // (load "f" onfailure)'''),
 ("0040","load swallows errors without onfailure",'''      return in.EvalText(text);
    };
    // the drawing''','''      try { return in.EvalText(text); } catch (const LispError&) { return Nil(); }
    };
    // the drawing'''),
 ("0108","alert returns the message",'''in.Emit(NeedStr("alert", a[0]) + "\\n"); return Nil(); };''','''in.Emit(NeedStr("alert", a[0]) + "\\n"); return a[0]; };'''),
 ("0108","alert truncates to 255 characters",'''in.Emit(NeedStr("alert", a[0]) + "\\n"); return Nil(); };''','''in.Emit(NeedStr("alert", a[0]).substr(0, 255) + "\\n"); return Nil(); };'''),
 ("0084","handler gets an upper-cased message",'''  Apply(fn, {Str(e.what())});''','''  Apply(fn, {Str(Upper(e.what()))});'''),
 ("0084","handler called twice",'''  Apply(fn, {Str(e.what())});''','''  Apply(fn, {Str(e.what())}); Apply(fn, {Str(e.what())});'''),
 ("0374","wcmatch # accepts letters",'''      if (!std::isdigit(ch)) return false;''','''      if (!std::isalnum(ch)) return false;'''),
 ("0374","wcmatch case-insensitive",'''    } else if (p[pi] != s[si]) {
      return false;''','''    } else if (std::tolower(static_cast<unsigned char>(p[pi])) != std::tolower(static_cast<unsigned char>(s[si]))) {
      return false;'''),
 ("0374","wcmatch bracket range exclusive",'''if (ch >= static_cast<unsigned char>(p[k]) && ch <= static_cast<unsigned char>(p[k + 2])) hit = true;''','''if (ch >= static_cast<unsigned char>(p[k]) && ch < static_cast<unsigned char>(p[k + 2])) hit = true;'''),
 ("0374","wcmatch tilde not first-only (negates every alternative after)",'''    if (!alt.empty() && alt[0] == '~') { neg = true; alt.erase(0, 1); }''','''    if (!alt.empty() && alt[0] == '~') { neg = true; alt.erase(0, 1); } else if (from > 0) { neg = false; }'''),
 ("0332","extension from the first dot",'''    const size_t dot = s.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return Nil();
    return Str(FileCase(s.substr(dot)));''','''    const size_t dot = s.find_first_of('.');
    if (dot == std::string::npos || dot == 0) return Nil();
    return Str(FileCase(s.substr(dot)));'''),
 ("0332","extension looks in the whole path",'''    const size_t sep = LastSep(s);
    if (sep != std::string::npos) s.erase(0, sep + 1);
    const size_t dot = s.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return Nil();
    return Str(FileCase(s.substr(dot)));''','''    const size_t dot = s.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return Nil();
    return Str(FileCase(s.substr(dot)));'''),
 ("0330","base removes only a directory",'''    if (dot != std::string::npos && dot > 0) s.erase(dot);
    return Str(FileCase(s));''','''    return Str(FileCase(s));'''),
 ("0330","base from the first dot",'''    const size_t dot = s.find_last_of('.');
    if (dot != std::string::npos && dot > 0) s.erase(dot);''','''    const size_t dot = s.find_first_of('.');
    if (dot != std::string::npos && dot > 0) s.erase(dot);'''),
 ("0276","sin in degrees",'''Real(std::sin(NeedNum("sin", a[0])))''','''Real(std::sin(NeedNum("sin", a[0]) * 3.14159265358979323846 / 180))'''),
 ("0121","atan2 arguments swapped",'''Real(std::atan2(NeedNum("atan", a[0]), NeedNum("atan", a[1])))''','''Real(std::atan2(NeedNum("atan", a[1]), NeedNum("atan", a[0])))'''),
 ("0121","atan two args uses atan of the quotient (quadrants lost)",'''Real(std::atan2(NeedNum("atan", a[0]), NeedNum("atan", a[1])))''','''Real(NeedNum("atan", a[1]) == 0 ? std::atan2(NeedNum("atan", a[0]), 0.0) : std::atan(NeedNum("atan", a[0]) / NeedNum("atan", a[1])))'''),
 ("0167","exp is exp2",'''Real(std::exp(NeedNum("exp", a[0])))''','''Real(std::exp2(NeedNum("exp", a[0])))'''),
 ("0228","log is log10",'''return Real(std::log(x)); };''','''return Real(std::log10(x)); };'''),
 ("0228","log of zero allowed",'''if (x <= 0) Fail("function undefined for argument"); return Real(std::log(x)); };''','''if (x < 0) Fail("function undefined for argument"); return Real(std::log(x)); };'''),
 ("0278","sqrt of negative allowed",'''if (x < 0) Fail("function undefined for argument"); return Real(std::sqrt(x)); };''','''return Real(std::sqrt(std::fabs(x))); };'''),
 ("0206","itoa accepts reals",'''if (a[0].t != Value::T::Int) Fail("bad argument type: fixnump in itoa"); return Str(std::to_string(a[0].i)); };''','''if (a[0].t == Value::T::Real) return Str(std::to_string(static_cast<long long>(a[0].r))); if (a[0].t != Value::T::Int) Fail("bad argument type: fixnump in itoa"); return Str(std::to_string(a[0].i)); };'''),
 ("0122","atof returns integer for whole numbers",'''t["atof"] = [](Interp&, List& a) { NeedArgs("atof", a, 1, 1); return Real(std::atof(NeedStr("atof", a[0]).c_str())); };''','''t["atof"] = [](Interp&, List& a) { NeedArgs("atof", a, 1, 1); const double r = std::atof(NeedStr("atof", a[0]).c_str()); return r == std::floor(r) ? Int(static_cast<long long>(r)) : Real(r); };'''),
 ("0289","strcat skips empty strings' neighbour",'''t["strcat"] = [](Interp&, List& a) { std::string s; for (const Value& v : a) s += NeedStr("strcat", v); return Str(s); };''','''t["strcat"] = [](Interp&, List& a) { std::string s; for (const Value& v : a) s += NeedStr("strcat", v); if (a.size() > 3) s.pop_back(); return Str(s); };'''),
 ("0288","strcase default lower",'''return Str(a.size() == 2 && Truthy(a[1]) ? Lower(NeedStr("strcase", a[0])) : Upper(NeedStr("strcase", a[0])));''','''return Str(a.size() == 2 ? Lower(NeedStr("strcase", a[0])) : Upper(NeedStr("strcase", a[0])));'''),
 ("0292","substr zero based",'''const size_t st = static_cast<size_t>(a[1].i) - 1;
      if (st >= s.size()) return Str("");''','''const size_t st = static_cast<size_t>(a[1].i);
      if (st >= s.size()) return Str("");'''),
 ("0292","substr length counts to the end index",'''return Str(s.substr(st, len));''','''return Str(len == std::string::npos ? s.substr(st) : s.substr(st, len > 0 ? len - 1 : 0));'''),
 ("0265","reverse not reversed for nested",'''List l = NeedList("reverse", a[0]); std::reverse(l.begin(), l.end()); return MakeList(l); };''','''List l = NeedList("reverse", a[0]); std::reverse(l.begin(), l.end()); for (Value& v : l) if (IsList(v) && !v.dotted) { List in2 = *v.l; std::reverse(in2.begin(), in2.end()); v = MakeList(in2); } return MakeList(l); };'''),
 ("0244","nth one-based",'''return static_cast<size_t>(a[0].i) < l.size() ? l[static_cast<size_t>(a[0].i)] : Nil();''','''return static_cast<size_t>(a[0].i) <= l.size() && a[0].i > 0 ? l[static_cast<size_t>(a[0].i) - 1] : (a[0].i == 0 && !l.empty() ? l[0] : Nil());'''),
 ("0208","last returns the first",'''return l.empty() ? Nil() : l.back(); };''','''return l.empty() ? Nil() : l.front(); };'''),
 ("0235","member returns the element",'''if (Equal(a[0], l[k])) return MakeList(List(l.begin() + static_cast<long>(k), l.end()));''','''if (Equal(a[0], l[k])) return l[k];'''),
 ("0235","member returns the last match",'''      for (size_t k = 0; k < l.size(); ++k) if (Equal(a[0], l[k])) return MakeList(List(l.begin() + static_cast<long>(k), l.end()));
      return Nil();''','''      for (size_t k = l.size(); k-- > 0;) if (Equal(a[0], l[k])) return MakeList(List(l.begin() + static_cast<long>(k), l.end()));
      return Nil();'''),
 ("0291","subst only the first",'''      for (Value& v : l) if (Equal(v, a[1])) v = a[0];''','''      for (Value& v : l) if (Equal(v, a[1])) { v = a[0]; break; }'''),
 ("0140","cos is sin",'''Real(std::cos(NeedNum("cos", a[0])))''','''Real(std::sin(NeedNum("cos", a[0])))'''),
 ("0140","cos accepts two arguments",'''NeedArgs("cos", a, 1, 1)''','''NeedArgs("cos", a, 1, 2)'''),
 ("0140","cos treats a non-number as zero",'''Real(std::cos(NeedNum("cos", a[0])))''','''Real(std::cos(IsNum(a[0]) ? D(a[0]) : 0.0))'''),
 ("0276","sin is cos",'''Real(std::sin(NeedNum("sin", a[0])))''','''Real(std::cos(NeedNum("sin", a[0])))'''),
 ("0276","sin accepts two arguments",'''NeedArgs("sin", a, 1, 1)''','''NeedArgs("sin", a, 1, 2)'''),
 ("0276","sin treats a non-number as zero",'''Real(std::sin(NeedNum("sin", a[0])))''','''Real(std::sin(IsNum(a[0]) ? D(a[0]) : 0.0))'''),
 ("0121","atan allows three arguments",'''NeedArgs("atan", a, 1, 2);''','''NeedArgs("atan", a, 1, 3);'''),
 ("0121","atan truncates the single argument",'''Real(std::atan(NeedNum("atan", a[0])))''','''Real(std::atan(std::floor(NeedNum("atan", a[0]))))'''),
 ("0121","atan with a zero divisor gives zero",'''Real(std::atan2(NeedNum("atan", a[0]), NeedNum("atan", a[1])))''','''Real(NeedNum("atan", a[1]) == 0 ? 0.0 : std::atan2(NeedNum("atan", a[0]), NeedNum("atan", a[1])))'''),
 ("0167","exp truncates the argument",'''Real(std::exp(NeedNum("exp", a[0])))''','''Real(std::exp(std::floor(NeedNum("exp", a[0]))))'''),
 ("0167","exp gives integer for zero",'''return Real(std::exp(NeedNum("exp", a[0]))); };''','''if (a[0].t == Value::T::Int && a[0].i == 0) return Int(1); return Real(std::exp(NeedNum("exp", a[0]))); };'''),
 ("0167","exp accepts no argument",'''NeedArgs("exp", a, 1, 1)''','''NeedArgs("exp", a, 0, 1)'''),
 ("0228","log is log1p",'''return Real(std::log(x)); };''','''return Real(std::log1p(x)); };'''),
 ("0228","log of integer truncated",'''return Real(std::log(x)); };''','''return Real(std::log(std::floor(x))); };'''),
 ("0278","sqrt is cbrt",'''return Real(std::sqrt(x)); };''','''return Real(std::cbrt(x)); };'''),
 ("0278","sqrt of integer square gives integer",'''return Real(std::sqrt(x)); };''','''if (a[0].t == Value::T::Int && std::sqrt(x) == std::floor(std::sqrt(x))) return Int(static_cast<long long>(std::sqrt(x))); return Real(std::sqrt(x)); };'''),
 ("0123","atoi drops the sign",'''Int(std::atoll(NeedStr("atoi", a[0]).c_str()))''','''Int(std::llabs(std::atoll(NeedStr("atoi", a[0]).c_str())))'''),
 ("0123","atoi of non-numeric text is 1",'''Int(std::atoll(NeedStr("atoi", a[0]).c_str()))''','''Int(NeedStr("atoi", a[0]).empty() || !(std::isdigit(static_cast<unsigned char>(NeedStr("atoi", a[0])[0])) || NeedStr("atoi", a[0])[0] == '-' ) ? 1 : std::atoll(NeedStr("atoi", a[0]).c_str()))'''),
 ("0122","atof truncates the fraction",'''Real(std::atof(NeedStr("atof", a[0]).c_str()))''','''Real(static_cast<double>(std::atoll(NeedStr("atof", a[0]).c_str())))'''),
 ("0122","atof drops the sign",'''Real(std::atof(NeedStr("atof", a[0]).c_str()))''','''Real(std::fabs(std::atof(NeedStr("atof", a[0]).c_str())))'''),
 ("0206","itoa drops the sign",'''return Str(std::to_string(a[0].i)); };''','''return Str(std::to_string(std::llabs(a[0].i))); };'''),
 ("0206","itoa pads to two digits",'''return Str(std::to_string(a[0].i)); };''','''return Str(a[0].i >= 0 && a[0].i < 10 ? "0" + std::to_string(a[0].i) : std::to_string(a[0].i)); };'''),
 ("0114","append accepts atoms as one-element lists",'''for (const Value& x : NeedList("append", v)) l.push_back(x); return MakeList(l); };''','''for (const Value& x : (IsList(v) || IsNil(v)) ? Items(v) : List{v}) l.push_back(x); return MakeList(l); };'''),
 ("0114","append of nothing gives an empty non-nil list",'''t["append"] = [](Interp&, List& a) { List l;''','''t["append"] = [](Interp&, List& a) { if (a.empty()) return MakeList(List{Int(0)}); List l;'''),
 ("0289","strcat accepts numbers",'''s += NeedStr("strcat", v); return Str(s); };''','''s += IsNum(v) ? Interp::Format(v, false) : NeedStr("strcat", v); return Str(s); };'''),
 ("0289","strcat reverses",'''s += NeedStr("strcat", v); return Str(s); };''','''s = NeedStr("strcat", v) + s; return Str(s); };'''),
 ("0288","strcase never lowers",'''Truthy(a[1]) ? Lower(NeedStr("strcase", a[0]))''','''false ? Lower(NeedStr("strcase", a[0]))'''),
 ("0288","strcase lowers for nil too",'''return Str(a.size() == 2 && Truthy(a[1]) ? Lower''','''return Str(a.size() == 2 ? Lower'''),
 ("0292","substr accepts start 0",'''a[1].i < 1) Fail("bad argument type: start''','''a[1].i < 0) Fail("bad argument type: start'''),
 ("0292","substr accepts negative length",'''if (a[2].t != Value::T::Int || a[2].i < 0) Fail("bad argument type: length in substr")''','''if (a[2].t != Value::T::Int) Fail("bad argument type: length in substr")'''),
 ("0292","substr length ignored",'''return Str(s.substr(st, len));''','''return Str(s.substr(st));'''),
 ("0265","reverse is identity",'''std::reverse(l.begin(), l.end()); return MakeList(l); };''','''return MakeList(l); };'''),
 ("0265","reverse drops the last element",'''std::reverse(l.begin(), l.end()); return MakeList(l); };''','''std::reverse(l.begin(), l.end()); if (l.size() > 3) l.pop_back(); return MakeList(l); };'''),
 ("0244","nth beyond gives the last",'''l[static_cast<size_t>(a[0].i)] : Nil();''','''l[static_cast<size_t>(a[0].i)] : (l.empty() ? Nil() : l.back());'''),
 ("0244","nth accepts a real index",'''if (a[0].t != Value::T::Int || a[0].i < 0) Fail("bad argument type: wholenump");''','''if (a[0].t == Value::T::Real) a[0] = Int(static_cast<long long>(a[0].r)); if (a[0].t != Value::T::Int || a[0].i < 0) Fail("bad argument type: wholenump");'''),
 ("0208","last gives the tail list",'''return l.empty() ? Nil() : l.back(); };''','''return l.empty() ? Nil() : MakeList(List{l.back()}); };'''),
 ("0235","member with fuzz",'''if (Equal(a[0], l[k])) return MakeList(List(l.begin()''','''if (Equal(a[0], l[k], 1.0)) return MakeList(List(l.begin()'''),
 ("0235","member tail drops its first element",'''return MakeList(List(l.begin() + static_cast<long>(k), l.end()));''','''return MakeList(List(l.begin() + static_cast<long>(k) + (k + 1 < l.size() ? 1 : 0), l.end()));'''),
 ("0291","subst swapped roles",'''if (Equal(v, a[1])) v = a[0];''','''if (Equal(v, a[0])) v = a[1];'''),
 ("0291","subst with fuzz",'''if (Equal(v, a[1])) v = a[0];''','''if (Equal(v, a[1], 1.0)) v = a[0];'''),
 ("0120","assoc with fuzz",'''Equal(a[0], (*e.l)[0])) return e;
      return Nil();''','''Equal(a[0], (*e.l)[0], 1.0)) return e;
      return Nil();'''),
 ("0120","assoc returns only the value part",'''if (IsList(e) && !e.l->empty() && Equal(a[0], (*e.l)[0])) return e;
      return Nil();''','''if (IsList(e) && !e.l->empty() && Equal(a[0], (*e.l)[0])) return e.l->size() > 1 ? (*e.l)[1] : e;
      return Nil();'''),
 ("0164","equal default fuzz",'''a.size() == 3 ? NeedNum("equal", a[2]) : 0''','''a.size() == 3 ? NeedNum("equal", a[2]) : 1e-3'''),
 ("0164","equal ignores the fuzz argument",'''a.size() == 3 ? NeedNum("equal", a[2]) : 0''','''a.size() == 3 ? (NeedNum("equal", a[2]), 0.0) : 0'''),
 ("0164","equal of nil and empty string",'''    case Value::T::Nil: case Value::T::True: return true;''','''    case Value::T::Nil: case Value::T::True: return true;
    case Value::T::Error: return true;'''),
 ("0244","nth index plus one",'''return static_cast<size_t>(a[0].i) < l.size() ? l[static_cast<size_t>(a[0].i)] : Nil();''','''return static_cast<size_t>(a[0].i) + 1 < l.size() ? l[static_cast<size_t>(a[0].i) + 1] : Nil();'''),
 ("0244","nth boundary inclusive",'''return static_cast<size_t>(a[0].i) < l.size() ? l[static_cast<size_t>(a[0].i)] : Nil();''','''return static_cast<size_t>(a[0].i) <= l.size() ? (static_cast<size_t>(a[0].i) == l.size() ? l.back() : l[static_cast<size_t>(a[0].i)]) : Nil();'''),
 ("0208","last of single element is nil",'''return l.empty() ? Nil() : l.back(); };''','''return l.size() < 2 ? Nil() : l.back(); };'''),
 ("0208","last returns second to last",'''return l.empty() ? Nil() : l.back(); };''','''return l.empty() ? Nil() : (l.size() > 2 ? l[l.size() - 2] : l.back()); };'''),
 ("0208","last accepts atoms",'''const List& l = NeedList("last", a[0]); return''','''if (!IsList(a[0]) && !IsNil(a[0])) return a[0]; const List& l = NeedList("last", a[0]); return'''),
 ("0235","member skips the first element",'''for (size_t k = 0; k < l.size(); ++k) if (Equal(a[0], l[k])) return MakeList''','''for (size_t k = 1; k < l.size(); ++k) if (Equal(a[0], l[k])) return MakeList'''),
 ("0235","member never matches the last element",'''for (size_t k = 0; k < l.size(); ++k) if (Equal(a[0], l[k])) return MakeList''','''for (size_t k = 0; k + 1 < l.size(); ++k) if (Equal(a[0], l[k])) return MakeList'''),
 ("0291","subst copy leaves the first occurrence",'''for (Value& v : l) if (Equal(v, a[1])) v = a[0];''','''bool skip = true; for (Value& v : l) if (Equal(v, a[1])) { if (skip && l.size() > 3) { skip = false; continue; } v = a[0]; }'''),
 ("0291","subst substitutes the new item for every element",'''for (Value& v : l) if (Equal(v, a[1])) v = a[0];''','''for (Value& v : l) if (Equal(v, a[1]) || IsNil(a[1])) v = a[0];'''),
 ("0291","subst of absent item changes the list",'''return MakeList(l);
    };
    t["entmake"]''','''if (l.size() > 0) l.pop_back(); return MakeList(l);
    };
    t["entmake"]'''),
]
only=sys.argv[1:] 
res=[]
TAG=os.environ.get('TAG','')
os.makedirs(M+'/mut'+TAG,exist_ok=True)
OB='/tmp/claude-0/s/182825443961/scratchpad/mini9b'
objs=[f for f in os.listdir(OB) if f.endswith('.o') and f!='Lisp.o']
for i,(row,name,old,new) in enumerate(MUT):
    if only and row not in only: continue
    if src.count(old)!=1:
        res.append({'row':row,'name':name,'status':'BAD-PATTERN','count':src.count(old)}); print(row,name,'BAD-PATTERN',src.count(old)); continue
    mt=src.replace(old,new)
    if 'handled_once_' in new:
        mt=mt.replace('bool in_error_handler_','bool in_error_handler_')   # handled below
    open(M+'/mut'+TAG+'/Lisp_mut.cpp','w').write(mt)
    FL=['-O1','-std=gnu++17','-DDINO8_TEST_HAS_APP_DRAFTING=1','-I'+W+'/dino8-app/src']
    c=subprocess.run(['nice','g++']+FL+['-c',M+'/mut'+TAG+'/Lisp_mut.cpp','-o',M+'/mut'+TAG+'/Lisp_mut.o'],capture_output=True,text=True)
    if c.returncode: res.append({'row':row,'name':name,'status':'COMPILE-FAIL'}); print(row,name,'COMPILE-FAIL'); continue
    l=subprocess.run(['g++']+[OB+'/'+o for o in objs]+[M+'/mut'+TAG+'/Lisp_mut.o','-o',M+'/mut'+TAG+'/mini_mut'],capture_output=True,text=True)
    if l.returncode: res.append({'row':row,'name':name,'status':'LINK-FAIL'}); print(row,name,'LINK-FAIL'); continue
    env=dict(os.environ,DINO8_TEST_FILTER='Sq9')
    r=subprocess.run([M+'/mut'+TAG+'/mini_mut'],capture_output=True,text=True,env=env,timeout=300)
    failed=sorted(set(re.findall(r'FAILED: (LISP-\d+)',r.stderr)))
    killed = r.returncode!=0
    res.append({'row':row,'name':name,'status':'killed' if killed else 'SURVIVED','failed_rows':failed})
    print(row,name,'killed' if killed else 'SURVIVED',failed,flush=True)
json.dump(res,open(M+'/mutants_out'+TAG+'.json','w'),indent=1)
