#!/usr/bin/env python3
"""Portability lint, standard-header completeness and compile check for added/changed C++ files.

Used by presubmit.py. Standard library only. Each finding is (level, path, line, message) with level FAIL or WARN.
"""
import os
import re
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from xo_common import git, run, strip_cpp  # noqa: E402

CPP_EXT = (".cpp", ".cc", ".cxx", ".h", ".hpp", ".hh", ".inl")

# ---- banned tokens ---------------------------------------------------------------------------------------
INT128_RE = re.compile(r"__u?int128\b|\b__int128_t\b|\b__uint128_t\b")
CHARS_RE = re.compile(r"\bto_chars\b|\bfrom_chars\b")
BAD_NAMES = ("near", "far", "small", "min", "max", "interface")
NOT_TYPES = {"return", "else", "case", "throw", "new", "delete", "sizeof", "typeof", "goto", "do", "co_return",
             "co_yield", "using", "namespace", "typedef", "public", "private", "protected", "if", "while", "for",
             "switch", "and", "or", "not", "operator", "template", "typename", "class", "struct", "enum", "union"}
# <type-ish word(s)> [&*]* <bad name> followed by a declarator end
DECL_RE = re.compile(r"(?P<ty>[A-Za-z_][\w:<>]*)(?P<pp>(?:\s*[&*]+\s*|\s+))(?P<nm>%s)\s*(?P<end>[,;=)\[{(]|$)" %
                     "|".join(BAD_NAMES))
BARE_RE = re.compile(r"(?<![\w.:>])(%s)\b(?!\s*\()" % "|".join(BAD_NAMES))

# ---- std facility -> acceptable headers ------------------------------------------------------------------
def _m(headers, names):
    return {n: tuple(headers.split()) for n in names.split()}

STD = {}
STD.update(_m("string", "string basic_string to_string stoi stol stoll stoul stoull stod stof stold getline char_traits"))
STD.update(_m("vector", "vector"))
STD.update(_m("map", "map multimap"))
STD.update(_m("unordered_map", "unordered_map unordered_multimap"))
STD.update(_m("set", "set multiset"))
STD.update(_m("unordered_set", "unordered_set unordered_multiset"))
STD.update(_m("array", "array"))
STD.update(_m("algorithm", "sort stable_sort find find_if find_if_not count count_if reverse unique lower_bound upper_bound "
                           "binary_search equal_range any_of all_of none_of for_each transform copy copy_if fill fill_n "
                           "remove remove_if replace rotate shuffle partial_sort nth_element max_element min_element "
                           "minmax_element is_sorted clamp lexicographical_compare mismatch permutation next_permutation "
                           "prev_permutation is_permutation set_union set_intersection set_difference merge inplace_merge "
                           "adjacent_find search generate"))
STD.update({"min": ("algorithm",), "max": ("algorithm",), "minmax": ("algorithm",),
            "swap": ("utility", "algorithm"), "move": ("utility", "algorithm"), "equal": ("algorithm",)})
STD.update(_m("cmath", "sqrt fabs pow sin cos tan asin acos atan atan2 sinh cosh tanh exp exp2 expm1 log log2 log10 log1p floor "
                       "ceil round trunc fmod hypot cbrt isnan isinf isfinite isnormal signbit copysign nextafter ldexp frexp "
                       "modf lround llround lrint llrint nearbyint rint remainder fma fmin fmax erf erfc tgamma lgamma "
                       "scalbn ilogb logb"))
STD["abs"] = ("cmath", "cstdlib")
STD.update(_m("cstdint", "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t intptr_t uintptr_t intmax_t "
                         "uintmax_t int_fast8_t int_fast16_t int_fast32_t int_fast64_t uint_fast8_t uint_fast16_t "
                         "uint_fast32_t uint_fast64_t int_least8_t int_least16_t int_least32_t int_least64_t"))
STD["size_t"] = ("cstddef", "cstdio", "cstdlib", "cstring", "ctime", "cwchar", "string", "vector", "array", "map", "set",
                 "utility", "memory", "algorithm", "unordered_map", "unordered_set", "string_view", "iterator")
