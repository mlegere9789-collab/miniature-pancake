// SQ19 script squad: the vlax-ldata-* functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): LISP data kept under a key
// in a named dictionary or on an object. One test per Parity Register row. Expected values come from the row statements and sketches (put returns the data, get
// returns what was put or the default, list gives the (key . data) pairs, delete answers T once, test is true for data that can be saved) and from the definition
// of the data types (numbers, strings, symbols and lists of them are plain data; functions, objects and files are not). Never from a run of the interpreter.
// Every test has negative controls (a missing key, another dictionary, a wrong type, a wrong argument count).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

#include <cstdio>
#include <filesystem>

namespace {

using namespace sq12;

// A host that knows the entities 11 to 19 (so that vlax-ename->vla-object gives objects for them).
void AttachEntities(Interp& in) {
  in.host.ent_get = [](long long id, std::vector<dino8::lisp::DxfItem>&) { return id >= 11 && id <= 19; };
}

// D8-AUTOCAD-LISP-0433 (narrowed): "vlax-ldata-put, taking a dictionary (a name or an entity), a key (a string), data and an optional private flag, stores LISP data
// under the key and returns the stored data; data that cannot be saved with a drawing is refused; the private flag is accepted and has no effect."
// Clauses: the return value is the data (a string, an integer, a real, a list, a nested list, a dotted pair, a symbol, nil, T); a second put with the same key replaces
// the data (the key compares without regard to letter case, the dictionary name too); other keys and other dictionaries are not touched; an entity name or an
// entity object is a dictionary of its own (the integer 7 and the integer 8 are different ones); a function (built-in or user), an object, an open file and a
// selection set are refused, also inside a list; a key that is not a string, a dictionary that is nil, a number of arguments below three or above four are errors.
// Oracle (the row sketch): (vlax-ldata-put "MYDICT" "k" '(1)) returns (1) and (vlax-ldata-get "MYDICT" "k") reads (1).
D8_EXTRA_TEST(Sq19ScriptLisp0433LdataPut) {
  Interp in;
  const char* row = "LISP-0433 vlax-ldata-put";
  ExpectPrinted(in, row, "(vlax-ldata-put \"MYDICT\" \"k\" '(1))", "(1)");
  ExpectPrinted(in, row, "(vlax-ldata-get \"MYDICT\" \"k\")", "(1)");
  ExpectStr(in, row, "(vlax-ldata-put \"MYDICT\" \"s\" \"text\")", "text");
  ExpectInt(in, row, "(vlax-ldata-put \"MYDICT\" \"i\" 42)", 42);
  ExpectReal(in, row, "(vlax-ldata-put \"MYDICT\" \"r\" 2.5)", 2.5, 0.0);
  ExpectPrinted(in, row, "(vlax-ldata-put \"MYDICT\" \"n\" '((1 2) (\"a\" 3.5)))", "((1 2) (\"a\" 3.5))");
  ExpectPrinted(in, row, "(vlax-ldata-put \"MYDICT\" \"d\" '(a . 5))", "(A . 5)");
  ExpectPrinted(in, row, "(vlax-ldata-put \"MYDICT\" \"y\" 'sym)", "SYM");
  ExpectT(in, row, "(vlax-ldata-put \"MYDICT\" \"t\" T)");
  ExpectNil(in, row, "(vlax-ldata-put \"MYDICT\" \"z\" nil)");
  // Reading back what was stored (the values are in the dictionary, not only returned).
  ExpectStr(in, row, "(vlax-ldata-get \"MYDICT\" \"s\")", "text");
  ExpectInt(in, row, "(vlax-ldata-get \"MYDICT\" \"i\")", 42);
  ExpectPrinted(in, row, "(vlax-ldata-get \"MYDICT\" \"n\")", "((1 2) (\"a\" 3.5))");
  ExpectPrinted(in, row, "(vlax-ldata-get \"MYDICT\" \"d\")", "(A . 5)");
  // Replace; case does not matter for the key or the dictionary name.
  ExpectInt(in, row, "(vlax-ldata-put \"MYDICT\" \"i\" 43)", 43);
  ExpectInt(in, row, "(vlax-ldata-get \"MYDICT\" \"i\")", 43);
  ExpectInt(in, row, "(vlax-ldata-put \"mydict\" \"I\" 44)", 44);
  ExpectInt(in, row, "(vlax-ldata-get \"MYDICT\" \"i\")", 44);
  ExpectInt(in, row, "(length (vlax-ldata-list \"MYDICT\"))", 9);                 // the keys k s i r n d y t z: replacing added none
  // Other keys and other dictionaries are untouched.
  ExpectStr(in, row, "(vlax-ldata-get \"MYDICT\" \"s\")", "text");
  ExpectInt(in, row, "(vlax-ldata-put \"OTHER\" \"i\" 1)", 1);
  ExpectInt(in, row, "(vlax-ldata-get \"MYDICT\" \"i\")", 44);
  ExpectInt(in, row, "(vlax-ldata-get \"OTHER\" \"i\")", 1);
  // Objects are dictionaries of their own.
  ExpectInt(in, row, "(vlax-ldata-put 7 \"i\" 7)", 7);
  ExpectInt(in, row, "(vlax-ldata-put 8 \"i\" 8)", 8);
  ExpectInt(in, row, "(vlax-ldata-get 7 \"i\")", 7);
  ExpectInt(in, row, "(vlax-ldata-get 8 \"i\")", 8);
  ExpectNil(in, row, "(vlax-ldata-get \"7\" \"i\")");                             // the name "7" is not the object 7
  // An entity object is the dictionary of its entity name.
  AttachEntities(in);
  ExpectInt(in, row, "(vlax-ldata-put 12 \"own\" 1)", 1);
  ExpectInt(in, row, "(vlax-ldata-get (vlax-ename->vla-object 12) \"own\")", 1);
  ExpectInt(in, row, "(vlax-ldata-put (vlax-ename->vla-object 13) \"own\" 2)", 2);
  ExpectInt(in, row, "(vlax-ldata-get 13 \"own\")", 2);
  ExpectInt(in, row, "(vlax-ldata-get 12 \"own\")", 1);                              // the entity 12 is not the entity 13
  ExpectError(in, row, "(vlax-ldata-put (vlax-get-acad-object) \"own\" 3)");        // the application object is no entity
  // The private flag is accepted and changes nothing.
  ExpectInt(in, row, "(vlax-ldata-put \"MYDICT\" \"p\" 5 T)", 5);
  ExpectInt(in, row, "(vlax-ldata-get \"MYDICT\" \"p\")", 5);
  // Data that cannot be saved.
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"f\" car)");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"f\" (lambda (x) x))");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"f\" (list 1 car))");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"f\" (vlax-get-acad-object))");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"f\" (ssadd))");
  ExpectNil(in, row, "(vlax-ldata-get \"MYDICT\" \"f\")");                        // nothing was stored by the refused calls
  // Wrong arguments.
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" 5 1)");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" 'k 1)");
  ExpectError(in, row, "(vlax-ldata-put nil \"k\" 1)");
  ExpectError(in, row, "(vlax-ldata-put \"\" \"k\" 1)");
  ExpectError(in, row, "(vlax-ldata-put 2.5 \"k\" 1)");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"k\")");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\")");
  ExpectError(in, row, "(vlax-ldata-put \"MYDICT\" \"k\" 1 nil 5)");
}

