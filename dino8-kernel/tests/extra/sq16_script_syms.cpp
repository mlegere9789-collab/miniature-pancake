// SQ16 script squad: symbol, function-definition, blackboard and name functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled
// into this binary). One test per Parity Register row. Expected values are worked out in the comments from the language definition and are never
// taken from a run of the interpreter. Every test carries negative controls (the unbound or wrong-type input, the wrong argument count).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cctype>

namespace {

using namespace sq12;

// File names are returned in upper case on Windows and as typed elsewhere (the statement of the file-name rows).
std::string Fc(std::string s) {
#ifdef _WIN32
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
#endif
  return s;
}

// D8-AUTOCAD-LISP-0267: "set, which evaluates both arguments, assigns the value to the symbol named by the first, and returns the value, so a symbol can
// be chosen at run time."
// Clauses: the first argument is evaluated and must give a symbol (a quoted symbol, a variable holding one, a call returning one); the value argument is
// evaluated; the symbol named is assigned; the value is returned; an existing value is replaced; a non-symbol first argument (number, string, list, nil)
// and a wrong argument count are refused.
// Oracle (definition): after (setq a 'b), (set a 640) returns 640, b is 640 and a is still the symbol B; (set 'p (+ 1 2)) returns 3 with p = 3.
D8_EXTRA_TEST(Sq16ScriptLisp0267Set) {
  Interp in;
  const char* row = "LISP-0267 set";
  Run(in, "(setq a 'b)");
  ExpectInt(in, row, "(set a 640)", 640);
  ExpectInt(in, row, "b", 640);
  ExpectPrinted(in, row, "a", "B");
  ExpectInt(in, row, "(set 'p (+ 1 2))", 3);              // the value argument is evaluated
  ExpectInt(in, row, "p", 3);
  ExpectInt(in, row, "(set 'p 10)", 10);                  // an existing value is replaced
  ExpectInt(in, row, "p", 10);
  ExpectInt(in, row, "(set (car '(w x)) 7)", 7);          // the symbol is chosen by a call
  ExpectInt(in, row, "w", 7);
  ExpectNil(in, row, "(boundp 'x)");                      // only the chosen symbol was assigned
  ExpectPrinted(in, row, "(set 'l '(1 2))", "(1 2)");
  ExpectPrinted(in, row, "l", "(1 2)");
  ExpectStr(in, row, "(set 's \"txt\")", "txt");
  ExpectStr(in, row, "s", "txt");
  ExpectError(in, row, "(set 5 1)");
  ExpectError(in, row, "(set \"p\" 1)");
  ExpectError(in, row, "(set '(a) 1)");
  ExpectError(in, row, "(set nil 1)");
  ExpectError(in, row, "(set 'p)");
  ExpectError(in, row, "(set 'p 1 2)");
  ExpectInt(in, row, "p", 10);                            // the refusals changed nothing
}

// D8-AUTOCAD-LISP-0125: "(atoms-family format [symlist]), listing all defined symbols as symbols (format 0) or strings (format 1), and when given a name
// list returning each name if defined or nil if not."
// Clauses: with a name list the result has one entry per name, in order: the name when defined (a string for format 1, a symbol for format 0) or nil when
// not; user variables, user functions and built-in functions count as defined; asking does not define the name; without a list the result holds every
// defined symbol (strings in upper case for format 1, symbols for format 0) and a name that is not defined is not in it; the format must be 0 or 1;
// wrong types are refused.
// Oracle (definition): (atoms-family 1 '("CAR" "CDR" "XYZ")) with XYZ undefined is ("CAR" "CDR" nil) and XYZ stays undefined.
D8_EXTRA_TEST(Sq16ScriptLisp0125AtomsFamily) {
  Interp in;
  const char* row = "LISP-0125 atoms-family";
  ExpectPrinted(in, row, "(atoms-family 1 '(\"CAR\" \"CDR\" \"XYZ\"))", "(\"CAR\" \"CDR\" nil)");
  ExpectPrinted(in, row, "(atoms-family 1 '(\"XYZ\"))", "(nil)");                        // asking did not define XYZ
  ExpectPrinted(in, row, "(atoms-family 0 '(\"CAR\" \"CDR\" \"XYZ\"))", "(CAR CDR nil)");
  Run(in, "(setq myvar99 5) (defun myfn99 (x) x)");
  ExpectPrinted(in, row, "(atoms-family 1 '(\"MYVAR99\" \"NOPE99\" \"MYFN99\" \"CAR\"))", "(\"MYVAR99\" nil \"MYFN99\" \"CAR\")");
  ExpectPrinted(in, row, "(atoms-family 0 '(\"NOPE99\" \"MYVAR99\"))", "(nil MYVAR99)");
  ExpectPrinted(in, row, "(atoms-family 1 '())", "nil");
  ExpectPrinted(in, row, "(atoms-family 1 nil)", "nil");
  ExpectPrinted(in, row, "(atoms-family 1 '(\"PI\"))", "(\"PI\")");
  // The special forms are defined symbols too.
  ExpectPrinted(in, row, "(atoms-family 1 '(\"QUOTE\" \"FUNCTION\" \"SETQ\" \"IF\" \"PROGN\" \"AND\" \"OR\" \"COND\" \"WHILE\" \"REPEAT\" \"FOREACH\" \"VLAX-FOR\" \"LAMBDA\" \"DEFUN\"))",
                "(\"QUOTE\" \"FUNCTION\" \"SETQ\" \"IF\" \"PROGN\" \"AND\" \"OR\" \"COND\" \"WHILE\" \"REPEAT\" \"FOREACH\" \"VLAX-FOR\" \"LAMBDA\" \"DEFUN\")");
  ExpectT(in, row, "(and (member \"SETQ\" (atoms-family 1)) (member 'cond (atoms-family 0)) (member \"VLAX-FOR\" (atoms-family 1)) T)");
  // Without a name list: every defined symbol; strings in upper case for format 1, symbols for format 0.
  ExpectT(in, row, "(and (member \"MYVAR99\" (atoms-family 1)) (member \"MYFN99\" (atoms-family 1)) (member \"CAR\" (atoms-family 1)) T)");
  ExpectT(in, row, "(and (member 'myvar99 (atoms-family 0)) (member 'car (atoms-family 0)) T)");
  ExpectNil(in, row, "(member \"NOPE99\" (atoms-family 1))");
  ExpectNil(in, row, "(member 'nope99 (atoms-family 0))");
  ExpectNil(in, row, "(member \"myvar99\" (atoms-family 1))");           // the strings are upper case
  ExpectNil(in, row, "(member \"MYVAR99\" (atoms-family 0))");           // format 0 gives symbols, not strings
  ExpectT(in, row, "(= (length (atoms-family 0)) (length (atoms-family 1)))");
  // Every symbol is listed once (PI is both a built-in and a variable; a function name once, a name that is also a special form once).
  ExpectT(in, row, "(= (length (vl-remove \"PI\" (atoms-family 1))) (1- (length (atoms-family 1))))");
  ExpectT(in, row, "(= (length (vl-remove \"MYFN99\" (atoms-family 1))) (1- (length (atoms-family 1))))");
  ExpectT(in, row, "(= (length (vl-remove \"DEFUN\" (atoms-family 1))) (1- (length (atoms-family 1))))");
  ExpectT(in, row, "(= (length (vl-remove 'defun (atoms-family 0))) (1- (length (atoms-family 0))))");
  ExpectT(in, row, "(> (length (atoms-family 1)) 50)");                   // the built-in functions are listed
  // A user value on the name of a special form (cond is a special form, not a function) must not list the name twice; nor one on the constant pi.
  Run(in, "(setq cond 7)");
  ExpectT(in, row, "(and (member \"COND\" (atoms-family 1)) T)");
  ExpectT(in, row, "(= (length (vl-remove \"COND\" (atoms-family 1))) (1- (length (atoms-family 1))))");
  ExpectT(in, row, "(= (length (vl-remove 'cond (atoms-family 0))) (1- (length (atoms-family 0))))");
  Run(in, "(setq pi 3.0)");
  ExpectT(in, row, "(and (member \"PI\" (atoms-family 1)) T)");
  ExpectT(in, row, "(= (length (vl-remove \"PI\" (atoms-family 1))) (1- (length (atoms-family 1))))");
  ExpectT(in, row, "(= (length (vl-remove 'pi (atoms-family 0))) (1- (length (atoms-family 0))))");
  Run(in, "(setq extra99 1)");
  ExpectT(in, row, "(= (length (atoms-family 1)) (1+ (length (vl-remove \"EXTRA99\" (atoms-family 1)))))");
  ExpectError(in, row, "(atoms-family 2)");
  ExpectError(in, row, "(atoms-family -1 '(\"CAR\"))");
  ExpectError(in, row, "(atoms-family \"1\")");
  ExpectError(in, row, "(atoms-family 1 \"CAR\")");
  ExpectError(in, row, "(atoms-family 1 '(5))");
  ExpectErrorHas(in, row, "(atoms-family)", "too few");
  ExpectError(in, row, "(atoms-family 1 '(\"CAR\") 3)");
}

// D8-AUTOCAD-LISP-0368: "vl-symbolp, which returns T if its argument is a symbol and nil otherwise, with nil, numbers and lists not counted as symbols."
// Clauses: T for a quoted symbol, for the symbol T and for a variable holding a symbol; nil for nil, '(), integers, reals, strings (also ""), non-empty
// lists, and a function value; exactly one argument.
// Oracle (definition): (vl-symbolp t) is T; (vl-symbolp nil), (vl-symbolp 1) and (vl-symbolp (list 1)) are nil; (vl-symbolp 'abc) is T.
D8_EXTRA_TEST(Sq16ScriptLisp0368Vlsymbolp) {
  Interp in;
  const char* row = "LISP-0368 vl-symbolp";
  Run(in, "(setq s 'abc n 5 lst '(a b))");
  ExpectT(in, row, "(vl-symbolp t)");
  ExpectT(in, row, "(vl-symbolp 'abc)");
  ExpectT(in, row, "(vl-symbolp 'car)");
  ExpectT(in, row, "(vl-symbolp s)");
  ExpectT(in, row, "(vl-symbolp (car lst))");
  ExpectT(in, row, "(vl-symbolp (quote x))");
  ExpectNil(in, row, "(vl-symbolp nil)");
  ExpectNil(in, row, "(vl-symbolp '())");
  ExpectNil(in, row, "(vl-symbolp 1)");
  ExpectNil(in, row, "(vl-symbolp 0)");
  ExpectNil(in, row, "(vl-symbolp 1.5)");
  ExpectNil(in, row, "(vl-symbolp \"abc\")");
  ExpectNil(in, row, "(vl-symbolp \"\")");
  ExpectNil(in, row, "(vl-symbolp (list 1))");
  ExpectNil(in, row, "(vl-symbolp lst)");
  ExpectNil(in, row, "(vl-symbolp n)");
  ExpectNil(in, row, "(vl-symbolp (lambda (x) x))");
  ExpectNil(in, row, "(vl-symbolp (cdr lst))");
  ExpectErrorHas(in, row, "(vl-symbolp)", "too few");
  ExpectError(in, row, "(vl-symbolp 'a 'b)");
}

// D8-AUTOCAD-LISP-0367: "vl-symbol-value, which returns the value currently bound to a symbol, equivalent to eval but without invoking the evaluator."
// Clauses: the value bound to a user variable (integer, real, string, list) is returned unevaluated and equals what eval of the symbol gives; PI is the
// circle constant; T gives T; nil gives nil; an unbound symbol gives nil; after a new assignment the new value is seen; a user function is returned as a
// function value; a non-symbol is refused; exactly one argument.
// Oracle (definition): (vl-symbol-value 'PI) is 3.14159265358979 (the circle constant, pi = 3.141592653589793); (vl-symbol-value 't) is T; after
// (setq q 42), (vl-symbol-value 'q) is 42; a list holding a call, (setq f '(+ 1 2)), comes back as the list (+ 1 2), not 3.
D8_EXTRA_TEST(Sq16ScriptLisp0367VlSymbolValue) {
  Interp in;
  const char* row = "LISP-0367 vl-symbol-value";
  ExpectReal(in, row, "(vl-symbol-value 'pi)", 3.141592653589793, 1e-13);
  ExpectReal(in, row, "(vl-symbol-value 'PI)", 3.141592653589793, 1e-13);
  ExpectT(in, row, "(vl-symbol-value 't)");
  ExpectNil(in, row, "(vl-symbol-value nil)");
  ExpectNil(in, row, "(vl-symbol-value 'never-set-sym)");
  Run(in, "(setq q 42 r 2.5 s \"str\" l '(1 2 3) f '(+ 1 2))");
  ExpectInt(in, row, "(vl-symbol-value 'q)", 42);
  ExpectReal(in, row, "(vl-symbol-value 'r)", 2.5, 1e-15);
  ExpectStr(in, row, "(vl-symbol-value 's)", "str");
  ExpectPrinted(in, row, "(vl-symbol-value 'l)", "(1 2 3)");
  ExpectPrinted(in, row, "(vl-symbol-value 'f)", "(+ 1 2)");           // the value, not the result of evaluating it
  ExpectT(in, row, "(equal (vl-symbol-value 'l) (eval 'l))");
  ExpectT(in, row, "(equal (vl-symbol-value 'q) (eval 'q))");
  Run(in, "(setq q 43)");
  ExpectInt(in, row, "(vl-symbol-value 'q)", 43);
  Run(in, "(setq nm 'q)");
  ExpectInt(in, row, "(vl-symbol-value nm)", 43);                     // the argument is evaluated: nm holds the symbol Q
  Run(in, "(defun myfun5 (x) (* 2 x))");
  ExpectPrinted(in, row, "(type (vl-symbol-value 'myfun5))", "USUBR");
  ExpectInt(in, row, "(apply (vl-symbol-value 'myfun5) '(4))", 8);
  ExpectError(in, row, "(vl-symbol-value 5)");
  ExpectError(in, row, "(vl-symbol-value \"q\")");
  ExpectError(in, row, "(vl-symbol-value '(q))");
  ExpectErrorHas(in, row, "(vl-symbol-value)", "too few");
  ExpectError(in, row, "(vl-symbol-value 'q 'r)");
}

// D8-AUTOCAD-LISP-0310: "vl-bb-set, which assigns any non-function value to a variable in the shared blackboard namespace and returns that value."
// D8-AUTOCAD-LISP-0309: "vl-bb-ref, which returns the value of a variable stored in the shared blackboard namespace visible to all namespaces."
// Clauses: vl-bb-set returns the value it stored (number, real, string, list, nil); vl-bb-ref returns it; a name never set gives nil; a second set
// replaces; the blackboard is separate from ordinary variables (a variable of the same name is neither read nor changed); it is shared by every
// interpreter (namespace) in the process; a function value is refused; a non-symbol name and a wrong argument count are refused.
// Oracle (definition): after (vl-bb-set 'foobar "Root toot toot"), (vl-bb-ref 'foobar) gives the same string in the same and in a second namespace.
D8_EXTRA_TEST(Sq16ScriptLisp0310Vlbbset) {
  Interp in, other;
  const char* row = "LISP-0310 vl-bb-set";
  ExpectStr(in, row, "(vl-bb-set 'sq16bb1 \"Root toot toot\")", "Root toot toot");
  ExpectStr(in, row, "(vl-bb-ref 'sq16bb1)", "Root toot toot");
  ExpectStr(other, row, "(vl-bb-ref 'sq16bb1)", "Root toot toot");      // a second namespace sees it
  ExpectInt(in, row, "(vl-bb-set 'sq16bb2 17)", 17);
  ExpectInt(other, row, "(vl-bb-ref 'sq16bb2)", 17);
  ExpectReal(in, row, "(vl-bb-set 'sq16bb3 2.5)", 2.5, 1e-15);
  ExpectReal(other, row, "(vl-bb-ref 'sq16bb3)", 2.5, 1e-15);
  ExpectPrinted(in, row, "(vl-bb-set 'sq16bb4 '(1 (2 3) \"x\"))", "(1 (2 3) \"x\")");
  ExpectPrinted(other, row, "(vl-bb-ref 'sq16bb4)", "(1 (2 3) \"x\")");
  ExpectInt(in, row, "(vl-bb-set 'sq16bb2 18)", 18);                    // replaces the earlier value
  ExpectInt(other, row, "(vl-bb-ref 'sq16bb2)", 18);
  ExpectInt(in, row, "(vl-bb-set 'sq16bb5 (+ 20 1))", 21);              // the value argument is evaluated
  ExpectInt(other, row, "(vl-bb-ref 'sq16bb5)", 21);
  ExpectNil(in, row, "(vl-bb-set 'sq16bb6 nil)");
  ExpectNil(other, row, "(vl-bb-ref 'sq16bb6)");
  // The blackboard is not the ordinary variable of the same name.
  Run(in, "(setq sq16bb2 -5)");
  ExpectInt(in, row, "sq16bb2", -5);
  ExpectInt(other, row, "(vl-bb-ref 'sq16bb2)", 18);
  ExpectInt(in, row, "(vl-bb-set 'sq16bb7 1)", 1);
  ExpectNil(in, row, "(boundp 'sq16bb7)");
  ExpectError(in, row, "(vl-bb-set 'sq16bb8 (lambda (x) x))");
  ExpectError(in, row, "(vl-bb-set 'sq16bb8 car)");
  ExpectNil(other, row, "(vl-bb-ref 'sq16bb8)");                        // nothing was stored
  ExpectError(in, row, "(vl-bb-set 5 1)");
  ExpectError(in, row, "(vl-bb-set \"sq16bb9\" 1)");
  ExpectError(in, row, "(vl-bb-set 'sq16bb9)");
  ExpectError(in, row, "(vl-bb-set 'sq16bb9 1 2)");
}

D8_EXTRA_TEST(Sq16ScriptLisp0309Vlbbref) {
  Interp in, other;
  const char* row = "LISP-0309 vl-bb-ref";
  Run(in, "(vl-bb-set 'sq16bc1 \"x\")");
  ExpectStr(in, row, "(vl-bb-ref 'sq16bc1)", "x");
  ExpectStr(other, row, "(vl-bb-ref 'sq16bc1)", "x");
  ExpectNil(in, row, "(vl-bb-ref 'sq16bc-never-set)");                   // never set: nil
  ExpectNil(other, row, "(vl-bb-ref 'sq16bc-never-set)");
  Run(other, "(vl-bb-set 'sq16bc1 \"y\")");
  ExpectStr(in, row, "(vl-bb-ref 'sq16bc1)", "y");                       // a change made in the other namespace is seen here
  Run(in, "(vl-bb-set 'sq16bc2 '(7 8))");
  ExpectPrinted(other, row, "(vl-bb-ref 'sq16bc2)", "(7 8)");
  Run(in, "(setq sq16bc3 100)");
  ExpectNil(in, row, "(vl-bb-ref 'sq16bc3)");                           // an ordinary variable is not on the blackboard
  ExpectNil(other, row, "(vl-bb-ref 'sq16bc3)");
  Run(in, "(setq nm 'sq16bc1)");
  ExpectStr(in, row, "(vl-bb-ref nm)", "y");                             // the name argument is evaluated
  ExpectError(in, row, "(vl-bb-ref 5)");
  ExpectError(in, row, "(vl-bb-ref \"sq16bc1\")");
  ExpectErrorHas(in, row, "(vl-bb-ref)", "too few");
  ExpectError(in, row, "(vl-bb-ref 'sq16bc1 'x)");
}

// D8-AUTOCAD-LISP-0277: "snvalid, which checks whether a string is a valid symbol-table name, with an optional flag controlling whether an embedded
// vertical bar (not first or last) is allowed."
// Clauses: names of letters, digits and $ - _ are valid; each of the characters < > / \ " : ; ? * , = ` makes a name invalid wherever it stands; the
// empty string is invalid; a vertical bar is invalid unless the flag is 1 and the bar is neither the first nor the last character; flag 0 and nil
// keep the bar invalid; a non-string and a wrong argument count are refused.
// Oracle (definition): (snvalid "Wall_1") T; (snvalid "Wall<1") nil; (snvalid "a|b" 1) T; (snvalid "a|b") nil.
D8_EXTRA_TEST(Sq16ScriptLisp0277Snvalid) {
  Interp in;
  const char* row = "LISP-0277 snvalid";
  ExpectT(in, row, "(snvalid \"Wall_1\")");
  ExpectT(in, row, "(snvalid \"A\")");
  ExpectT(in, row, "(snvalid \"0\")");
  ExpectT(in, row, "(snvalid \"a-b\")");
  ExpectT(in, row, "(snvalid \"a$b\")");
  ExpectT(in, row, "(snvalid \"$0$_x-Y_9\")");
  ExpectNil(in, row, "(snvalid \"\")");
  ExpectNil(in, row, "(snvalid \"Wall<1\")");
  ExpectT(in, row, "(snvalid \"Wall 1\")");                                // a space is allowed
  ExpectT(in, row, "(snvalid \"a~b!c(d)e[f]\")");
  // At most 255 characters.
  ExpectT(in, row, "(snvalid \"" + std::string(255, 'a') + "\")");
  ExpectNil(in, row, "(snvalid \"" + std::string(256, 'a') + "\")");
  // Control characters (below 32 and 127) are not allowed in a name; the characters next to them are.
  ExpectNil(in, row, "(snvalid (strcat \"ab\" (chr 1) \"c\"))");
  ExpectNil(in, row, "(snvalid (strcat \"ab\" (chr 31) \"c\"))");
  ExpectNil(in, row, "(snvalid (strcat \"ab\" (chr 127) \"c\"))");
  ExpectT(in, row, "(snvalid (strcat \"ab\" (chr 32) \"c\"))");
  ExpectT(in, row, "(snvalid (strcat \"ab\" (chr 126) \"c\"))");
  const char* bad[] = {"<", ">", "/", "\\\\", "\\\"", ":", ";", "?", "*", ",", "=", "`"};
  for (const char* b : bad) {
    const std::string c = b;
    ExpectNil(in, row, "(snvalid \"ab" + c + "cd\")");   // inside
    ExpectNil(in, row, "(snvalid \"" + c + "abcd\")");   // first
    ExpectNil(in, row, "(snvalid \"abcd" + c + "\")");   // last
    ExpectNil(in, row, "(snvalid \"ab" + c + "cd\" 1)"); // the bar flag does not excuse these
  }
  ExpectNil(in, row, "(snvalid \"a|b\")");
  ExpectT(in, row, "(snvalid \"a|b\" 1)");
  ExpectT(in, row, "(snvalid \"ab|cd|ef\" 1)");
  ExpectNil(in, row, "(snvalid \"a|b\" 0)");
  ExpectNil(in, row, "(snvalid \"a|b\" nil)");
  ExpectNil(in, row, "(snvalid \"|ab\" 1)");     // first
  ExpectNil(in, row, "(snvalid \"ab|\" 1)");     // last
  ExpectNil(in, row, "(snvalid \"|\" 1)");
  ExpectNil(in, row, "(snvalid \"|ab\")");
  ExpectNil(in, row, "(snvalid \"ab|\")");
  ExpectT(in, row, "(snvalid \"ab\" 1)");        // the flag changes nothing for a name without a bar
  ExpectError(in, row, "(snvalid 5)");
  ExpectError(in, row, "(snvalid nil)");
  ExpectError(in, row, "(snvalid 'abc)");
  ExpectErrorHas(in, row, "(snvalid)", "too few");
  ExpectError(in, row, "(snvalid \"a\" 1 2)");
}

// D8-AUTOCAD-LISP-0331: "vl-filename-directory, which returns the directory part of a file name (accepting / or \ as separators, no existence check),
// returning an empty string when there is no path."
// Clauses: the text before the last separator is returned, with either separator and a mixture; the file need not exist; a name without a separator
// (also an empty one) gives ""; a trailing separator gives the path without it; only the last separator counts (deeper paths); a non-string and a wrong
// argument count are refused. File names are upper case on Windows and as typed elsewhere (see Fc).
// Oracle (definition of the directory part): "c:\acadwin\template.txt" -> "c:\acadwin"; "c:/a/b/c.d" -> "c:/a/b"; "template.txt" -> "".
D8_EXTRA_TEST(Sq16ScriptLisp0331FilenameDirectory) {
  Interp in;
  const char* row = "LISP-0331 vl-filename-directory";
  ExpectStr(in, row, "(vl-filename-directory \"c:\\\\acadwin\\\\template.txt\")", Fc("c:\\acadwin"));
  ExpectStr(in, row, "(vl-filename-directory \"c:/a/b/c.d\")", Fc("c:/a/b"));
  ExpectStr(in, row, "(vl-filename-directory \"a/b\\\\c.txt\")", Fc("a/b"));       // mixed: the last separator is a backslash
  ExpectStr(in, row, "(vl-filename-directory \"a\\\\b/c.txt\")", Fc("a\\b"));      // mixed: the last separator is a slash
  ExpectStr(in, row, "(vl-filename-directory \"dir/sub/file\")", Fc("dir/sub"));
  ExpectStr(in, row, "(vl-filename-directory \"dir/file.tar.gz\")", Fc("dir"));
  ExpectStr(in, row, "(vl-filename-directory \"x\\\\y\\\\\")", Fc("x\\y"));         // a trailing separator
  ExpectStr(in, row, "(vl-filename-directory \"no/such/dir/at/all.zzz\")", Fc("no/such/dir/at"));   // no existence check
  ExpectStr(in, row, "(vl-filename-directory \"/file.txt\")", Fc("/"));            // a name in the root: the root itself
  ExpectStr(in, row, "(vl-filename-directory \"template.txt\")", "");
  ExpectStr(in, row, "(vl-filename-directory \"\")", "");
  ExpectStr(in, row, "(vl-filename-directory \"noextension\")", "");
  ExpectStr(in, row, "(vl-filename-directory \"a.b.c\")", "");
  ExpectError(in, row, "(vl-filename-directory 5)");
  ExpectError(in, row, "(vl-filename-directory nil)");
  ExpectErrorHas(in, row, "(vl-filename-directory)", "too few");
  ExpectError(in, row, "(vl-filename-directory \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0142: "(defun-q-list-ref 'function), returning the argument list and body of a defun-q-created function as a list structure, or nil
// when the symbol is not such a list."
// Clauses: the result is the parameter list followed by the body forms, unevaluated; local names follow the slash inside the parameter list; no
// parameters give the empty list (nil) as first element; an empty body gives only the parameter list; a symbol that is unbound, a variable holding data
// or a built-in gives nil; a non-symbol and a wrong argument count are refused.
// Oracle (definition): after (defun-q my-startup (x) (print (list x))), the result is ((X) (PRINT (LIST X))).
D8_EXTRA_TEST(Sq16ScriptLisp0142DefunQListRef) {
  Interp in;
  const char* row = "LISP-0142 defun-q-list-ref";
  Run(in, "(defun-q my-startup (x) (print (list x)))");
  ExpectPrinted(in, row, "(defun-q-list-ref 'my-startup)", "((X) (PRINT (LIST X)))");
  Run(in, "(defun-q two (a b / t1 t2) (setq t1 a) (+ t1 b))");
  ExpectPrinted(in, row, "(defun-q-list-ref 'two)", "((A B / T1 T2) (SETQ T1 A) (+ T1 B))");
  Run(in, "(defun-q noargs () 7)");
  ExpectPrinted(in, row, "(defun-q-list-ref 'noargs)", "(nil 7)");
  Run(in, "(defun-q nobody (z))");
  ExpectPrinted(in, row, "(defun-q-list-ref 'nobody)", "((Z))");
  Run(in, "(defun-q onlylocal (/ v) (setq v 1))");
  ExpectPrinted(in, row, "(defun-q-list-ref 'onlylocal)", "((/ V) (SETQ V 1))");
  ExpectInt(in, row, "(length (defun-q-list-ref 'two))", 3);
  ExpectPrinted(in, row, "(car (defun-q-list-ref 'two))", "(A B / T1 T2)");
  ExpectNil(in, row, "(defun-q-list-ref 'never-defined-fn)");
  Run(in, "(setq datavar 5 listvar '((x) x))");
  ExpectNil(in, row, "(defun-q-list-ref 'datavar)");
  ExpectNil(in, row, "(defun-q-list-ref 'listvar)");
  ExpectNil(in, row, "(defun-q-list-ref 'car)");
  Run(in, "(setq nm 'my-startup)");
  ExpectPrinted(in, row, "(defun-q-list-ref nm)", "((X) (PRINT (LIST X)))");   // the argument is evaluated
  ExpectError(in, row, "(defun-q-list-ref 5)");
  ExpectError(in, row, "(defun-q-list-ref \"my-startup\")");
  ExpectErrorHas(in, row, "(defun-q-list-ref)", "too few");
  ExpectError(in, row, "(defun-q-list-ref 'a 'b)");
}

// D8-AUTOCAD-LISP-0143: "(defun-q-list-set 'sym list), defining a symbol as a function from a list of argument list plus body expressions, which allows
// appending one function's body onto another and returns the symbol."
// Clauses: the symbol is returned; the function exists afterwards with the given parameters and body (the last body form is its value); several body
// forms run in order; locals after the slash are local; an existing function is replaced; the list from defun-q-list-ref of two functions can be
// appended (the second body after the first); a list that does not start with a parameter list, an empty list, a non-symbol and a wrong argument count
// are refused.
// Oracle (definition): (defun-q-list-set 'foo '((x) x)) returns FOO and (foo 3) is 3; with bar = ((x) (setq side x)), foo + bar's body gives a function
// that, called with 3, sets side to 3 and returns 3.
D8_EXTRA_TEST(Sq16ScriptLisp0143DefunQListSet) {
  Interp in;
  const char* row = "LISP-0143 defun-q-list-set";
  ExpectPrinted(in, row, "(defun-q-list-set 'foo '((x) x))", "FOO");
  ExpectInt(in, row, "(foo 3)", 3);
  ExpectInt(in, row, "(foo -8)", -8);
  ExpectPrinted(in, row, "(defun-q-list-set 'adder '((a b) (setq tmp (+ a b)) (* tmp 10)))", "ADDER");
  ExpectInt(in, row, "(adder 2 3)", 50);                                // the last body form is the value
  ExpectInt(in, row, "tmp", 5);                                         // the earlier form ran
  ExpectPrinted(in, row, "(defun-q-list-ref 'adder)", "((A B) (SETQ TMP (+ A B)) (* TMP 10))");
  // Locals after the slash do not leak.
  Run(in, "(setq loc 99)");
  Run(in, "(defun-q-list-set 'withlocal '((v / loc) (setq loc (* v 2)) loc))");
  ExpectInt(in, row, "(withlocal 4)", 8);
  ExpectInt(in, row, "loc", 99);
  // A function without parameters.
  ExpectPrinted(in, row, "(defun-q-list-set 'seven '(nil 7))", "SEVEN");
  ExpectInt(in, row, "(seven)", 7);
  // Appending one function's body onto another's.
  Run(in, "(defun-q bar (x) (setq side x))");
  Run(in, "(setq side 0)");
  ExpectPrinted(in, row, "(defun-q-list-set 'foo (append (defun-q-list-ref 'foo) (cdr (defun-q-list-ref 'bar))))", "FOO");
  ExpectInt(in, row, "(foo 3)", 3);
  ExpectInt(in, row, "side", 3);
  ExpectPrinted(in, row, "(defun-q-list-ref 'foo)", "((X) X (SETQ SIDE X))");
  // Replaced, not merged.
  Run(in, "(defun-q-list-set 'foo '((y) (* y y)))");
  ExpectInt(in, row, "(foo 5)", 25);
  Run(in, "(setq nm 'viaVar)");
  ExpectPrinted(in, row, "(defun-q-list-set nm '((q) q))", "VIAVAR");
  ExpectInt(in, row, "(viavar 6)", 6);
  ExpectError(in, row, "(defun-q-list-set 'bad1 '())");
  ExpectErrorHas(in, row, "(defun-q-list-set 'bad2 '(5 6))", "starts with the parameter list");
  ExpectError(in, row, "(defun-q-list-set 'bad3 5)");
  ExpectError(in, row, "(defun-q-list-set 5 '((x) x))");
  ExpectError(in, row, "(defun-q-list-set \"bad4\" '((x) x))");
  ExpectError(in, row, "(defun-q-list-set 'bad5)");
  ExpectError(in, row, "(defun-q-list-set 'car '((x) x))");                    // a built-in function is not replaced
  ExpectError(in, row, "(defun-q-list-set 'bad6 '((x) x) 1)");
  ExpectNil(in, row, "(defun-q-list-ref 'bad1)");                       // the refusals defined nothing
  ExpectNil(in, row, "(defun-q-list-ref 'bad2)");
}

// D8-AUTOCAD-LISP-0145: "defun to define a named function with a parameter list, optional / local-variable names (first duplicate wins) and body
// expressions, returning the last expression's value, with empty parentheses required when there are no parameters."
// Clauses: defun returns the function name; arguments bind to the parameters in order (sub 10 3 = 7); the value is the last body expression; a name after
// the slash is local (a global of the same name is untouched, nothing leaks); a parameter is local too; missing arguments are nil; too many arguments are
// refused; with several equal names the first one counts; an empty parameter list () defines a function of no arguments; a definition without a
// parameter list is refused; recursion works; globals set inside are global.
// Oracle (definition): (addtwo 2 3) is 5; (sub 10 3) is 7; fact 5 = 120; (f 4) with local tmp = (* 4 2) = 8 while the global tmp stays 99.
D8_EXTRA_TEST(Sq16ScriptLisp0145Defun) {
  Interp in;
  const char* row = "LISP-0145 defun";
  ExpectPrinted(in, row, "(defun addtwo (x y) (+ x y))", "ADDTWO");
  ExpectInt(in, row, "(addtwo 2 3)", 5);
  ExpectInt(in, row, "(addtwo (+ 1 1) (* 3 1))", 5);                    // arguments are evaluated by the caller
  Run(in, "(defun sub (a b) (- a b))");
  ExpectInt(in, row, "(sub 10 3)", 7);                                  // in order
  ExpectInt(in, row, "(sub 3 10)", -7);
  Run(in, "(defun k (a) (setq z a) (* a 3))");
  ExpectInt(in, row, "(k 2)", 6);                                       // the last expression
  ExpectInt(in, row, "z", 2);                                           // the earlier one ran, and a global set inside is global
  // Locals and parameters do not leak and do not disturb globals of the same name.
  Run(in, "(setq tmp 99 x 1000)");
  Run(in, "(defun f (x / tmp) (setq tmp (* x 2)) tmp)");
  ExpectInt(in, row, "(f 4)", 8);
  ExpectInt(in, row, "tmp", 99);
  ExpectInt(in, row, "x", 1000);
  Run(in, "(defun g (p / onlyloc9) (setq onlyloc9 p) onlyloc9)");
  ExpectInt(in, row, "(g 5)", 5);
  ExpectNil(in, row, "(boundp 'onlyloc9)");
  ExpectNil(in, row, "(boundp 'p)");
  // The local starts out nil even when a global of that name exists.
  Run(in, "(defun h (/ tmp) tmp)");
  ExpectNil(in, row, "(h)");
  // Missing arguments are nil; extra arguments are refused.
  Run(in, "(defun two (a b) (list a b))");
  ExpectPrinted(in, row, "(two 1)", "(1 nil)");
  ExpectPrinted(in, row, "(two)", "(nil nil)");
  ExpectError(in, row, "(two 1 2 3)");
  // First duplicate wins.
  Run(in, "(defun dup (x x) x)");
  ExpectInt(in, row, "(dup 1 2)", 1);
  Run(in, "(defun dup2 (x / x) (if x x 'none))");
  ExpectInt(in, row, "(dup2 5)", 5);
  // No parameters: empty parentheses.
  ExpectPrinted(in, row, "(defun seven () 7)", "SEVEN");
  ExpectInt(in, row, "(seven)", 7);
  ExpectError(in, row, "(seven 1)");
  ExpectError(in, row, "(defun noparens 5)");
  ExpectErrorHas(in, row, "(defun noparens)", "name and a parameter list");
  ExpectError(in, row, "(noparens)");
  ExpectNil(in, row, "(progn (defun emptyfn ()) (emptyfn))");           // an empty body gives nil
  // Recursion and a body that calls other defuns.
  Run(in, "(defun fact (n) (if (<= n 1) 1 (* n (fact (1- n)))))");
  ExpectInt(in, row, "(fact 5)", 120);
  ExpectInt(in, row, "(fact 1)", 1);
  Run(in, "(defun twice (n) (addtwo n n))");
  ExpectInt(in, row, "(twice 21)", 42);
  // Redefinition replaces the earlier body.
  Run(in, "(defun addtwo (x y) (* x y))");
  ExpectInt(in, row, "(addtwo 2 3)", 6);
  // The name must be a symbol, and the special forms and built-in functions cannot be redefined (nothing is defined by the refused call).
  ExpectError(in, row, "(defun 5 (x) x)");
  ExpectError(in, row, "(defun \"strname\" (x) x)");
  ExpectError(in, row, "(defun nil (x) x)");
  for (const char* nm : {"quote", "setq", "if", "progn", "and", "or", "cond", "while", "repeat", "foreach", "vlax-for", "lambda", "defun", "defun-q", "function", "car", "strcat"}) {
    ExpectError(in, row, std::string("(defun ") + nm + " (x) x)");
  }
  ExpectInt(in, row, "(car '(7 8))", 7);                                // car is still the built-in
  ExpectInt(in, row, "(if T 4 5)", 4);                                  // and so is the special form if
  // A name starting c: is a command definition: the host is told once about it, and never about an ordinary function.
  std::vector<std::string> cmds;
  in.host.on_define_command = [&](const std::string& n) { cmds.push_back(n); };
  Run(in, "(defun plainfn () 1)");
  Report(cmds.empty(), row, "(defun plainfn () 1)", "no command registered", std::to_string(cmds.size()) + " registered");
  ExpectPrinted(in, row, "(defun c:zed () 7)", "C:ZED");
  Report(cmds.size() == 1 && cmds[0] == "c:zed", row, "(defun c:zed () 7)", "one registration of c:zed", std::to_string(cmds.size()) + " registered");
  ExpectInt(in, row, "(c:zed)", 7);
  Run(in, "(defun xc:zed () 7)");                                       // c: not at the start of the name: an ordinary function
  Report(cmds.size() == 1, row, "(defun xc:zed () 7)", "still one registration", std::to_string(cmds.size()) + " registered");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