STD.update(_m("cstddef", "ptrdiff_t nullptr_t max_align_t byte"))
STD.update(_m("cstring", "memcpy memmove memset memcmp memchr strlen strcmp strncmp strcpy strncpy strcat strchr strrchr strstr"))
STD.update(_m("cstdio", "snprintf printf fprintf sprintf sscanf fopen fclose fread fwrite fputs fputc fgets fflush puts remove_file"))
STD["FILE"] = ("cstdio",)
STD.update(_m("cstdlib", "strtod strtol strtoll strtoul strtoull strtof strtold atoi atof atol exit abort malloc free calloc "
                         "realloc getenv qsort bsearch rand srand div ldiv"))
STD.update(_m("cctype", "isdigit isalpha isalnum isspace isupper islower isxdigit ispunct isprint tolower toupper"))
STD.update(_m("numeric", "accumulate iota gcd lcm partial_sum inner_product adjacent_difference reduce transform_reduce "
                         "exclusive_scan inclusive_scan midpoint"))
STD.update(_m("functional", "function less greater less_equal greater_equal equal_to not_equal_to hash bind ref cref "
                            "reference_wrapper plus minus multiplies divides negate logical_and logical_or logical_not "
                            "bit_and bit_or bit_xor identity"))
STD.update(_m("memory", "unique_ptr shared_ptr weak_ptr make_unique make_shared allocator addressof unique_ptr "
                        "enable_shared_from_this static_pointer_cast dynamic_pointer_cast uninitialized_copy"))
STD.update(_m("utility", "pair make_pair forward exchange declval integer_sequence index_sequence make_index_sequence in_place "
                         "as_const piecewise_construct"))
STD.update(_m("tuple", "tuple make_tuple tie forward_as_tuple tuple_cat tuple_size tuple_element apply"))
STD.update(_m("limits", "numeric_limits"))
STD.update(_m("sstream", "ostringstream istringstream stringstream stringbuf"))
STD.update(_m("iostream", "cout cerr cin clog"))
STD.update(_m("fstream", "ifstream ofstream fstream"))
STD.update(_m("iomanip", "setprecision setw setfill setbase quoted"))
STD.update(_m("ios", "ios_base fixed scientific hex dec boolalpha"))
STD.update(_m("ostream", "ostream endl flush"))
STD["istream"] = ("istream", "iostream", "sstream", "fstream")
STD.update(_m("optional", "optional nullopt make_optional nullopt_t bad_optional_access"))
STD.update(_m("variant", "variant visit get_if holds_alternative monostate"))
STD.update(_m("string_view", "string_view"))
STD.update(_m("chrono", "chrono"))
STD.update(_m("random", "mt19937 mt19937_64 random_device uniform_real_distribution uniform_int_distribution "
                        "normal_distribution bernoulli_distribution default_random_engine minstd_rand"))
STD.update(_m("complex", "complex"))
STD.update(_m("deque", "deque"))
STD.update(_m("list", "list"))
STD.update(_m("forward_list", "forward_list"))
STD.update(_m("queue", "queue priority_queue"))
STD.update(_m("stack", "stack"))
STD.update(_m("bitset", "bitset"))
STD.update(_m("initializer_list", "initializer_list"))
STD.update(_m("type_traits", "is_same is_same_v enable_if enable_if_t decay decay_t conditional conditional_t is_integral "
                             "is_floating_point is_arithmetic remove_reference remove_reference_t remove_cv remove_const "
                             "is_base_of is_convertible integral_constant true_type false_type underlying_type "
                             "is_trivially_copyable void_t make_unsigned make_signed is_pointer is_enum common_type "
                             "invoke_result is_invocable is_unsigned is_signed"))
STD.update(_m("iterator", "back_inserter front_inserter inserter distance advance next prev iterator_traits "
                          "reverse_iterator make_move_iterator istream_iterator ostream_iterator"))
STD["begin"] = ("iterator", "vector", "string", "array", "map", "set", "list", "deque", "unordered_map", "unordered_set")
STD["end"] = STD["begin"]
STD.update(_m("atomic", "atomic atomic_bool atomic_int memory_order"))
STD.update(_m("mutex", "mutex lock_guard unique_lock recursive_mutex scoped_lock once_flag call_once"))
STD.update(_m("thread", "thread this_thread"))
STD.update(_m("climits", "numeric_limits_dummy"))
STD.update(_m("stdexcept", "runtime_error logic_error invalid_argument out_of_range domain_error length_error range_error "
                           "overflow_error underflow_error"))
