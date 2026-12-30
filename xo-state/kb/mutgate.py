#!/usr/bin/env python3
"""mutgate: mechanical mutation-testing gate for the Dino 8 C++17 kernel test binary.

No LLM is involved at any point. Pipeline:
  1. build the kernel test binary once with gcov instrumentation, run the named tests, read the executed lines of --files;
  2. generate textual, conservative mutants on EXECUTED lines only (one line per mutant), sample them reproducibly
     (--seed), stratified across lines and functions (at most --max-per-line per line);
  3. apply each mutant in a private worker worktree (<worktree>.mgN), rebuild incrementally, run the named tests
     (DINO8_TEST_FILTER=<name>, one process per name), classify killed / survived / compile-failed, restore the file;
  4. write a JSON report and print a one-line summary.

The --worktree itself is never modified (only read); all edits happen in the worker worktrees, which are restored after every
mutant and again on exit (try/finally, atexit, SIGINT/SIGTERM).  Standard library only.  See mutgate.md.
"""
import argparse
import atexit
import concurrent.futures
import fcntl
import glob
import hashlib
import json
import os
import random
import re
import shlex
import shutil
import signal
import subprocess
import sys
import threading
import time

VERSION = "1.1"
T0 = time.time()


def log(msg):
    sys.stderr.write("[mutgate %7.1fs] %s\n" % (time.time() - T0, msg))
    sys.stderr.flush()


# ----------------------------------------------------------------------------------------------------------------------
# global cleanup state: files currently holding a mutant, child process groups currently running
# ----------------------------------------------------------------------------------------------------------------------
STOP = threading.Event()
ACTIVE_LOCK = threading.RLock()
ACTIVE = {}  # abs path -> original bytes (the file is currently mutated)
CHILDREN = set()
CHILDREN_LOCK = threading.Lock()


def restore_all():
    with ACTIVE_LOCK:
        for path, data in list(ACTIVE.items()):
            try:
                with open(path, "wb") as f:
                    f.write(data)
                del ACTIVE[path]
            except Exception as e:  # pragma: no cover
                sys.stderr.write("mutgate: FAILED TO RESTORE %s: %s\n" % (path, e))


def kill_children():
    with CHILDREN_LOCK:
        procs = list(CHILDREN)
    for p in procs:
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except Exception:
            pass


def _on_signal(signum, frame):
    STOP.set()
    kill_children()
    restore_all()
    sys.stderr.write("mutgate: interrupted (signal %d); worker files restored\n" % signum)
    os._exit(130)


atexit.register(restore_all)