// D8-AUTOCAD-LISP-0431 (narrowed): "vlax-ldata-get, taking a dictionary (a name or an entity), a key, optional default data and an optional private flag, returning the
// data held under the key, or the default (nil when none is given) when the dictionary or the key does not exist; the private flag is accepted and has no effect."
// Clauses: what put stored is returned (also nil, T, a list); a key that is not there gives nil, or the default when given (a number, a string, a list); a
// dictionary that does not exist gives the default as well; a key that is there with the data nil gives nil, not the default; the key and the dictionary name
// compare without regard to letter case; an entity is a dictionary of its own; the private flag is accepted; a key that is not a string, a dictionary that is not a name or an
// entity, and a number of arguments below two or above four are errors.
// Oracle (the row sketch): put "x" under a key, get returns "x"; get a missing key with default 42 returns 42.
D8_EXTRA_TEST(Sq19ScriptLisp0431LdataGet) {
  Interp in;
  const char* row = "LISP-0431 vlax-ldata-get";
  Run(in, "(vlax-ldata-put \"D1\" \"key\" \"x\")");
  ExpectStr(in, row, "(vlax-ldata-get \"D1\" \"key\")", "x");
  ExpectStr(in, row, "(vlax-ldata-get \"D1\" \"key\" 42)", "x");                    // present: the default is not used
  ExpectNil(in, row, "(vlax-ldata-get \"D1\" \"missing\")");
  ExpectInt(in, row, "(vlax-ldata-get \"D1\" \"missing\" 42)", 42);
  ExpectStr(in, row, "(vlax-ldata-get \"D1\" \"missing\" \"dflt\")", "dflt");
  ExpectPrinted(in, row, "(vlax-ldata-get \"D1\" \"missing\" '(1 2))", "(1 2)");
  ExpectInt(in, row, "(vlax-ldata-get \"NoSuchDict\" \"key\" 7)", 7);               // a dictionary that does not exist
  ExpectNil(in, row, "(vlax-ldata-get \"NoSuchDict\" \"key\")");
  ExpectInt(in, row, "(vlax-ldata-get \"D2\" \"key\" 9)", 9);                        // a key of another dictionary
  Run(in, "(vlax-ldata-put \"D1\" \"nilkey\" nil)");
  ExpectNil(in, row, "(vlax-ldata-get \"D1\" \"nilkey\" 42)");                       // stored nil is data, not absence
  Run(in, "(vlax-ldata-put \"D1\" \"tkey\" T)");
  ExpectT(in, row, "(vlax-ldata-get \"D1\" \"tkey\" 42)");
  Run(in, "(vlax-ldata-put \"D1\" \"lst\" '((1 . 2) \"s\" 3.5))");
  ExpectPrinted(in, row, "(vlax-ldata-get \"D1\" \"lst\")", "((1 . 2) \"s\" 3.5)");
  ExpectStr(in, row, "(vlax-ldata-get \"d1\" \"KEY\")", "x");                       // letter case
  ExpectNil(in, row, "(vlax-ldata-get \"D1\" \"ke\")");                              // a prefix is not the key
  ExpectNil(in, row, "(vlax-ldata-get \"D1\" \"keys\")");
  ExpectNil(in, row, "(vlax-ldata-get \"D1\" \"\")");
  Run(in, "(vlax-ldata-put 12 \"key\" \"obj\")");
  ExpectStr(in, row, "(vlax-ldata-get 12 \"key\")", "obj");
  ExpectNil(in, row, "(vlax-ldata-get 13 \"key\")");
  AttachEntities(in);
  Run(in, "(vlax-ldata-put 14 \"key\" \"ent14\")");
  ExpectStr(in, row, "(vlax-ldata-get (vlax-ename->vla-object 14) \"key\")", "ent14");   // an entity object is the dictionary of its entity name
  ExpectNil(in, row, "(vlax-ldata-get (vlax-ename->vla-object 15) \"key\")");
  ExpectInt(in, row, "(vlax-ldata-get (vlax-ename->vla-object 15) \"key\" 6)", 6);
  ExpectError(in, row, "(vlax-ldata-get (vlax-get-acad-object) \"key\")");
  ExpectStr(in, row, "(vlax-ldata-get \"D1\" \"key\" nil T)", "x");                 // the private flag
  ExpectInt(in, row, "(vlax-ldata-get \"D1\" \"missing\" 5 T)", 5);
  ExpectError(in, row, "(vlax-ldata-get \"D1\" 5)");
  ExpectError(in, row, "(vlax-ldata-get \"D1\" 'key)");
  ExpectError(in, row, "(vlax-ldata-get nil \"key\")");
  ExpectError(in, row, "(vlax-ldata-get 'D1 \"key\")");
  ExpectError(in, row, "(vlax-ldata-get \"D1\")");
  ExpectError(in, row, "(vlax-ldata-get)");
  ExpectError(in, row, "(vlax-ldata-get \"D1\" \"key\" nil nil 5)");
}