STD.update(_m("exception", "exception current_exception rethrow_exception exception_ptr terminate"))
STD.update(_m("new", "bad_alloc nothrow"))
STD.update(_m("charconv", "to_chars from_chars"))
STD.update(_m("regex", "regex smatch regex_match regex_search regex_replace sregex_iterator"))
STD.update(_m("filesystem", "filesystem"))
STD.update(_m("cinttypes", "PRId64 PRIu64"))
STD.update(_m("cstdarg", "va_list"))
STD.update(_m("ctime", "time_t clock_t tm"))
STD.update(_m("cerrno", "errno"))
STD.update(_m("cfenv", "fesetround fegetround"))
STD.update(_m("typeinfo", "type_info"))
STD.update(_m("typeindex", "type_index"))
STD.update(_m("span", "span"))
STD.update(_m("cassert", "assert"))
STD.update(_m("locale", "locale"))
STD.update(_m("map", "less_dummy"))

STD_USE_RE = re.compile(r"\bstd::(\w+)")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)
OK_ANNOT = "d8lint: ok"


def parse_includes(text):
    return [(m.group(1), m.group(2)) for m in INCLUDE_RE.finditer(text)]


def resolve_project_header(name, from_file, root, inc_dirs):
    cands = [os.path.join(os.path.dirname(from_file), name)] + [os.path.join(root, d, name) for d in inc_dirs]
    for c in cands:
        if os.path.isfile(c):
            return c
    return None


def check_std_headers(path, root, inc_dirs, texts_cache):
    """For every std:: facility used in `path`, an acceptable header must be included in the file itself or in a
    project header it includes at depth one. Returns list of (line, message)."""
    text = open(path, encoding="utf-8", errors="replace").read()
    st = strip_cpp(text)
    direct = {n for k, n in parse_includes(text) if k == "<"}
    # the quoted includes, depth one
    for k, n in parse_includes(text):
        if k == '"':
            h = resolve_project_header(n, path, root, inc_dirs)
            if h:
                if h not in texts_cache:
                    texts_cache[h] = open(h, encoding="utf-8", errors="replace").read()
                direct |= {nn for kk, nn in parse_includes(texts_cache[h]) if kk == "<"}
    if "bits/stdc++.h" in direct:
        return [(1, "bits/stdc++.h is not portable; include the standard headers directly")]
    found = {}
    for lineno, line in enumerate(st.split("\n"), 1):
        for m in STD_USE_RE.finditer(line):
            nm = m.group(1)
            if nm in STD and nm not in found:
                found[nm] = lineno
    out = []
    reported = set()
    for nm, lineno in sorted(found.items(), key=lambda kv: kv[1]):
        heads = STD[nm]
        if not any(h in direct for h in heads):
            key = heads[0]
            if key in reported:
                continue
            reported.add(key)
            out.append((lineno, "std::%s used but <%s> is not included directly (nor in a project header it includes)" %
                        (nm, heads[0] if len(heads) == 1 else "/".join(heads))))
    return out


def lint_added_lines(path, text, added):
    """Banned-token lint restricted to the added line numbers. Returns list of (level, line, message)."""
    st = strip_cpp(text)
    raw_lines = text.split("\n")
    out = []
    for lineno, line in enumerate(st.split("\n"), 1):
        if lineno not in added:
            continue
        if OK_ANNOT in raw_lines[lineno - 1]:
            continue
        if INT128_RE.search(line):
            out.append(("FAIL", lineno, "__int128 is not available on MSVC"))
        m = CHARS_RE.search(line)
        if m:
            out.append(("FAIL", lineno, "std::%s: floating to_chars/from_chars is unavailable on macOS < 13.3 and old libc++; "
                        "use dino8/kernel/shortest_text.h or snprintf (integer-only use: add '// d8lint: ok integer')" % m.group(0)))
        for dm in DECL_RE.finditer(line):
            ty = dm.group("ty")
            if ty.split("::")[-1] in NOT_TYPES or ty in NOT_TYPES:
                continue
            if dm.group("end") == "(" and ty in ("std", ):
                continue
            # a call such as `foo max(` can't be told from a declaration; both are banned names for declarators
            out.append(("FAIL", lineno, "'%s' declared as an identifier (Windows macro name): rename it" % dm.group("nm")))
        if not any(o[1] == lineno for o in out):
            bm = BARE_RE.search(line)
            if bm and re.search(r"[=,(]\s*%s\b" % bm.group(1), line) is None and re.search(r"\b%s\b\s*[=;]" % bm.group(1), line):
                out.append(("WARN", lineno, "identifier '%s' (Windows macro name) used bare; check it is not a declarator" % bm.group(1)))
    return out