def run(cmd, cwd=None, env=None, timeout=None, input_text=None):
    """Run a command in its own process group; returns (returncode or None on timeout, combined stdout, stderr, seconds, timed_out)."""
    t = time.time()
    p = subprocess.Popen(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                         stdin=subprocess.PIPE if input_text is not None else subprocess.DEVNULL,
                         start_new_session=True)
    with CHILDREN_LOCK:
        CHILDREN.add(p)
    timed_out = False
    try:
        try:
            out, err = p.communicate(input=input_text.encode() if input_text is not None else None, timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            try:
                os.killpg(p.pid, signal.SIGKILL)
            except Exception:
                pass
            out, err = p.communicate()
    finally:
        with CHILDREN_LOCK:
            CHILDREN.discard(p)
    return (None if timed_out else p.returncode), out.decode("utf-8", "replace"), err.decode("utf-8", "replace"), time.time() - t, timed_out


def git(wt, *args, check=True):
    r = subprocess.run(["git", "-C", wt] + list(args), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if check and r.returncode != 0:
        raise RuntimeError("git %s failed in %s: %s" % (" ".join(args), wt, r.stderr.decode("utf-8", "replace")))
    return r.stdout.decode("utf-8", "replace")


# ----------------------------------------------------------------------------------------------------------------------
# lexical masking: comments, string and char literals and preprocessor lines are blanked (positions preserved)
# ----------------------------------------------------------------------------------------------------------------------
def mask_source(text):
    """Return (lines, masked_lines, pp_flags).  masked_lines[i] has the same length as lines[i]; comment characters become
    spaces, string/char literal bodies become spaces between their quotes; preprocessor lines are fully blank (pp flag)."""
    n = len(text)
    out = list(text)
    i = 0
    st = "code"
    raw_delim = None
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if st == "code":
            if c == "/" and nxt == "/":
                st = "line"
                out[i] = out[i + 1] = " "
                i += 2
                continue
            if c == "/" and nxt == "*":
                st = "block"
                out[i] = out[i + 1] = " "
                i += 2
                continue
            if c == '"':
                # raw string?  R"delim( ... )delim"
                if i > 0 and text[i - 1] == "R" and (i < 2 or not (text[i - 2].isalnum() or text[i - 2] == "_") or text[i - 2] in "uUL8"):
                    m = re.match(r'"([^()\\\s]{0,16})\(', text[i:])
                    if m:
                        raw_delim = ")" + m.group(1) + '"'
                        st = "raw"
                        i += m.end()
                        for k in range(i - m.end() + 1, i):
                            out[k] = " "
                        continue
                st = "str"
                i += 1
                continue
            if c == "'":
                # digit separator (1'000) vs char literal
                if i > 0 and (text[i - 1].isalnum()) and nxt.isalnum() and re.match(r"[0-9a-fA-FxX.]", text[i - 1]) and _in_number(text, i):
                    i += 1
                    continue
                st = "chr"
                i += 1
                continue
            i += 1
        elif st == "line":
            if c == "\n":
                st = "code"
            else:
                out[i] = " "
            if c == "\\" and nxt == "\n":  # line comment continued
                pass
            i += 1
        elif st == "block":
            if c == "*" and nxt == "/":
                out[i] = out[i + 1] = " "
                st = "code"
                i += 2
                continue
            if c != "\n":
                out[i] = " "
            i += 1
        elif st == "str":
            if c == "\\" and i + 1 < n:
                out[i] = " "
                if nxt != "\n":
                    out[i + 1] = " "
                i += 2
                continue
            if c == '"':
                st = "code"
            elif c == "\n":
                st = "code"  # unterminated: recover
            else:
                out[i] = " "
            i += 1
        elif st == "chr":
            if c == "\\" and i + 1 < n:
                out[i] = " "
                out[i + 1] = " " if nxt != "\n" else "\n"
                i += 2
                continue
            if c == "'":
                st = "code"
            elif c == "\n":
                st = "code"
            else:
                out[i] = " "
            i += 1
        elif st == "raw":
            if text.startswith(raw_delim, i):
                for k in range(i, i + len(raw_delim) - 1):
                    out[k] = " "
                i += len(raw_delim)
                st = "code"
                continue
            if c != "\n":
                out[i] = " "
            i += 1
    masked_text = "".join(out)
    lines = text.split("\n")
    masked = masked_text.split("\n")
    pp = [False] * len(lines)
    cont = False
    for k, ml in enumerate(masked):
        s = ml.strip()
        if cont or s.startswith("#"):
            pp[k] = True
            cont = lines[k].rstrip().endswith("\\")
            masked[k] = " " * len(ml)
        else:
            cont = False
    return lines, masked, pp


def _in_number(text, i):
    j = i - 1
    while j >= 0 and (text[j].isalnum() or text[j] in "'._"):
        j -= 1
    return text[j + 1].isdigit() if j + 1 < len(text) else False


# ----------------------------------------------------------------------------------------------------------------------
# tokenizer on masked lines
# ----------------------------------------------------------------------------------------------------------------------
OPS = ["<<=", ">>=", "<=>", "->*", "...", "::", "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=",
       "/=", "%=", "&=", "|=", "^="]
NUM_RE = re.compile(r"(?:0[xX][0-9a-fA-F']+|0[bB][01']+|(?:\d[\d']*\.?[\d']*|\.\d[\d']*)(?:[eE][+-]?\d+)?)[uUlLfF]*")
ID_RE = re.compile(r"[A-Za-z_]\w*")
KEYWORD_VALUE_BEFORE_OPERAND = {"return", "case", "throw", "co_return", "co_yield", "else", "do", "sizeof", "new", "delete", "not", "and", "or"}


class Tok:
    __slots__ = ("kind", "text", "s", "e")

    def __init__(self, kind, text, s, e):
        self.kind, self.text, self.s, self.e = kind, text, s, e

    def __repr__(self):
        return "%s:%r" % (self.kind, self.text)


def tokenize(m):
    toks = []
    i, n = 0, len(m)
    while i < n:
        c = m[i]
        if c.isspace():
            i += 1
            continue
        if c.isdigit() or (c == "." and i + 1 < n and m[i + 1].isdigit()):
            mm = NUM_RE.match(m, i)
            if mm and mm.end() > i:
                toks.append(Tok("num", mm.group(0), i, mm.end()))
                i = mm.end()
                continue
        if c.isalpha() or c == "_":
            mm = ID_RE.match(m, i)
            toks.append(Tok("id", mm.group(0), i, mm.end()))
            i = mm.end()
            continue
        if c == '"' or c == "'":
            j = m.find(c, i + 1)
            if j < 0:
                j = n - 1
            toks.append(Tok("str", m[i:j + 1], i, j + 1))
            i = j + 1
            continue
        for op in OPS:
            if m.startswith(op, i):
                toks.append(Tok("op", op, i, i + len(op)))
                i += len(op)
                break
        else:
            toks.append(Tok("op", c, i, i + 1))
            i += 1
    return toks


def is_operand_end(t):
    if t is None:
        return False
    if t.kind in ("num", "str"):
        return True
    if t.kind == "id":
        return t.text not in KEYWORD_VALUE_BEFORE_OPERAND
    return t.text in (")", "]")


# ----------------------------------------------------------------------------------------------------------------------
# mutation operators (each returns a list of (new_line, operator_class, description))
# ----------------------------------------------------------------------------------------------------------------------
DECL_START = re.compile(r"^(template\b|class\b|struct\b|enum\b|union\b|namespace\b|using\b|typedef\b|extern\b|friend\b|public:|private:|protected:|static_assert\b|#)")
TYPE_WORDS = {"int", "double", "float", "char", "bool", "void", "auto", "long", "short", "unsigned", "signed", "size_t", "const", "uint32_t",
              "int32_t", "int64_t", "uint64_t", "uint8_t", "struct", "class", "typename", "volatile", "constexpr", "static"}
NO_DELETE_HEAD = re.compile(r"^(return|throw|break|continue|goto|delete|using|typedef|static_assert|assert|case|default|else|do|if|for|while|"
                            r"switch|co_\w+|template|friend|namespace|struct|class|enum|union|public|private|protected|const|static|"
                            r"constexpr|extern|auto|typename|inline|virtual|explicit|volatile|mutable|register|thread_local|try|catch)\b")
ASSIGN_RE = re.compile(r"^[A-Za-z_]\w*(?:\s*(?:\.|->|::)\s*[A-Za-z_]\w*|\s*\[[^\]]*\]|\s*\(\s*\))*\s*(?:=|\+=|-=|\*=|/=|\|=|&=|\^=|%=|<<=|>>=)(?!=)")
CALL_RE = re.compile(r"^[A-Za-z_][\w:]*(?:\s*(?:\.|->)\s*[A-Za-z_]\w*|\s*\[[^\]]*\])*\s*\(.*\)\s*;$")
INCDEC_RE = re.compile(r"^(?:(?:\+\+|--)[A-Za-z_][\w\.\->\[\]]*|[A-Za-z_][\w\.\->\[\]]*(?:\+\+|--));$")


def balanced(s):
    d = b = k = 0
    for ch in s:
        if ch == "(":
            d += 1
        elif ch == ")":
            d -= 1
            if d < 0:
                return False
        elif ch == "{":
            b += 1
        elif ch == "}":
            b -= 1
        elif ch == "[":
            k += 1
        elif ch == "]":
            k -= 1
    return d == 0 and b == 0 and k == 0


def splice(line, s, e, new):
    return line[:s] + new + line[e:]


def fmt_float(v, suffix):
    r = repr(float(v))
    if "e" in r or "E" in r:
        r = "%.17g" % v
    return r + suffix


def literal_mutants(tok):
    """Replacement texts for a numeric literal token."""
    t = tok.text
    if t.lower().startswith(("0x", "0b")):
        return []
    m = re.match(r"^(.*?)([uUlLfF]*)$", t)
    core, suf = m.group(1), m.group(2)
    core_clean = core.replace("'", "")
    res = []
    is_float = ("." in core_clean) or ("e" in core_clean.lower())
    if is_float:
        tm = re.match(r"^(\d+(?:\.\d*)?|\.\d+)[eE]-(\d+)$", core_clean)
        if tm and int(tm.group(2)) >= 2:
            newexp = 3 - int(tm.group(2))  # 1e-N -> 1e-(N-3)
            res.append((tm.group(1) + "e" + str(newexp) + suf, "literal-tolerance"))
            return res
        try:
            v = float(core_clean)
        except ValueError:
            return []
        if v == 0.0:
            res.append((fmt_float(1.0, suf), "literal-float"))
        elif v == 1.0:
            res.append((fmt_float(0.0, suf), "literal-float"))
            res.append((fmt_float(2.0, suf), "literal-float"))
        else:
            res.append((fmt_float(v * 2, suf), "literal-float"))
        return res
    try:
        v = int(core_clean)
    except ValueError:
        return []
    if v >= 10 ** 9:
        return []
    if v == 0:
        res.append(("1" + suf, "literal-int"))
    elif v == 1:
        res.append(("0" + suf, "literal-int"))
        res.append(("2" + suf, "literal-int"))
    else:
        res.append((str(v + 1) + suf, "literal-int"))
        res.append((str(v - 1) + suf, "literal-int"))
    return res


def gen_line_mutants(orig, m, prev_sig):
    """Generate mutants for one line.  orig: original line text, m: masked line (same length), prev_sig: stripped masked text of the
    previous significant (non blank, non preprocessor) line.  Returns list of (new_line, op_class, description)."""
    out = []
    stripped = m.strip()
    if not stripped or DECL_START.match(stripped):
        return out
    if re.search(r"\b(operator|template|static_assert|requires|concept)\b", stripped):
        return out
    toks = tokenize(m)
    if not toks:
        return out
    is_case = toks[0].text in ("case", "default")
    is_loop_header = any(t.kind == "id" and t.text in ("for", "while") for t in toks[:3]) and not re.match(r"^\s*for\s*\([^;]*:", m)
    in_decl_array = bool(re.match(r"^(?:const\s+|static\s+|constexpr\s+)*[A-Za-z_][\w:<>]*\s+[\w]+\s*\[", stripped))

    for idx, t in enumerate(toks):
        prev = toks[idx - 1] if idx > 0 else None
        nxt = toks[idx + 1] if idx + 1 < len(toks) else None
        sp_before = t.s > 0 and m[t.s - 1].isspace()
        sp_after = t.e < len(m) and m[t.e].isspace()

        # --- relational
        if t.kind == "op" and t.text in ("<=", ">=", "==", "!="):
            repl = {"<=": ["<", ">="], ">=": [">", "<="], "==": ["!="], "!=": ["=="]}[t.text]
            for r in repl:
                out.append((splice(orig, t.s, t.e, r), "relational", "%s -> %s" % (t.text, r)))
            if t.text == "<=" and is_loop_header and prev is not None and prev.kind == "id" and (idx < 2 or toks[idx - 2].text in (";", "(", ",")):
                out.append((splice(orig, prev.e, prev.e, " + 1"), "loop-bound", "loop bound: last iteration dropped (i + 1 <= n)"))
        elif t.kind == "op" and t.text in ("<", ">") and sp_before and sp_after and is_operand_end(prev) and nxt is not None and \
                (nxt.kind in ("num", "id", "str") or nxt.text in ("(", "-", "!", "+")):
            repl = {"<": ["<=", ">"], ">": [">=", "<"]}[t.text]
            for r in repl:
                out.append((splice(orig, t.s, t.e, r), "relational", "%s -> %s" % (t.text, r)))
            if t.text == "<" and is_loop_header and prev is not None and prev.kind == "id" and (idx < 2 or toks[idx - 2].text in (";", "(", ",")):
                out.append((splice(orig, prev.e, prev.e, " + 1"), "loop-bound", "loop bound: last iteration dropped (i + 1 < n)"))

        # --- logical
        elif t.kind == "op" and t.text in ("&&", "||"):
            r = "||" if t.text == "&&" else "&&"
            out.append((splice(orig, t.s, t.e, r), "logical", "%s -> %s" % (t.text, r)))

        # --- arithmetic (binary) / unary minus
        elif t.kind == "op" and t.text in ("+", "-", "*", "/", "+=", "-=", "*=", "/="):
            binary = is_operand_end(prev)
            if t.text in ("+=", "-=", "*=", "/="):
                r = {"+=": "-=", "-=": "+=", "*=": "/=", "/=": "*="}[t.text]
                out.append((splice(orig, t.s, t.e, r), "arith", "%s -> %s" % (t.text, r)))
            elif binary:
                ok = True
                if t.text == "*":
                    # pointer declarator / dereference-looking: "Foo* p", "Foo *p", "T*>" ...
                    if prev is not None and prev.kind == "id" and (prev.text in TYPE_WORDS):
                        ok = False
                    if sp_after and not sp_before:
                        ok = False
                    if sp_before and not sp_after:
                        ok = False
                    if nxt is None or nxt.text in (")", ",", ">", "*", ";", "&"):
                        ok = False
                if t.text in ("+", "-") and nxt is not None and nxt.text in (")", ",", ";"):
                    ok = False
                if nxt is None:
                    ok = False
                if ok:
                    r = {"+": "-", "-": "+", "*": "/", "/": "*"}[t.text]
                    out.append((splice(orig, t.s, t.e, r), "arith", "%s -> %s" % (t.text, r)))
            elif t.text == "-" and nxt is not None and (nxt.kind in ("num", "id") or nxt.text == "(") and not sp_after:
                out.append((splice(orig, t.s, t.e, ""), "unary-minus", "remove unary minus"))

        # --- negation: remove a unary '!'
        elif t.kind == "op" and t.text == "!" and nxt is not None and (nxt.kind in ("id", "num") or nxt.text == "("):
            out.append((splice(orig, t.s, t.e, ""), "negation", "remove !"))

        # --- true/false
        elif t.kind == "id" and t.text in ("true", "false"):
            r = "false" if t.text == "true" else "true"
            out.append((splice(orig, t.s, t.e, r), "bool-literal", "%s -> %s" % (t.text, r)))

        # --- break/continue
        elif t.kind == "id" and t.text in ("break", "continue") and nxt is not None and nxt.text == ";":
            r = "continue" if t.text == "break" else "break"
            out.append((splice(orig, t.s, t.e, r), "break-continue", "%s -> %s" % (t.text, r)))

        # --- numeric literals
        elif t.kind == "num" and not is_case:
            skip = False
            if prev is not None and prev.text == "[" and nxt is not None and nxt.text == "]" and in_decl_array:
                skip = True
            if nxt is not None and nxt.text == ">" and not sp_after:  # template argument
                skip = True
            if prev is not None and prev.text == "<" and not sp_before:
                skip = True
            if not skip:
                for r, cls in literal_mutants(t):
                    out.append((splice(orig, t.s, t.e, r), cls, "%s -> %s" % (t.text, r)))
                # unary minus insertion before a non-zero numeric literal in operand position
                try:
                    nz = float(t.text.rstrip("uUlLfF").replace("'", "")) != 0.0 if not t.text.lower().startswith("0x") else False
                except ValueError:
                    nz = False
                if nz and not is_operand_end(prev) and not (prev is not None and prev.text in ("-", "[", "<")) and \
                        not re.search(r"[eE]-\d+[fFlL]?$", t.text):
                    out.append((splice(orig, t.s, t.s, "-"), "unary-minus", "insert unary minus before %s" % t.text))

    # --- if (...) negation
    for idx, t in enumerate(toks):
        if t.kind == "id" and t.text == "if" and idx + 1 < len(toks) and toks[idx + 1].text == "(":
            if idx > 0 and toks[idx - 1].text == "#":
                continue
            if idx + 2 < len(toks) and toks[idx + 2].text == "constexpr":
                continue
            o = toks[idx + 1].s
            depth, close = 0, -1
            for k in range(o, len(m)):
                if m[k] == "(":
                    depth += 1
                elif m[k] == ")":
                    depth -= 1
                    if depth == 0:
                        close = k
                        break
            if close < 0:
                continue
            inner = m[o + 1:close]
            if ";" in inner or not inner.strip():
                continue
            ltrim = len(inner) - len(inner.lstrip())
            body = inner.strip()
            if body.startswith("!") and not body.startswith("!="):
                # remove the leading '!' when it negates the whole condition (no top-level && / ||)
                d = 0
                top_logic = False
                for k, ch in enumerate(body):
                    if ch == "(":
                        d += 1
                    elif ch == ")":
                        d -= 1
                    elif d == 0 and body[k:k + 2] in ("&&", "||"):
                        top_logic = True
                if not top_logic:
                    pos = o + 1 + ltrim
                    out.append((splice(orig, pos, pos + 1, ""), "negation", "if (!cond) -> if (cond)"))
                    continue
            pos_s, pos_e = o + 1 + ltrim, close - (len(inner) - len(inner.rstrip()))
            new = orig[:pos_s] + "!(" + orig[pos_s:pos_e] + ")" + orig[pos_e:]
            out.append((new, "negation", "if (cond) -> if (!(cond))"))

    # --- return expr; -> return {};   (also after if(...)/else on the same line)
    for idx, t in enumerate(toks):
        if t.kind == "id" and t.text == "return":
            head = m[:t.s].strip()
            if head and not (re.match(r"^(else\s+if\s*\(.*\)|if\s*\(.*\)|else)$", head) and balanced(head)):
                continue
            tail = m[t.e:]
            ts = tail.strip()
            if not ts.endswith(";") or ts == ";" or not balanced(ts) or ";" in ts[:-1]:
                continue
            if ts[:-1].strip() in ("true", "false", "{}"):
                continue
            semi = m.rfind(";")
            out.append((orig[:t.s] + "return {};" + orig[semi + 1:], "return-default", "return <expr> -> return {}"))
            break

    # --- delete statement (assignment, call, ++/--) when the line is exactly one complete statement
    if stripped.endswith(";") and not NO_DELETE_HEAD.match(stripped) and balanced(stripped):
        prev_ok = prev_sig == "" or prev_sig[-1:] in (";", "{", "}")
        if prev_ok and stripped.count(";") == 1 and not stripped.startswith(("}", "{", ")")):
            first_tok = toks[0]
            if re.search(r"\.(reserve|shrink_to_fit|clear_cache)\s*\(", stripped):
                pass  # capacity hints: deleting them is an equivalent mutant
            elif ASSIGN_RE.match(stripped) or CALL_RE.match(stripped) or INCDEC_RE.match(stripped):
                if not (first_tok.kind == "id" and first_tok.text in TYPE_WORDS):
                    s = m.find(stripped[0])
                    semi = m.rfind(";")
                    out.append((orig[:s] + ";" + orig[semi + 1:], "delete-statement", "delete statement"))
    return out


# ----------------------------------------------------------------------------------------------------------------------
# file-level candidate generation
# ----------------------------------------------------------------------------------------------------------------------
def file_candidates(text, executed_lines):
    """executed_lines: iterable of 1-based line numbers.  Returns {lineno: [(new_line, op, desc), ...]} (deduplicated)."""
    lines, masked, pp = mask_source(text)
    # static_assert regions and statement starts
    skip = set()
    k = 0
    while k < len(masked):
        if re.match(r"^\s*static_assert\b", masked[k]):
            j = k
            while j < len(masked) and ";" not in masked[j]:
                j += 1
            skip.update(range(k, j + 1))
            k = j + 1
            continue
        k += 1
    prev_sig_of = {}
    last = ""
    for k, ml in enumerate(masked):
        prev_sig_of[k] = last
        s = ml.strip()
        if s and not pp[k]:
            last = s
    res = {}
    for ln in sorted(set(executed_lines)):
        k = ln - 1
        if k < 0 or k >= len(lines) or pp[k] or k in skip:
            continue
        cands = gen_line_mutants(lines[k], masked[k], prev_sig_of[k])
        seen, uniq = set(), []
        for nl, op, desc in cands:
            if nl == lines[k] or nl in seen:
                continue
            seen.add(nl)
            uniq.append((nl, op, desc))
        if uniq:
            res[ln] = uniq
    return res, lines


def sample_mutants(cands_by_file, line_func, max_per_line, seed):
    """Stratified, reproducible ordering.  cands_by_file: {file: {line: [(new, op, desc)]}}, line_func: {(file,line): function}.
    Returns a list of dicts in selection priority order: first at most max_per_line mutants per line (distinct operator classes
    preferred), then lines round-robin across functions."""
    per_func = {}
    for f in sorted(cands_by_file):
        for ln in sorted(cands_by_file[f]):
            rng = random.Random("%s|%s|%d|%d" % (seed, f, ln, 1))
            cl = list(cands_by_file[f][ln])
            rng.shuffle(cl)
            chosen, seen_ops = [], set()
            for c in cl:
                if c[1] not in seen_ops:
                    chosen.append(c)
                    seen_ops.add(c[1])
                if len(chosen) >= max_per_line:
                    break
            for c in cl:
                if len(chosen) >= max_per_line:
                    break
                if c not in chosen:
                    chosen.append(c)
            fn = line_func.get((f, ln), "<global>")
            per_func.setdefault((f, fn), []).append((ln, chosen))
    rng = random.Random("%s|order" % seed)
    keys = sorted(per_func)
    rng.shuffle(keys)
    for key in keys:
        rng.shuffle(per_func[key])
    # slot-major (every line's first mutant before any line's second), function round-robin inside a slot
    order = []
    for slot in range(max(1, max_per_line)):
        iters = {}
        for key in keys:
            iters[key] = [lm for lm in per_func[key] if slot < len(lm[1])]
        idx = {key: 0 for key in keys}
        progressed = True
        while progressed:
            progressed = False
            for key in keys:
                if idx[key] < len(iters[key]):
                    ln, chosen = iters[key][idx[key]]
                    idx[key] += 1
                    c = chosen[slot]
                    order.append({"file": key[0], "line": ln, "function": key[1], "new_line": c[0], "operator": c[1], "desc": c[2], "slot": slot})
                    progressed = True
    return order


# ----------------------------------------------------------------------------------------------------------------------
# configuration helpers
# ----------------------------------------------------------------------------------------------------------------------
COV_INCLUDE_CMAKE = r'''# generated by mutgate: instrument only the sources named in MG_COV_FILES (or every dino8 target when MG_COV_ALL is set);
# dependencies (OpenNURBS, Manifold) are left uninstrumented and keep their ordinary Release flags.
function(_mg_apply)
  set(_flags ${MG_COV_OPT} --coverage)
  if(MG_COV_ALL)
    foreach(_t dino8_kernel dino8_kernel_tests)
      if(TARGET ${_t})
        set_property(TARGET ${_t} APPEND PROPERTY COMPILE_OPTIONS ${_flags})
      endif()
    endforeach()
  else()
    foreach(_f ${MG_COV_FILES})
      set_source_files_properties(${_f} TARGET_DIRECTORY dino8_kernel dino8_kernel_tests PROPERTIES COMPILE_OPTIONS "${_flags}")
    endforeach()
  endif()
  set_property(TARGET dino8_kernel_tests APPEND PROPERTY LINK_OPTIONS --coverage)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _mg_apply)
'''


def common_base(*paths):
    try:
        return os.path.commonpath([os.path.realpath(p) for p in paths])
    except ValueError:
        return "/"


def make_env(container, build_root):
    """Environment for every build run inside <container> (= <build>/mutgate-wN or mutgate-cov, holding src/ bld/ run/).  ccache's base
    directory is the container itself: every path in a compile command then becomes relative to the build dir (../src/...), so the
    cache is hit by every other container, whatever its name.  (Without this each new worktree path needs a full ~30 min rebuild.)"""
    env = dict(os.environ)
    env["CCACHE_BASEDIR"] = container
    env.setdefault("CCACHE_NOHASHDIR", "1")
    env.setdefault("CCACHE_COMPILERCHECK", "content")
    env.setdefault("CCACHE_MAXSIZE", "8G")
    env["CCACHE_SLOPPINESS"] = "pch_defines,time_macros"
    if "CCACHE_DIR" not in env:
        guess = os.path.join(os.path.dirname(os.path.abspath(build_root)), "ccache")
        if os.path.isdir(guess):
            env["CCACHE_DIR"] = guess
    return env


def configure_build(src_wt, bdir, env, deps, extra_args, ncpu):
    os.makedirs(bdir, exist_ok=True)
    cmd = ["cmake", "-S", os.path.join(src_wt, "dino8-kernel"), "-B", bdir, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"]
    if shutil.which("ccache"):
        cmd.append("-DCMAKE_CXX_COMPILER_LAUNCHER=ccache")
    if deps:
        cmd += ["-DFETCHCONTENT_SOURCE_DIR_OPENNURBS=" + deps["opennurbs"], "-DFETCHCONTENT_SOURCE_DIR_MANIFOLD=" + deps["manifold"]]
    cmd += extra_args
    rc, out, err, sec, _ = run(cmd, env=env, timeout=1800)
    if rc != 0:
        raise RuntimeError("cmake configure failed for %s:\n%s\n%s" % (bdir, out[-1500:], err[-1500:]))


def ninja_build(bdir, env, jobs, timeout=3600):
    rc, out, err, sec, to = run(["ninja", "-C", bdir, "-j", str(jobs), "dino8_kernel_tests"], env=env, timeout=timeout)
    return rc, out + err, sec, to


SHIM_ON = """# mutgate shim: prebuilt OpenNURBS (same Release flags as an ordinary kernel build) instead of recompiling ~400 translation units.
cmake_minimum_required(VERSION 3.20)
project(opennurbs_prebuilt LANGUAGES CXX)
set(_L "${CMAKE_CURRENT_LIST_DIR}/../lib")
foreach(_n opennurbs_public_freetype android_uuid zlib)
  add_library(${_n} STATIC IMPORTED GLOBAL)
  set_target_properties(${_n} PROPERTIES IMPORTED_LOCATION "${_L}/lib${_n}.a")
endforeach()
set_target_properties(zlib PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/zlib")
add_library(opennurbsStatic STATIC IMPORTED GLOBAL)
set_target_properties(opennurbsStatic PROPERTIES IMPORTED_LOCATION "${_L}/libopennurbsStatic.a"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR};${CMAKE_CURRENT_LIST_DIR}/zlib;${CMAKE_CURRENT_LIST_DIR}/android_uuid"
  INTERFACE_LINK_LIBRARIES "opennurbs_public_freetype;android_uuid")
"""
SHIM_MF = """# mutgate shim: prebuilt Manifold
cmake_minimum_required(VERSION 3.20)
project(manifold_prebuilt LANGUAGES CXX)
add_library(manifold STATIC IMPORTED GLOBAL)
set_target_properties(manifold PROPERTIES IMPORTED_LOCATION "${CMAKE_CURRENT_LIST_DIR}/../lib/libmanifold.a"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/include;${CMAKE_CURRENT_LIST_DIR}/../manifold-build-include"
  INTERFACE_COMPILE_DEFINITIONS "MANIFOLD_PAR=-1")
"""


def locate_deps(build_root, explicit):
    """Dependencies (OpenNURBS, Manifold) are NOT rebuilt per gate build dir: the first run harvests the static libraries of any
    finished Release kernel build under --build (or --deps-from) into <build>/mutgate-deps and every gate build dir links those through
    two tiny shim CMakeLists.  Returns {'opennurbs': dir, 'manifold': dir} to pass as FETCHCONTENT_SOURCE_DIR_*, or None (then CMake
    fetches and builds the dependencies from scratch, which takes about an hour on a loaded 4-core machine)."""
    dst = os.path.join(build_root, "mutgate-deps")
    ready = os.path.join(dst, "READY")
    if not os.path.isfile(ready):
        cands = [explicit] if explicit else []
        cands += sorted(glob.glob(os.path.join(build_root, "*")), key=lambda p: -os.path.getmtime(p))
        for b in cands:
            d = os.path.join(b, "_deps")
            libs = {"libopennurbsStatic.a": os.path.join(d, "opennurbs-build", "libopennurbsStatic.a"),
                    "libopennurbs_public_freetype.a": os.path.join(d, "opennurbs-build", "freetype263", "libopennurbs_public_freetype.a"),
                    "libandroid_uuid.a": os.path.join(d, "opennurbs-build", "android_uuid", "libandroid_uuid.a"),
                    "libzlib.a": os.path.join(d, "opennurbs-build", "zlib", "libzlib.a"),
                    "libmanifold.a": os.path.join(d, "manifold-build", "src", "libmanifold.a")}
            on_src, mf_src = os.path.join(d, "opennurbs-src"), os.path.join(d, "manifold-src")
            if not all(os.path.isfile(p) for p in libs.values()) or not os.path.isfile(os.path.join(on_src, "opennurbs.h")):
                continue
            cache = os.path.join(b, "CMakeCache.txt")
            try:
                ctext = open(cache).read()
            except OSError:
                continue
            if "CMAKE_BUILD_TYPE:STRING=Release" not in ctext or re.search(r"^CMAKE_CXX_FLAGS:STRING=\S", ctext, re.M):
                continue
            log("harvesting prebuilt dependency libraries from %s" % b)
            os.makedirs(os.path.join(dst, "lib"), exist_ok=True)
            for name, p in libs.items():
                shutil.copy2(p, os.path.join(dst, "lib", name))
            for sub, src in (("opennurbs-src", on_src), ("manifold-src", mf_src)):
                if not os.path.isdir(os.path.join(dst, sub)):
                    shutil.copytree(src, os.path.join(dst, sub), symlinks=True)
            if not os.path.isdir(os.path.join(dst, "manifold-build-include")):
                shutil.copytree(os.path.join(d, "manifold-build", "include"), os.path.join(dst, "manifold-build-include"))
            for sub, shim in (("opennurbs-src", SHIM_ON), ("manifold-src", SHIM_MF)):
                cm = os.path.join(dst, sub, "CMakeLists.txt")
                orig = os.path.join(dst, sub, "CMakeLists.orig.txt")
                if os.path.isfile(cm) and not os.path.isfile(orig):
                    os.rename(cm, orig)
                with open(cm, "w") as f:
                    f.write(shim)
            open(ready, "w").write(b + "\n")
            break
    if os.path.isfile(ready):
        return {"opennurbs": os.path.join(dst, "opennurbs-src"), "manifold": os.path.join(dst, "manifold-src")}
    return None


# ----------------------------------------------------------------------------------------------------------------------
# tests
# ----------------------------------------------------------------------------------------------------------------------
def test_binary(bdir):
    return os.path.join(bdir, "tests", "dino8_kernel_tests")


def list_matching(binary, name, env, cwd):
    e = dict(env)
    e["DINO8_TEST_FILTER"] = name
    e["DINO8_TEST_LIST"] = "1"
    rc, out, err, sec, to = run([binary], cwd=cwd, env=e, timeout=120)
    return [l.strip() for l in out.splitlines() if l.strip()] if rc == 0 else None


def run_one_test(binary, name, env, cwd, timeout):
    e = dict(env)
    e["DINO8_TEST_FILTER"] = name
    e.pop("DINO8_TEST_LIST", None)
    e.pop("DINO8_TEST_SHARD", None)
    rc, out, err, sec, to = run([binary], cwd=cwd, env=e, timeout=timeout)
    fails = [l.strip() for l in err.splitlines() if l.startswith("FAILED:")]
    oks = sum(1 for l in out.splitlines() if l.startswith("ok:"))
    return {"rc": rc, "timeout": to, "fails": fails, "oks": oks, "seconds": sec, "stderr_tail": err[-400:]}


def classify_run(r):
    """-> (status, tag, first failing text) with status in killed/survived."""
    if r["timeout"]:
        return "killed", "timeout", "timeout after %.0fs" % r["seconds"]
    rc = r["rc"]
    if rc is not None and (rc < 0 or rc >= 128):
        sig = -rc if rc < 0 else rc - 128
        return "killed", "crash", "terminated by signal %d" % sig + (": " + r["fails"][0] if r["fails"] else "")
    if r["fails"]:
        return "killed", "check", r["fails"][0]
    if rc != 0:
        return "killed", "exit", "exit code %s: %s" % (rc, r["stderr_tail"].strip().splitlines()[-1] if r["stderr_tail"].strip() else "")
    return "survived", None, None


# ----------------------------------------------------------------------------------------------------------------------
# workers
# ----------------------------------------------------------------------------------------------------------------------
class Worker:
    """One worker = one container <build>/mutgate-wN with a private git worktree (src), build dir (bld) and test run dir (run)."""

    def __init__(self, idx, base_wt, commit, build_root, deps, jobs_total, ncpu, name=None):
        self.idx = idx
        self.base = base_wt
        self.commit = commit
        self.container = os.path.join(build_root, name or ("mutgate-w%d" % idx))
        self.wt = os.path.join(self.container, "src")
        self.bdir = os.path.join(self.container, "bld")
        self.rundir = os.path.join(self.container, "run")
        self.env = make_env(self.container, build_root)
        self.deps = deps
        self.ninja_jobs = max(2, (ncpu + jobs_total - 1) // jobs_total)
        self.orig = {}
        self.status0 = None
        self.dirty = set()

    def setup(self, base_patch, base_untracked):
        os.makedirs(self.container, exist_ok=True)
        if not os.path.isdir(os.path.join(self.wt, ".git")) and not os.path.isfile(os.path.join(self.wt, ".git")):
            git(self.base, "worktree", "prune")
            git(self.base, "worktree", "add", "--detach", self.wt, self.commit)
            log("worker %d: created worktree %s" % (self.idx, self.wt))
        else:
            head = git(self.wt, "rev-parse", "HEAD").strip()
            if head != self.commit:
                git(self.wt, "checkout", "-f", "--detach", self.commit)
            git(self.wt, "checkout", "--", ".")
            git(self.wt, "clean", "-fdq")  # leftovers of an earlier run with other uncommitted files (never touches ignored files)
        if base_patch.strip():
            r = subprocess.run(["git", "-C", self.wt, "apply", "--whitespace=nowarn", "-"], input=base_patch.encode(),
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            if r.returncode != 0:
                raise RuntimeError("cannot replay the uncommitted changes of --worktree onto %s: %s" % (self.wt, r.stderr.decode()))
        for rel in base_untracked:
            dst = os.path.join(self.wt, rel)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy2(os.path.join(self.base, rel), dst)
        self.status0 = git(self.wt, "status", "--porcelain")
        self.dirty = {l[3:].strip() for l in self.status0.splitlines()}
        os.makedirs(self.rundir, exist_ok=True)

    def build(self, jobs=None):
        configure_build(self.wt, self.bdir, self.env, self.deps, [], 4)
        rc, out, sec, to = ninja_build(self.bdir, self.env, jobs or self.ninja_jobs)
        if rc != 0:
            raise RuntimeError("worker %d: unmutated build failed:\n%s" % (self.idx, out[-3000:]))
        return sec

    def original(self, rel):
        if rel not in self.orig:
            with open(os.path.join(self.wt, rel), "rb") as f:
                self.orig[rel] = f.read()
        return self.orig[rel]

    def apply(self, rel, line_no, new_line):
        path = os.path.join(self.wt, rel)
        data = self.original(rel)
        text = data.decode("utf-8", "surrogateescape")
        lines = text.split("\n")
        lines[line_no - 1] = new_line
        new = "\n".join(lines).encode("utf-8", "surrogateescape")
        with ACTIVE_LOCK:
            if STOP.is_set():
                raise KeyboardInterrupt()
            ACTIVE[path] = data
            with open(path, "wb") as f:
                f.write(new)

    def restore(self, rel):
        path = os.path.join(self.wt, rel)
        with ACTIVE_LOCK:
            data = self.orig.get(rel)
            if data is not None:
                with open(path, "wb") as f:
                    f.write(data)
            ACTIVE.pop(path, None)
        if rel not in self.dirty:
            subprocess.run(["git", "-C", self.wt, "checkout", "--", rel], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def verify_clean(self):
        now = git(self.wt, "status", "--porcelain")
        return now == self.status0


# ----------------------------------------------------------------------------------------------------------------------
# coverage
# ----------------------------------------------------------------------------------------------------------------------
def sources_including(bdir, wt, header_rel):
    """Translation units (paths relative to the worktree) whose dependency list (ninja -t deps) contains the header."""
    rc, out, err, sec, to = run(["ninja", "-C", bdir, "-t", "deps"], timeout=300)
    target = os.path.realpath(os.path.join(wt, header_rel))
    srcs, cur, cur_src = [], None, None
    for line in out.splitlines():
        if line and not line[0].isspace():
            cur, cur_src = line, None
        elif cur is not None:
            dep = line.strip()
            if cur_src is None:
                cur_src = os.path.realpath(os.path.join(bdir, dep))
            elif os.path.realpath(os.path.join(bdir, dep)) == target:
                srcs.append(os.path.relpath(cur_src, os.path.realpath(wt)))
                cur = None
    return sorted(set(srcs))


def parse_gcov_json(text):
    dec = json.JSONDecoder()
    i, n = 0, len(text)
    docs = []
    while i < n:
        while i < n and text[i] in " \r\n\t":
            i += 1
        if i >= n:
            break
        obj, j = dec.raw_decode(text, i)
        docs.append(obj)
        i = j
    return docs


def gcov_counts(cov_dir, env, base_wt, files_rel, gcov_tool):
    """Run gcov over every .gcda (outside _deps) and return {rel: {line: [count_sum, function]}} for the wanted files plus the set of
    files that appeared at all."""
    gcdas = [p for p in glob.glob(os.path.join(cov_dir, "**", "*.gcda"), recursive=True) if "/_deps/" not in p]
    if not gcdas:
        raise RuntimeError("no .gcda files were produced; are the tests listed in --filter registered in this build?")
    wanted = {os.path.realpath(os.path.join(base_wt, f)): f for f in files_rel}
    counts = {f: {} for f in files_rel}
    seen = set()
    for k in range(0, len(gcdas), 40):
        chunk = gcdas[k:k + 40]
        rc, out, err, sec, to = run([gcov_tool, "--json-format", "--stdout"] + chunk, cwd=cov_dir, env=env, timeout=600)
        if rc != 0 and not out.strip():
            raise RuntimeError("gcov failed: %s" % err[-500:])
        for doc in parse_gcov_json(out):
            cwd_doc = doc.get("current_working_directory", cov_dir)
            for fobj in doc.get("files", []):
                fp = fobj.get("file", "")
                if not os.path.isabs(fp):
                    fp = os.path.join(cwd_doc, fp)
                rp = os.path.realpath(fp)
                if rp not in wanted:
                    continue
                rel = wanted[rp]
                seen.add(rel)
                fmap = {fn["name"]: (fn.get("demangled_name") or fn["name"]) for fn in fobj.get("functions", [])}
                for ln in fobj.get("lines", []):
                    raw = ln.get("function_name") or "<global>"
                    cur = counts[rel].setdefault(ln["line_number"], [0, fmap.get(raw, raw)])
                    cur[0] += ln.get("count", 0)
    return counts, seen


def collect_coverage(cov_dir, env, base_wt, files_rel, tests, cwd_run, timeout, gcov_tool, controls=None):
    """Executed lines of --files DURING THE NAMED TESTS: the counts of a control run (a filter that matches no test, so only the
    ON:: infrastructure and static initialisation run) are subtracted; a line counts as executed when the tests raise its count above
    the control count.  Without this, registration code that runs at start-up (every node of the flow palette, every static table)
    would count as 'executed by the test' and every test would be credited with thousands of lines it never exercises."""
    def clean():
        for p in glob.glob(os.path.join(cov_dir, "**", "*.gcda"), recursive=True):
            os.remove(p)
    binary = test_binary(cov_dir)
    clean()
    e = dict(env)
    e["DINO8_TEST_FILTER"] = "mutgate-no-such-test"
    run([binary], cwd=cwd_run, env=e, timeout=timeout)
    for cname in controls or []:
        run_one_test(binary, cname, env, cwd_run, timeout)
    base_counts, seen0 = gcov_counts(cov_dir, env, base_wt, files_rel, gcov_tool)
    clean()
    results = {}
    for name in tests:
        r = run_one_test(binary, name, env, cwd_run, timeout)
        results[name] = {"rc": r["rc"], "oks": r["oks"], "fails": r["fails"][:3], "seconds": round(r["seconds"], 2)}
    counts, seen = gcov_counts(cov_dir, env, base_wt, files_rel, gcov_tool)
    executed = {f: {} for f in files_rel}
    startup_only = {f: 0 for f in files_rel}
    for f in files_rel:
        for ln, (c, fn) in counts.get(f, {}).items():
            c0 = base_counts.get(f, {}).get(ln, [0, None])[0]
            if c > c0:
                executed[f][ln] = fn
            elif c > 0:
                startup_only[f] += 1
    return executed, seen, results, startup_only


# ----------------------------------------------------------------------------------------------------------------------
# main
# ----------------------------------------------------------------------------------------------------------------------
def expand_files(worktree, specs):
    out = []
    for s in specs:
        for part in re.split(r"[,\n]", s):
            part = part.strip()
            if not part:
                continue
            hits = sorted(glob.glob(os.path.join(worktree, part), recursive=True))
            if not hits:
                raise SystemExit("mutgate: --files pattern matches nothing: %s" % part)
            for h in hits:
                if os.path.isfile(h):
                    rel = os.path.relpath(h, worktree)
                    if rel not in out:
                        out.append(rel)
    return out


def parse_filter(s):
    if s.startswith("@"):
        with open(s[1:]) as f:
            s = f.read()
    names = [x for x in re.split(r"[,\s]+", s) if x]
    return names


def main():
    ap = argparse.ArgumentParser(description="Mechanical mutation-testing gate for the Dino 8 kernel test binary (see mutgate.md).")
    ap.add_argument("--worktree", required=True, help="git worktree holding the code and the tests (read only; workers are <dir>.mgN)")
    ap.add_argument("--build", required=True, help="directory under which the gate keeps its build dirs (mutgate-cov, mutgate-w0..)")
    ap.add_argument("--filter", required=True, help="DINO8_TEST_FILTER substring, or a comma/space separated list of test names, or @file")
    ap.add_argument("--files", required=True, nargs="+", help="source files (or globs) relative to the worktree whose lines are mutated")
    ap.add_argument("--max", type=int, default=60, help="number of valid (compiled) mutants to run, default 60")
    ap.add_argument("--max-per-line", type=int, default=2, help="at most this many mutants per source line (default 2)")
    ap.add_argument("--seed", default="1")
    ap.add_argument("--jobs", type=int, default=2, help="worker worktrees run in parallel (default 2)")
    ap.add_argument("--timeout", type=float, default=0, help="seconds per test process; 0 = auto (max(20, 10 x baseline))")
    ap.add_argument("--out", required=True, help="JSON report path")
    ap.add_argument("--deps-from", dest="deps", default=None, help="a finished Release kernel build dir whose _deps libraries are harvested (default: newest suitable dir under --build)")
    ap.add_argument("--cov-opt", default="-O0", help="optimisation flag for the instrumented translation units (default -O0)")
    ap.add_argument("--cov-all", action="store_true", help="instrument every kernel/test translation unit (automatic when a header of --files is included by no or more than 80 units)")
    ap.add_argument("--reuse-cov", action="store_true", help="reuse the coverage JSON of an earlier identical run if present")
    ap.add_argument("--dry-run", action="store_true", help="coverage and mutant selection only; nothing is applied or built beyond coverage")
    ap.add_argument("--control", default=None, help="test name(s) whose executed lines are NOT credited to --filter (e.g. another row's test that "
                    "shares the start-up/registration code); a line counts as executed only if --filter's tests run it more often than the control does")
    ap.add_argument("--lines", action="append", default=[], help="FILE:A-B[,C-D] restrict mutation to these line ranges of FILE (repeatable); "
                    "use it to confine a node row to its own component")
    ap.add_argument("--gcov", default=None, help="gcov executable (default: the one matching the compiler)")
    a = ap.parse_args()

    signal.signal(signal.SIGINT, _on_signal)
    signal.signal(signal.SIGTERM, _on_signal)

    base = os.path.realpath(a.worktree)
    build_root = os.path.realpath(a.build)
    os.makedirs(build_root, exist_ok=True)
    lockf = open(os.path.join(build_root, "mutgate.lock"), "w")
    try:
        fcntl.flock(lockf, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        log("another mutgate run is using %s (its worker worktrees are shared); waiting for it to finish" % build_root)
        fcntl.flock(lockf, fcntl.LOCK_EX)
    ncpu = os.cpu_count() or 4
    tests = parse_filter(a.filter)
    files_rel = expand_files(base, a.files)
    commit = git(base, "rev-parse", "HEAD").strip()
    base_status0 = git(base, "status", "--porcelain")
    base_patch = git(base, "diff", "HEAD", "--binary")
    base_untracked = [l for l in git(base, "ls-files", "-o", "--exclude-standard").splitlines() if l]
    deps = locate_deps(build_root, a.deps)
    log("commit %s, tests %s, %d file(s), deps %s" % (commit[:8], tests, len(files_rel), "prebuilt shim" if deps else "fetched (slow)"))
    if base_patch.strip() or base_untracked:
        log("note: --worktree has uncommitted changes; they are replayed into the worker worktrees")

    # --- worker 0: unmutated build + baseline ---------------------------------------------------------------------------
    workers = [Worker(i, base, commit, build_root, deps, a.jobs, ncpu) for i in range(max(1, a.jobs))]
    w0 = workers[0]
    w0.setup(base_patch, base_untracked)
    t = time.time()
    w0.build(jobs=ncpu + 1)
    log("worker 0 built in %.0fs" % (time.time() - t))
    binary0 = test_binary(w0.bdir)
    baseline = {}
    matched = {}
    for name in tests:
        names = list_matching(binary0, name, w0.env, w0.rundir)
        matched[name] = names
        if not names:
            raise SystemExit("mutgate: ABORT: the filter %r matches no registered test in the built binary" % name)
        r = run_one_test(binary0, name, w0.env, w0.rundir, 1800)
        st, tag, txt = classify_run(r)
        baseline[name] = {"seconds": round(r["seconds"], 2), "checks_ok": r["oks"], "status": st, "first_fail": txt, "matched_tests": names}
        if st != "survived":
            raise SystemExit("mutgate: ABORT: the unmutated binary does not pass %r: %s" % (name, txt))
        if r["oks"] == 0:
            raise SystemExit("mutgate: ABORT: %r ran but printed no 'ok:' check lines (filter matched an empty/skipped test?)" % name)
        if len(names) > 1:
            log("warning: filter %r matches %d tests (all are run): %s" % (name, len(names), ", ".join(names[:5])))
    test_timeouts = {n: (a.timeout if a.timeout > 0 else max(20.0, 10 * baseline[n]["seconds"])) for n in tests}
    baseline_total = sum(b["seconds"] for b in baseline.values())
    log("baseline passes: %s" % ", ".join("%s %.1fs/%d checks" % (n, b["seconds"], b["checks_ok"]) for n, b in baseline.items()))

    # --- coverage ---------------------------------------------------------------------------------------------------------
    key = hashlib.sha1(json.dumps([VERSION, commit, tests, files_rel, a.cov_opt, a.control, base_patch[:2000]], sort_keys=True).encode()).hexdigest()[:12]
    cov_json = os.path.join(build_root, "mutgate-cov-%s.json" % key)
    if a.reuse_cov and os.path.isfile(cov_json):
        cj = json.load(open(cov_json))
        executed = {f: {int(k): v for k, v in d.items()} for f, d in cj["executed"].items()}
        instrumented = set(cj["instrumented"])
        log("coverage reused from %s" % cov_json)
    else:
        t = time.time()
        cov = Worker(-1, base, commit, build_root, deps, 1, ncpu, name="mutgate-cov")
        cov.setup(base_patch, base_untracked)
        headers = [f for f in files_rel if f.endswith((".h", ".hpp", ".hh", ".inl", ".ipp"))]
        inst_files = [f for f in files_rel if f not in headers]
        cov_all = a.cov_all
        for h in headers:  # a header is covered through the translation units that include it
            inc_srcs = sources_including(w0.bdir, w0.wt, h)
            log("header %s is included by %d translation unit(s): %s" % (h, len(inc_srcs), ", ".join(inc_srcs[:6])))
            if not inc_srcs or len(inc_srcs) > 80:
                cov_all = True
            inst_files += [x for x in inc_srcs if x not in inst_files]
        inc = os.path.join(cov.container, "mutgate_cov.cmake")
        with open(inc, "w") as f:
            f.write(COV_INCLUDE_CMAKE)
        extra = ["-DCMAKE_PROJECT_dino8_kernel_INCLUDE=" + inc,
                 "-DMG_COV_FILES=" + ";".join(os.path.join(cov.wt, f) for f in inst_files),
                 "-DMG_COV_OPT=" + a.cov_opt, "-DMG_COV_ALL=" + ("ON" if cov_all else "OFF")]
        configure_build(cov.wt, cov.bdir, cov.env, deps, extra, ncpu)
        rc, out, sec, to = ninja_build(cov.bdir, cov.env, ncpu)
        if rc != 0:
            raise SystemExit("mutgate: ABORT: coverage build failed:\n" + out[-3000:])
        log("coverage build done in %.0fs%s" % (time.time() - t, " (all translation units instrumented)" if cov_all else ""))
        gcov_tool = a.gcov or "gcov"
        executed, instrumented, cres, startup_only = collect_coverage(cov.bdir, cov.env, cov.wt, files_rel, tests, cov.rundir, 3600, gcov_tool, parse_filter(a.control) if a.control else [])
        log("lines executed only by start-up/static initialisation (not credited to the tests): %s" % json.dumps(startup_only))
        for n, r in cres.items():
            if r["rc"] != 0:
                log("warning: test %s did not pass in the coverage build (rc=%s): %s" % (n, r["rc"], r["fails"]))
        with open(cov_json, "w") as f:
            json.dump({"executed": executed, "instrumented": sorted(instrumented)}, f)
        log("coverage run done in %.0fs" % (time.time() - t))
    if a.lines:
        ranges = {}
        for spec in a.lines:
            fpart, _, rpart = spec.rpartition(":")
            fm = [f for f in files_rel if f == fpart or os.path.basename(f) == fpart]
            if not fm:
                raise SystemExit("mutgate: --lines names a file that is not in --files: %s" % fpart)
            for rg in rpart.split(","):
                lo, _, hi = rg.partition("-")
                ranges.setdefault(fm[0], []).append((int(lo), int(hi or lo)))
        for f in files_rel:
            if f in ranges:
                executed[f] = {ln: fn for ln, fn in executed[f].items() if any(lo <= ln <= hi for lo, hi in ranges[f])}
    missing = [f for f in files_rel if f not in instrumented]
    if missing:
        log("warning: no coverage data for: %s (not compiled into the test binary, or never loaded)" % ", ".join(missing))
    executed_line_count = sum(len(d) for d in executed.values())
    log("executed lines in --files: %d" % executed_line_count)

    # --- candidates -------------------------------------------------------------------------------------------------------
    cands_by_file, line_func, src_lines = {}, {}, {}
    ncand = 0
    for f in files_rel:
        if not executed.get(f):
            continue
        with open(os.path.join(base, f), "rb") as fh:
            text = fh.read().decode("utf-8", "surrogateescape")
        res, lines = file_candidates(text, executed[f].keys())
        cands_by_file[f] = res
        src_lines[f] = lines
        for ln, fn in executed[f].items():
            line_func[(f, ln)] = fn
        ncand += sum(len(v) for v in res.values())
    order = sample_mutants(cands_by_file, line_func, a.max_per_line, a.seed)
    log("candidate mutants: %d on %d lines; ordered pool: %d" % (ncand, sum(len(v) for v in cands_by_file.values()), len(order)))

    report = {
        "tool": "mutgate " + VERSION, "tests": tests, "control": a.control, "lines": a.lines, "files": files_rel, "commit": commit, "seed": a.seed,
        "executed_line_count": executed_line_count, "candidate_mutants": ncand, "baseline": baseline,
        "mutants_tried": 0, "killed": 0, "survived": 0, "compile_failed": 0, "timeout_killed": 0, "crash_killed": 0,
        "kill_rate": None, "survivors": [], "kills": [], "compile_failures": [], "by_operator": {}, "by_function": {},
        "seconds": {}, "jobs": a.jobs, "max": a.max,
    }
    if a.dry_run:
        report["pool"] = [dict(o, original_line=src_lines[o["file"]][o["line"] - 1]) for o in order[:a.max * 3]]
        json.dump(report, open(a.out, "w"), indent=1)
        log("dry run: pool written")
        return 0

    # --- remaining workers (ccache makes their first build cheap) -------------------------------------------------------
    if len(workers) > 1:
        t = time.time()
        for w in workers[1:]:  # worktree creation touches the shared .git: sequential
            w.setup(base_patch, base_untracked)
        with concurrent.futures.ThreadPoolExecutor(max_workers=len(workers) - 1) as ex:
            list(ex.map(lambda w: w.build(jobs=ncpu), workers[1:]))
        log("workers 1..%d ready in %.0fs" % (len(workers) - 1, time.time() - t))

    # --- mutant execution -----------------------------------------------------------------------------------------------
    lock = threading.Lock()
    results = []
    valid = [0]
    t_run0 = time.time()

    def run_mutant(w, m):
        rel = m["file"]
        rec = dict(file=rel, line=m["line"], function=m["function"], operator=m["operator"], desc=m["desc"],
                   original=src_lines[rel][m["line"] - 1], mutated=m["new_line"])
        t1 = time.time()
        try:
            w.apply(rel, m["line"], m["new_line"])
            rc, out, bsec, to = ninja_build(w.bdir, w.env, w.ninja_jobs, timeout=1800)
            rec["build_seconds"] = round(bsec, 2)
            if rc != 0:
                errs = [l for l in out.splitlines() if "error" in l.lower() or "undefined reference" in l]
                rec.update(status="compile_failed", message=(errs[0] if errs else out.strip()[-200:])[:300])
                return rec
            binary = test_binary(w.bdir)
            tsec = 0.0
            status, tag, txt = "survived", None, None
            for name in tests:
                r = run_one_test(binary, name, w.env, w.rundir, test_timeouts[name])
                tsec += r["seconds"]
                status, tag, txt = classify_run(r)
                if status == "killed":
                    rec["killed_by"] = name
                    break
            rec.update(status=status, tag=tag, first_failing_check=txt, test_seconds=round(tsec, 2))
            return rec
        finally:
            w.restore(rel)
            rec["seconds"] = round(time.time() - t1, 2)

    pool_iter = iter(order)
    pool_lock = threading.Lock()
    rounds = 0
    while valid[0] < a.max and rounds < 8 and not STOP.is_set():
        rounds += 1
        need = a.max - valid[0]
        with pool_lock:
            batch = []
            for m in pool_iter:
                batch.append(m)
                if len(batch) >= need:
                    break
        if not batch:
            log("candidate pool exhausted")
            break
        batch.sort(key=lambda m: (m["file"], m["line"], m["slot"]))
        bq = list(batch)
        bq_lock = threading.Lock()

        def worker_loop(w):
            while not STOP.is_set():
                with bq_lock:
                    if not bq:
                        return
                    m = bq.pop(0)
                rec = run_mutant(w, m)
                with lock:
                    results.append(rec)
                    if rec["status"] != "compile_failed":
                        valid[0] += 1
                    log("mutant %3d/%d %-15s %s:%d %-16s %s %s" % (len(results), a.max, rec["status"] + (("/" + rec["tag"]) if rec.get("tag") else ""),
                                                                    os.path.basename(rec["file"]), rec["line"], rec["operator"], rec["desc"],
                                                                    "(%.0fs)" % rec["seconds"]))
        threads = [threading.Thread(target=worker_loop, args=(w,)) for w in workers]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
    wall = time.time() - t_run0

    # --- cleanliness -----------------------------------------------------------------------------------------------------
    clean = True
    for w in workers:
        if not w.verify_clean():
            clean = False
            log("ERROR: worker worktree %s is not clean after the run" % w.wt)
    base_clean = git(base, "status", "--porcelain") == base_status0
    if not base_clean:
        log("ERROR: --worktree status changed during the run")

    # --- report ----------------------------------------------------------------------------------------------------------
    for rec in results:
        report["mutants_tried"] += 1
        op = report["by_operator"].setdefault(rec["operator"], {"killed": 0, "survived": 0, "compile_failed": 0})
        bf = report["by_function"].setdefault(rec["file"] + " :: " + rec["function"], {"killed": 0, "survived": 0, "compile_failed": 0})
        bf[rec["status"] if rec["status"] in bf else "killed"] += 1
        if rec["status"] == "compile_failed":
            report["compile_failed"] += 1
            op["compile_failed"] += 1
            report["compile_failures"].append({k: rec[k] for k in ("file", "line", "operator", "desc", "mutated", "message")})
        elif rec["status"] == "survived":
            report["survived"] += 1
            op["survived"] += 1
            report["survivors"].append({k: rec.get(k) for k in ("file", "line", "function", "original", "mutated", "operator", "desc")})
        else:
            report["killed"] += 1
            op["killed"] += 1
            if rec.get("tag") == "timeout":
                report["timeout_killed"] += 1
            if rec.get("tag") == "crash":
                report["crash_killed"] += 1
            report["kills"].append({k: rec.get(k) for k in ("file", "line", "function", "original", "mutated", "operator", "desc", "tag",
                                                           "first_failing_check", "killed_by")})
    kv = report["killed"] + report["survived"]
    report["kill_rate"] = round(report["killed"] / kv, 4) if kv else None
    bs = [r["build_seconds"] for r in results if "build_seconds" in r]
    ts = [r.get("test_seconds", 0) for r in results if r["status"] in ("killed", "survived")]
    report["seconds"] = {
        "wall_total": round(wall, 1), "per_mutant_wall": round(wall / len(results), 1) if results else None,
        "per_mutant_worker_mean": round(sum(r["seconds"] for r in results) / len(results), 1) if results else None,
        "build_mean": round(sum(bs) / len(bs), 1) if bs else None, "test_mean": round(sum(ts) / len(ts), 1) if ts else None,
        "baseline_tests": round(baseline_total, 1), "jobs": a.jobs}
    report["worktrees_clean"] = clean and base_clean
    report["all_mutants"] = [{k: v for k, v in r.items()} for r in results]
    with open(a.out, "w") as f:
        json.dump(report, f, indent=1)
    print("mutgate: tests=%s files=%d executed_lines=%d tried=%d killed=%d survived=%d compile_failed=%d timeout_killed=%d "
          "kill_rate=%s sec/mutant=%s (wall %.0fs, jobs %d) clean=%s -> %s" %
          (",".join(tests), len(files_rel), executed_line_count, report["mutants_tried"], report["killed"], report["survived"],
           report["compile_failed"], report["timeout_killed"], "%.1f%%" % (100 * report["kill_rate"]) if kv else "n/a",
           report["seconds"]["per_mutant_wall"], wall, a.jobs, report["worktrees_clean"], a.out))
    return 0 if report["worktrees_clean"] else 3


if __name__ == "__main__":
    try:
        sys.exit(main())
    finally:
        restore_all()