// D8-AUTOCAD-LISP-0432 (narrowed): "(vlax-ldata-list dict [private]) returning an association list of (key . data) pairs for the data in a dictionary or on an
// object, nil when there is none; the private flag is accepted and has no effect."
// Clauses: one dotted pair per entry, the key as put and the data; in the order the keys were first put; a replaced key keeps its place; a deleted entry is gone;
// assoc finds an entry; another dictionary's entries are not listed; a dictionary with no entries and one that does not exist give nil; an entity lists its own;
// a dictionary that is not a name or an entity and a wrong argument count are errors.
// Oracle (the row sketch): put two keys, the list holds both pairs; delete one and it disappears.
D8_EXTRA_TEST(Sq19ScriptLisp0432LdataList) {
  Interp in;
  const char* row = "LISP-0432 vlax-ldata-list";
  ExpectNil(in, row, "(vlax-ldata-list \"D1\")");
  Run(in, "(vlax-ldata-put \"D1\" \"b\" 2)");
  Run(in, "(vlax-ldata-put \"D1\" \"a\" \"one\")");
  ExpectPrinted(in, row, "(vlax-ldata-list \"D1\")", "((\"b\" . 2) (\"a\" . \"one\"))");
  Run(in, "(vlax-ldata-put \"D1\" \"c\" '(1 2))");
  ExpectInt(in, row, "(length (vlax-ldata-list \"D1\"))", 3);
  ExpectPrinted(in, row, "(car (vlax-ldata-list \"D1\"))", "(\"b\" . 2)");
  ExpectPrinted(in, row, "(last (vlax-ldata-list \"D1\"))", "(\"c\" 1 2)");        // a pair whose second part is a list prints as a list
  ExpectInt(in, row, "(cdr (assoc \"b\" (vlax-ldata-list \"D1\")))", 2);
  ExpectStr(in, row, "(cdr (assoc \"a\" (vlax-ldata-list \"D1\")))", "one");
  Run(in, "(vlax-ldata-put \"D1\" \"B\" 20)");                                      // replaced (another letter case): same place, the first spelling
  ExpectPrinted(in, row, "(mapcar 'car (vlax-ldata-list \"D1\"))", "(\"b\" \"a\" \"c\")");
  ExpectInt(in, row, "(cdr (assoc \"b\" (vlax-ldata-list \"D1\")))", 20);
  Run(in, "(vlax-ldata-delete \"D1\" \"a\")");
  ExpectPrinted(in, row, "(mapcar 'car (vlax-ldata-list \"D1\"))", "(\"b\" \"c\")");
  Run(in, "(vlax-ldata-put \"D1\" \"a\" 0)");                                       // put again: last
  ExpectPrinted(in, row, "(mapcar 'car (vlax-ldata-list \"D1\"))", "(\"b\" \"c\" \"a\")");
  Run(in, "(vlax-ldata-put \"D2\" \"x\" 1)");
  ExpectPrinted(in, row, "(vlax-ldata-list \"D2\")", "((\"x\" . 1))");
  ExpectPrinted(in, row, "(vlax-ldata-list \"d2\")", "((\"x\" . 1))");
  ExpectNil(in, row, "(vlax-ldata-list \"D3\")");
  Run(in, "(vlax-ldata-delete \"D2\" \"x\")");
  ExpectNil(in, row, "(vlax-ldata-list \"D2\")");                                   // emptied
  Run(in, "(vlax-ldata-put 5 \"o\" 1)");
  ExpectPrinted(in, row, "(vlax-ldata-list 5)", "((\"o\" . 1))");
  ExpectNil(in, row, "(vlax-ldata-list 6)");
  ExpectPrinted(in, row, "(vlax-ldata-list 5 T)", "((\"o\" . 1))");                  // the private flag
  AttachEntities(in);
  Run(in, "(vlax-ldata-put 16 \"e\" 7)");
  ExpectPrinted(in, row, "(vlax-ldata-list (vlax-ename->vla-object 16))", "((\"e\" . 7))");   // an entity object is the dictionary of its entity name
  ExpectNil(in, row, "(vlax-ldata-list (vlax-ename->vla-object 17))");
  ExpectError(in, row, "(vlax-ldata-list (vlax-get-acad-object))");
  // The pair of a key and nil data is the list (key), of a key and list data the list (key data...), as cons makes them.
  Run(in, "(vlax-ldata-put \"D4\" \"n\" nil)");
  Run(in, "(vlax-ldata-put \"D4\" \"l\" '((1 2) 3))");
  Run(in, "(vlax-ldata-put \"D4\" \"s\" \"str\")");
  ExpectPrinted(in, row, "(vlax-ldata-list \"D4\")", "((\"n\") (\"l\" (1 2) 3) (\"s\" . \"str\"))");
  ExpectPrinted(in, row, "(cdr (assoc \"l\" (vlax-ldata-list \"D4\")))", "((1 2) 3)");
  ExpectError(in, row, "(vlax-ldata-list nil)");
  ExpectError(in, row, "(vlax-ldata-list 'D1)");
  ExpectError(in, row, "(vlax-ldata-list 1.5)");
  ExpectError(in, row, "(vlax-ldata-list)");
  ExpectError(in, row, "(vlax-ldata-list \"D1\" T 1)");
}