# ---- compile check ---------------------------------------------------------------------------------------
def find_onurbs_include(root):
    env = os.environ.get("D8_ONURBS_INC")
    if env and os.path.isfile(os.path.join(env, "opennurbs_public.h")):
        return env
    import glob
    pats = [os.path.join(root, "build*", "_deps", "opennurbs-src"), os.path.join(root, "build*", "mutgate-deps", "opennurbs-src"),
            os.path.join(os.environ.get("S", ""), "build*", "mutgate-deps", "opennurbs-src"),
            os.path.join(os.environ.get("S", ""), "build*", "_deps", "opennurbs-src"),
            "/tmp/claude-0/s/182825443961/scratchpad/build-script/mutgate-deps/opennurbs-src"]
    for p in pats:
        for h in sorted(glob.glob(p)):
            if os.path.isfile(os.path.join(h, "opennurbs_public.h")):
                return h
    return None


def compile_check(files, root, compilers, extra_inc):
    """Syntax-only compile of each file with every compiler. Returns list of (level, path, message)."""
    res = []
    inc = ["-I" + os.path.join(root, "dino8-kernel", "include"), "-I" + os.path.join(root, "dino8-kernel", "tests"),
           "-I" + os.path.join(root, "dino8-kernel", "src")]
    onurbs = find_onurbs_include(root)
    if onurbs:
        inc.append("-isystem" + onurbs)
    for e in extra_inc:
        inc.append("-I" + e)
    tmpd = tempfile.mkdtemp(prefix="d8pre_")
    try:
        for f in files:
            rel = os.path.relpath(f, root)
            src = f
            if f.endswith((".h", ".hpp", ".hh")):  # a header must stand alone
                src = os.path.join(tmpd, "hdr_check.cpp")
                with open(src, "w") as fh:
                    fh.write('#include "%s"\n' % os.path.abspath(f))
            for name, cmd0 in compilers:
                cmd = cmd0 + ["-std=c++17", "-fsyntax-only", "-Wall", "-Wextra", "-Werror"] + inc + [src]
                rc, out, err = run(cmd, cwd=root, timeout=600)
                if rc != 0:
                    first = [l for l in (err or out).splitlines() if "error" in l or "fatal" in l][:3]
                    msg = " | ".join(first) if first else (err or out)[:300]
                    if "opennurbs" in msg.lower() and not onurbs:
                        msg += " (openNURBS headers not found: set D8_ONURBS_INC to the opennurbs source dir)"
                    res.append(("FAIL", rel, "%s -Wall -Wextra -Werror compile failed: %s" % (name, msg)))
    finally:
        shutil.rmtree(tmpd, ignore_errors=True)
    return res


def detect_compilers():
    """Return ([(name, argv)], notes). g++ is required; clang++ with libc++ only if it works."""
    comps = []
    notes = []
    gpp = shutil.which("g++")
    if gpp:
        comps.append(("g++", [gpp]))
    else:
        notes.append("g++ not installed")
    clang = shutil.which("clang++")
    if not clang:
        notes.append("clang++ not installed: libc++ (macOS stand-in) compile SKIPPED")
        return comps, notes
    d = tempfile.mkdtemp(prefix="d8clang_")
    try:
        p = os.path.join(d, "t.cpp")
        with open(p, "w") as fh:
            fh.write("#include <string>\nint main(){std::string s; return (int)s.size();}\n")
        rc, _, _ = run([clang, "-stdlib=libc++", "-std=c++17", "-fsyntax-only", p], timeout=60)
        if rc == 0:
            comps.append(("clang++ -stdlib=libc++", [clang, "-stdlib=libc++"]))
        else:
            notes.append("clang++ found but -stdlib=libc++ does not work here (libc++ headers missing): "
                         "macOS stand-in compile SKIPPED")
            rc2, _, _ = run([clang, "-std=c++17", "-fsyntax-only", p], timeout=60)
            if rc2 == 0:  # a second front end, clearly labelled: it is NOT the macOS check
                comps.append(("clang++ (libstdc++, second front end only)", [clang]))
    finally:
        shutil.rmtree(d, ignore_errors=True)
    return comps, notes