// D8-AUTOCAD-LISP-0430 (narrowed): "(vlax-ldata-delete dict key [private]) removing the data stored under a key of a dictionary or object, returning T if deleted and nil
// if absent; the private flag is accepted and has no effect."
// Clauses: T for an entry that was there, and the entry is gone from get and list; the next delete of the same key is nil; other keys and other dictionaries are not
// touched; the key and dictionary name compare without regard to letter case; a dictionary or key that does not exist gives nil; an entity is a dictionary of its
// own; a key that is not a string, a dictionary that is not a name or an entity and a wrong argument count are errors.
// Oracle (the row sketch): put data under a key, delete returns T, a second delete returns nil.
D8_EXTRA_TEST(Sq19ScriptLisp0430LdataDelete) {
  Interp in;
  const char* row = "LISP-0430 vlax-ldata-delete";
  Run(in, "(vlax-ldata-put \"D1\" \"a\" 1)");
  Run(in, "(vlax-ldata-put \"D1\" \"b\" 2)");
  Run(in, "(vlax-ldata-put \"D2\" \"a\" 3)");
  ExpectT(in, row, "(vlax-ldata-delete \"D1\" \"a\")");
  ExpectNil(in, row, "(vlax-ldata-delete \"D1\" \"a\")");
  ExpectNil(in, row, "(vlax-ldata-get \"D1\" \"a\")");
  ExpectInt(in, row, "(vlax-ldata-get \"D1\" \"b\")", 2);                            // the other key is untouched
  ExpectInt(in, row, "(vlax-ldata-get \"D2\" \"a\")", 3);                            // the other dictionary too
  ExpectPrinted(in, row, "(vlax-ldata-list \"D1\")", "((\"b\" . 2))");
  ExpectT(in, row, "(vlax-ldata-delete \"d1\" \"B\")");                              // letter case
  ExpectNil(in, row, "(vlax-ldata-list \"D1\")");
  ExpectNil(in, row, "(vlax-ldata-delete \"D1\" \"b\")");                            // an emptied dictionary
  ExpectNil(in, row, "(vlax-ldata-delete \"NoSuchDict\" \"a\")");
  ExpectNil(in, row, "(vlax-ldata-delete \"D2\" \"nokey\")");
  ExpectNil(in, row, "(vlax-ldata-delete \"D2\" \"\")");
  Run(in, "(vlax-ldata-put \"D2\" \"b\" nil)");                                      // an entry holding nil is an entry
  ExpectT(in, row, "(vlax-ldata-delete \"D2\" \"b\")");
  ExpectInt(in, row, "(vlax-ldata-put \"D1\" \"a\" 9)", 9);                          // the key can be used again
  ExpectInt(in, row, "(vlax-ldata-get \"D1\" \"a\")", 9);
  Run(in, "(vlax-ldata-put 31 \"k\" 1)");
  ExpectNil(in, row, "(vlax-ldata-delete 32 \"k\")");
  ExpectT(in, row, "(vlax-ldata-delete 31 \"k\" T)");                                // the private flag
  AttachEntities(in);
  Run(in, "(vlax-ldata-put 18 \"k\" 1)");
  ExpectNil(in, row, "(vlax-ldata-delete (vlax-ename->vla-object 19) \"k\")");
  ExpectT(in, row, "(vlax-ldata-delete (vlax-ename->vla-object 18) \"k\")");          // an entity object is the dictionary of its entity name
  ExpectNil(in, row, "(vlax-ldata-get 18 \"k\")");
  ExpectError(in, row, "(vlax-ldata-delete (vlax-get-acad-object) \"k\")");
  ExpectNil(in, row, "(vlax-ldata-get 31 \"k\")");
  ExpectError(in, row, "(vlax-ldata-delete \"D1\" 5)");
  ExpectError(in, row, "(vlax-ldata-delete \"D1\" 'a)");
  ExpectError(in, row, "(vlax-ldata-delete nil \"a\")");
  ExpectError(in, row, "(vlax-ldata-delete \"D1\")");
  ExpectError(in, row, "(vlax-ldata-delete)");
  ExpectError(in, row, "(vlax-ldata-delete \"D1\" \"a\" nil 1)");
}

// D8-AUTOCAD-LISP-0434: "(vlax-ldata-test data) returning T when the value can survive being saved and restored across sessions and nil otherwise."
// Clauses: T for a string (also empty), an integer, a real, a symbol, T, nil, a list of such values, a nested list, a dotted pair; nil for a built-in function (car), a
// user function value, a VLA object, an open file, a selection set, and a list that holds any of those at any depth; a wrong argument count is an error.
// Oracle (the row sketch): T for a string and nil for a function.
D8_EXTRA_TEST(Sq19ScriptLisp0434LdataTest) {
  Interp in;
  const char* row = "LISP-0434 vlax-ldata-test";
  ExpectT(in, row, "(vlax-ldata-test \"text\")");
  ExpectT(in, row, "(vlax-ldata-test \"\")");
  ExpectT(in, row, "(vlax-ldata-test 42)");
  ExpectT(in, row, "(vlax-ldata-test -1.5)");
  ExpectT(in, row, "(vlax-ldata-test 'sym)");
  ExpectT(in, row, "(vlax-ldata-test T)");
  ExpectT(in, row, "(vlax-ldata-test nil)");
  ExpectT(in, row, "(vlax-ldata-test '(1 2 \"a\"))");
  ExpectT(in, row, "(vlax-ldata-test '((1 2) (3 (4 5))))");
  ExpectT(in, row, "(vlax-ldata-test '(a . 1))");
  ExpectT(in, row, "(vlax-ldata-test (list 1 nil T))");
  ExpectNil(in, row, "(vlax-ldata-test car)");
  ExpectNil(in, row, "(vlax-ldata-test (lambda (x) x))");
  Run(in, "(defun userfn (x) x)");
  ExpectNil(in, row, "(vlax-ldata-test userfn)");
  ExpectNil(in, row, "(vlax-ldata-test (vlax-get-acad-object))");
  ExpectNil(in, row, "(vlax-ldata-test (ssadd))");
  const std::string path = (std::filesystem::temp_directory_path() / "sq19_ldata_probe.txt").string();
  Run(in, "(setq fd (open \"" + path + "\" \"w\"))");
  ExpectNil(in, row, "(vlax-ldata-test fd)");
  Run(in, "(close fd)");
  std::error_code ec;
  std::filesystem::remove(path, ec);
  ExpectNil(in, row, "(vlax-ldata-test (list 1 car))");
  ExpectNil(in, row, "(vlax-ldata-test (list 1 (list 2 (list 3 (vlax-get-acad-object)))))");
  ExpectNil(in, row, "(vlax-ldata-test (list (lambda (x) x)))");
  ExpectNil(in, row, "(vlax-ldata-test (cons 1 car))");
  ExpectError(in, row, "(vlax-ldata-test)");
  ExpectError(in, row, "(vlax-ldata-test 1 2)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
