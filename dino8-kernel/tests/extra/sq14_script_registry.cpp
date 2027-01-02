// SQ14 script squad, the registry functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): vl-registry-write,
// vl-registry-read, vl-registry-delete and acet-reg-put, acet-reg-get, acet-reg-del. One test per Parity Register row. The runtime keeps its own key store
// (not the operating system's registry), so the rows are narrowed to that store (the operating-system registry is the separate rows D8-AUTOCAD-SPLIT-7604 and
// D8-AUTOCAD-SPLIT-7605). Expected values are worked out from the definition of a key tree with named values (keys and value names are not case-sensitive, as
// in the Windows registry; deleting a key that has subkeys is refused), never from a run of the interpreter.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;

// The AutoLISP string literal for the key HKEY_CURRENT_USER\Sq14\<tail> (each backslash is doubled inside the literal).
std::string K(const std::string& tail) { return "\"HKEY_CURRENT_USER\\\\Sq14\\\\" + tail + "\""; }
// A literal for the same key without the root, as the acet-reg functions take it.
std::string R(const std::string& tail) { return "\"Sq14\\\\" + tail + "\""; }

// D8-AUTOCAD-LISP-0349 (narrowed to the interpreter's own key store): "vl-registry-write creates a key and writes a value (the default value when no name is
// given, an empty string when no data is given), returns the data written or nil on failure, and refuses HKEY_USERS and HKEY_LOCAL_MACHINE."
// Clauses: the answer is the data written, as a string; the value is stored under the key (read back with vl-registry-read); an empty name or no name
// writes the key's default value, a name writes a separate value that leaves the default alone; no data gives "" (the answer is "" and the value reads back as
// "" rather than nil); a second write to the same value replaces it; key and value names are not case-sensitive; the roots HKEY_USERS and HKEY_LOCAL_MACHINE
// (also in lower case), an unknown root and a root alone are refused with nil and store nothing; HKEY_CLASSES_ROOT is accepted; a non-string key, name or
// data, no argument and four arguments are refused.
// Oracle: the key tree definition; every expected string is chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0349RegistryWrite) {
  Interp in;
  const char* row = "LISP-0349 vl-registry-write";
  const std::string k = K("W");
  ExpectNil(in, row, "(vl-registry-read " + k + ")");   // nothing there yet
  ExpectStr(in, row, "(vl-registry-write " + k + " \"\" \"test data\")", "test data");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "test data");
  // a named value is separate from the default value
  ExpectStr(in, row, "(vl-registry-write " + k + " \"Name1\" \"one\")", "one");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name1\")", "one");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "test data");
  ExpectStr(in, row, "(vl-registry-write " + k + " \"Name2\" \"two\")", "two");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name1\")", "one");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name2\")", "two");
  // replacing a value
  ExpectStr(in, row, "(vl-registry-write " + k + " \"Name1\" \"uno\")", "uno");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name1\")", "uno");
  // no name and no data: the default value becomes the empty string
  ExpectStr(in, row, "(vl-registry-write " + k + ")", "");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name2\")", "two");
  // a name without data: that value becomes ""; with nil as the name or the data it is the same as leaving them out
  ExpectStr(in, row, "(vl-registry-write " + k + " \"Name2\")", "");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name2\")", "");
  ExpectStr(in, row, "(vl-registry-write " + k + " nil \"via nil\")", "via nil");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "via nil");
  ExpectStr(in, row, "(vl-registry-write " + k + " \"Name3\" nil)", "");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name3\")", "");
  // text with spaces, backslashes and multi-byte characters is kept as it is
  ExpectStr(in, row, "(vl-registry-write " + k + " \"Path\" \"C:\\\\dir with space\\\\f\xC3\xA9.txt\")", "C:\\dir with space\\f\xC3\xA9.txt");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Path\")", "C:\\dir with space\\f\xC3\xA9.txt");
  // not case-sensitive for keys and value names
  ExpectStr(in, row, "(vl-registry-write \"hkey_current_user\\\\SQ14\\\\w\" \"NAME1\" \"upper\")", "upper");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"name1\")", "upper");
  // a deeper key, with the keys above it present as well (the key above can be written to and has its own values)
  ExpectStr(in, row, "(vl-registry-write " + K("W\\\\Sub\\\\Deep") + " \"\" \"deep\")", "deep");
  ExpectStr(in, row, "(vl-registry-read " + K("W\\\\Sub\\\\Deep") + ")", "deep");
  ExpectNil(in, row, "(vl-registry-read " + K("W\\\\Sub") + ")");   // created, but with no default value
  ExpectStr(in, row, "(vl-registry-write " + K("W\\\\Sub") + " \"\" \"mid\")", "mid");
  ExpectStr(in, row, "(vl-registry-read " + K("W\\\\Sub\\\\Deep") + ")", "deep");
  // another accepted root
  ExpectStr(in, row, "(vl-registry-write \"HKEY_CLASSES_ROOT\\\\Sq14\\\\W\" \"\" \"cr\")", "cr");
  ExpectStr(in, row, "(vl-registry-read \"HKEY_CLASSES_ROOT\\\\Sq14\\\\W\")", "cr");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "via nil");   // the other root is a different tree
  // refused roots: nil, and nothing is stored
  ExpectNil(in, row, "(vl-registry-write \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\W\" \"\" \"no\")");
  ExpectNil(in, row, "(vl-registry-read \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\W\")");
  ExpectNil(in, row, "(vl-registry-write \"hkey_local_machine\\\\Sq14\\\\W\" \"\" \"no\")");
  ExpectNil(in, row, "(vl-registry-write \"HKEY_USERS\\\\Sq14\\\\W\" \"\" \"no\")");
  ExpectNil(in, row, "(vl-registry-read \"HKEY_USERS\\\\Sq14\\\\W\")");
  ExpectNil(in, row, "(vl-registry-write \"HKEY_USERS\\\\Sq14\\\\W\")");
  ExpectNil(in, row, "(vl-registry-write \"NOTAROOT\\\\Sq14\\\\W\" \"\" \"no\")");
  ExpectNil(in, row, "(vl-registry-write \"HKEY_CURRENT_USER\" \"\" \"no\")");   // a root is not a key one can write to
  ExpectNil(in, row, "(vl-registry-write \"\" \"\" \"no\")");
  // refused arguments
  ExpectError(in, row, "(vl-registry-write 5 \"\" \"x\")");
  ExpectError(in, row, "(vl-registry-write " + k + " 5 \"x\")");
  ExpectError(in, row, "(vl-registry-write " + k + " \"n\" 5)");
  ExpectError(in, row, "(vl-registry-write)");
  ExpectError(in, row, "(vl-registry-write " + k + " \"n\" \"d\" \"extra\")");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "via nil");   // the refused calls changed nothing
}

// D8-AUTOCAD-LISP-0348 (narrowed to the interpreter's own key store): "vl-registry-read returns the string stored under a key and optional value name, or
// nil if it does not exist."
// Clauses: a key never written reads nil; the default value reads back what was written (also the empty string, which is not nil); a named value reads back
// its own text and not the default's; an unknown value name of an existing key reads nil; a key that only exists because a subkey was written has no default
// value (nil); a key whose name is a prefix of another key is a different key; keys are not case-sensitive; the answer is a string; after a delete it reads nil
// again; a non-string key or name, no argument and three arguments are refused.
// Oracle: the key tree definition; the texts are chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0348RegistryRead) {
  Interp in;
  const char* row = "LISP-0348 vl-registry-read";
  const std::string k = K("R");
  ExpectNil(in, row, "(vl-registry-read " + k + ")");
  ExpectNil(in, row, "(vl-registry-read " + k + " \"Name\")");
  Run(in, "(vl-registry-write " + k + " \"\" \"test data\")");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "test data");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"\")", "test data");   // the empty name is the default value
  ExpectNil(in, row, "(vl-registry-read " + k + " \"Name\")");   // another value of that key
  Run(in, "(vl-registry-write " + k + " \"Name\" \"named\")");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Name\")", "named");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "test data");
  ExpectStr(in, row, "(vl-registry-read " + k + " nil)", "test data");   // nil as the name is the default value as well
  ExpectNil(in, row, "(vl-registry-read " + k + " \"Nam\")");   // a prefix of a value name is another name
  ExpectNil(in, row, "(vl-registry-read " + k + " \"Names\")");
  // empty text is a value
  Run(in, "(vl-registry-write " + k + " \"Empty\" \"\")");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"Empty\")", "");
  // keys that are not the key
  ExpectNil(in, row, "(vl-registry-read " + K("R2") + ")");   // R is a prefix of R2: a different key
  ExpectNil(in, row, "(vl-registry-read " + K("") + ")");   // the parent
  ExpectNil(in, row, "(vl-registry-read " + K("R\\\\Child") + ")");   // a child that was never written
  // a key made only by writing below it has no default value of its own
  Run(in, "(vl-registry-write " + K("R\\\\Child\\\\Leaf") + " \"\" \"leaf\")");
  ExpectNil(in, row, "(vl-registry-read " + K("R\\\\Child") + ")");
  ExpectStr(in, row, "(vl-registry-read " + K("R\\\\Child\\\\Leaf") + ")", "leaf");
  ExpectNil(in, row, "(vl-registry-read " + K("R\\\\Child\\\\Lea") + ")");
  // not case-sensitive
  ExpectStr(in, row, "(vl-registry-read \"hkey_current_user\\\\SQ14\\\\r\" \"NAME\")", "named");
  // a trailing backslash names the same key
  ExpectStr(in, row, "(vl-registry-read \"HKEY_CURRENT_USER\\\\Sq14\\\\R\\\\\" \"Name\")", "named");
  // a refused root
  ExpectNil(in, row, "(vl-registry-read \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\R\")");
  // after deleting
  Run(in, "(vl-registry-delete " + k + " \"Name\")");
  ExpectNil(in, row, "(vl-registry-read " + k + " \"Name\")");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "test data");
  ExpectError(in, row, "(vl-registry-read 5)");
  ExpectError(in, row, "(vl-registry-read " + k + " 5)");
  ExpectError(in, row, "(vl-registry-read)");
  ExpectError(in, row, "(vl-registry-read " + k + " \"a\" \"b\")");
}

// D8-AUTOCAD-LISP-0346 (narrowed to the interpreter's own key store): "vl-registry-delete deletes a named value from a key, or deletes the whole key with all
// its values if no value name is supplied, returns T on success, and is unable to remove a key containing subkeys."
// Clauses: with a name only that value goes (T) and the other values and the key stay; deleting the same value again, or an unknown value, gives nil; without
// a name the key and all its values go (T) and every later read gives nil; a missing key gives nil; a key with a subkey is not removed (nil) and it, its
// values and the subkey all stay; once the subkey is removed the parent can be; a key whose name merely starts like another (R and R-x, R x, R2) is not a
// subkey of it; an empty value name deletes the default value only, nil as the name is no name and removes the key; a non-string key or name, no argument and three arguments are refused.
// Oracle: the key tree definition; trees are built by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0346RegistryDelete) {
  Interp in;
  const char* row = "LISP-0346 vl-registry-delete";
  const std::string k = K("D");
  ExpectNil(in, row, "(vl-registry-delete " + k + ")");   // nothing to delete
  ExpectNil(in, row, "(vl-registry-delete " + k + " \"Name\")");
  Run(in, "(vl-registry-write " + k + " \"\" \"dflt\")");
  Run(in, "(vl-registry-write " + k + " \"A\" \"a\")");
  Run(in, "(vl-registry-write " + k + " \"B\" \"b\")");
  ExpectT(in, row, "(vl-registry-delete " + k + " \"A\")");
  ExpectNil(in, row, "(vl-registry-read " + k + " \"A\")");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"B\")", "b");
  ExpectStr(in, row, "(vl-registry-read " + k + ")", "dflt");
  ExpectNil(in, row, "(vl-registry-delete " + k + " \"A\")");   // already gone
  ExpectNil(in, row, "(vl-registry-delete " + k + " \"Zzz\")");   // never there
  ExpectT(in, row, "(vl-registry-delete " + k + " \"\")");   // the default value
  ExpectNil(in, row, "(vl-registry-read " + k + ")");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"B\")", "b");
  // the whole key (nil as the name is no name)
  Run(in, "(vl-registry-write " + k + " \"\" \"dflt\")");
  ExpectT(in, row, "(vl-registry-delete " + k + " nil)");
  ExpectNil(in, row, "(vl-registry-read " + k + " \"B\")");
  ExpectNil(in, row, "(vl-registry-read " + k + ")");
  ExpectNil(in, row, "(vl-registry-delete " + k + ")");   // and it is gone for good
  // a key with subkeys
  Run(in, "(vl-registry-write " + k + " \"V\" \"parent value\")");
  Run(in, "(vl-registry-write " + K("D\\\\Kid") + " \"V\" \"kid value\")");
  Run(in, "(vl-registry-write " + K("D-x") + " \"V\" \"dash\")");   // sorts between D and D\\Kid in a plain text order
  ExpectNil(in, row, "(vl-registry-delete " + k + ")");
  ExpectStr(in, row, "(vl-registry-read " + k + " \"V\")", "parent value");
  ExpectStr(in, row, "(vl-registry-read " + K("D\\\\Kid") + " \"V\")", "kid value");
  ExpectT(in, row, "(vl-registry-delete " + k + " \"V\")");   // a value can still go while subkeys exist
  ExpectT(in, row, "(vl-registry-delete " + K("D\\\\Kid") + ")");
  ExpectT(in, row, "(vl-registry-delete " + k + ")");   // the parent is free now
  // keys created on the way down: D\X\Y\Z makes D, D\X and D\X\Y subkey-bearing
  Run(in, "(vl-registry-write " + K("D\\\\X\\\\Y\\\\Z") + " \"V\" \"z\")");
  ExpectNil(in, row, "(vl-registry-delete " + K("D") + ")");
  ExpectNil(in, row, "(vl-registry-delete " + K("D\\\\X") + ")");
  ExpectNil(in, row, "(vl-registry-delete " + K("D\\\\X\\\\Y") + ")");
  ExpectT(in, row, "(vl-registry-delete " + K("D\\\\X\\\\Y\\\\Z") + ")");
  ExpectT(in, row, "(vl-registry-delete " + K("D\\\\X\\\\Y") + ")");
  ExpectT(in, row, "(vl-registry-delete " + K("D\\\\X") + ")");
  ExpectT(in, row, "(vl-registry-delete " + K("D") + ")");
  // names that only begin alike are not subkeys: D, D-x, D x, D2 (all sort before D\ or after it in a plain text order)
  Run(in, "(vl-registry-write " + K("D") + " \"V\" \"d\")");
  Run(in, "(vl-registry-write " + K("D-x") + " \"V\" \"dash\")");
  Run(in, "(vl-registry-write " + K("D x") + " \"V\" \"space\")");
  Run(in, "(vl-registry-write " + K("D2") + " \"V\" \"two\")");
  Run(in, "(vl-registry-write " + K("D[") + " \"V\" \"bracket\")");   // '[' comes right before the backslash in the ASCII table
  Run(in, "(vl-registry-write " + K("D]") + " \"V\" \"bracket2\")");   // and ']' right after it
  ExpectT(in, row, "(vl-registry-delete " + K("D") + ")");
  ExpectStr(in, row, "(vl-registry-read " + K("D-x") + " \"V\")", "dash");
  ExpectStr(in, row, "(vl-registry-read " + K("D x") + " \"V\")", "space");
  ExpectStr(in, row, "(vl-registry-read " + K("D2") + " \"V\")", "two");
  ExpectStr(in, row, "(vl-registry-read " + K("D[") + " \"V\")", "bracket");
  ExpectStr(in, row, "(vl-registry-read " + K("D]") + " \"V\")", "bracket2");
  // not case-sensitive, trailing backslash
  ExpectT(in, row, "(vl-registry-delete \"hkey_current_user\\\\sq14\\\\d-X\\\\\")");
  ExpectNil(in, row, "(vl-registry-read " + K("D-x") + " \"V\")");
  // a refused root and wrong arguments
  ExpectNil(in, row, "(vl-registry-delete \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\D2\")");
  ExpectStr(in, row, "(vl-registry-read " + K("D2") + " \"V\")", "two");
  ExpectError(in, row, "(vl-registry-delete 5)");
  ExpectError(in, row, "(vl-registry-delete " + K("D2") + " 5)");
  ExpectError(in, row, "(vl-registry-delete)");
  ExpectError(in, row, "(vl-registry-delete " + K("D2") + " \"V\" \"x\")");
  ExpectStr(in, row, "(vl-registry-read " + K("D2") + " \"V\")", "two");
}

// D8-AUTOCAD-LISP-0532 (narrowed to the interpreter's own key store): "acet-reg-put writes a registry key or, when a value name and value are supplied,
// assigns that string value under the key, returning T on success."
// Clauses: with only a key it makes the key and answers T (the key can then be deleted, which proves it exists); with a name and a value the value is stored
// (read back with acet-reg-get) and the answer is T; an empty name is the key's default value; writing again replaces the value; other values and the default
// stay; a key without a root is below HKEY_CURRENT_USER (the same value is read by vl-registry-read on the full key); a key under a refused root
// (HKEY_LOCAL_MACHINE) answers nil and stores nothing; a name without a value, a non-string key, name or value, no argument and four arguments are refused.
// Oracle: the key tree definition; the texts are chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0532RegPut) {
  Interp in;
  const char* row = "LISP-0532 acet-reg-put";
  ExpectT(in, row, "(acet-reg-put " + R("P1") + ")");
  ExpectNil(in, row, "(acet-reg-get " + R("P1") + ")");   // a key without any value
  ExpectT(in, row, "(acet-reg-del " + R("P1") + ")");   // it exists, so it can be deleted
  ExpectNil(in, row, "(acet-reg-del " + R("P1") + ")");
  ExpectT(in, row, "(acet-reg-put " + R("P2") + " \"v\" \"1\")");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"v\")", "1");
  ExpectStr(in, row, "(vl-registry-read " + K("P2") + " \"v\")", "1");   // below HKEY_CURRENT_USER
  ExpectT(in, row, "(acet-reg-put " + R("P2") + " \"w\" \"two\")");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"v\")", "1");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"w\")", "two");
  ExpectT(in, row, "(acet-reg-put " + R("P2") + " \"v\" \"changed\")");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"v\")", "changed");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"w\")", "two");
  ExpectT(in, row, "(acet-reg-put " + R("P2") + " \"\" \"dflt\")");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + ")", "dflt");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"v\")", "changed");
  ExpectT(in, row, "(acet-reg-put " + R("P2") + " \"e\" \"\")");   // an empty value is still a value
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"e\")", "");
  // putting the key again does not remove what it holds
  ExpectT(in, row, "(acet-reg-put " + R("P2") + ")");
  ExpectStr(in, row, "(acet-reg-get " + R("P2") + " \"v\")", "changed");
  // a full key with a root is used as it is
  ExpectT(in, row, "(acet-reg-put " + K("P3") + " \"v\" \"full\")");
  ExpectStr(in, row, "(acet-reg-get " + R("P3") + " \"v\")", "full");
  ExpectStr(in, row, "(acet-reg-get " + K("P3") + " \"v\")", "full");
  // a refused root
  ExpectNil(in, row, "(acet-reg-put \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\P4\" \"v\" \"no\")");
  ExpectNil(in, row, "(acet-reg-get \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\P4\" \"v\")");
  ExpectNil(in, row, "(acet-reg-put \"HKEY_USERS\\\\Sq14\\\\P4\")");
  // refused arguments
  ExpectError(in, row, "(acet-reg-put " + R("P5") + " \"v\")");
  ExpectError(in, row, "(acet-reg-put 5)");
  ExpectError(in, row, "(acet-reg-put " + R("P5") + " 5 \"x\")");
  ExpectError(in, row, "(acet-reg-put " + R("P5") + " \"v\" 5)");
  ExpectError(in, row, "(acet-reg-put)");
  ExpectError(in, row, "(acet-reg-put " + R("P5") + " \"v\" \"x\" \"y\")");
  ExpectNil(in, row, "(acet-reg-get " + R("P5") + " \"v\")");
}

// D8-AUTOCAD-LISP-0529 (narrowed to the interpreter's own key store): "acet-reg-get reads a registry value for a key (and optional value name) and returns it
// as a string, or nil when the entry does not exist."
// Clauses: after (acet-reg-put key "v" "1") the answer for name v is the string "1"; an unknown name of that key, an unknown key and a key that only has
// subkeys give nil; without a name the default value is read (nil until one was put); an empty-text value reads as "" (not nil); names and keys are not
// case-sensitive; a key under a refused root gives nil; a non-string key or name, no argument and three arguments are refused.
// Oracle: the key tree definition; the texts are chosen by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0529RegGet) {
  Interp in;
  const char* row = "LISP-0529 acet-reg-get";
  ExpectNil(in, row, "(acet-reg-get " + R("G1") + " \"v\")");
  Run(in, "(acet-reg-put " + R("G1") + " \"v\" \"1\")");
  ExpectStr(in, row, "(acet-reg-get " + R("G1") + " \"v\")", "1");
  ExpectNil(in, row, "(acet-reg-get " + R("G1") + " \"nosuch\")");
  ExpectNil(in, row, "(acet-reg-get " + R("G1") + ")");   // no default value yet
  ExpectNil(in, row, "(acet-reg-get " + R("G1x") + " \"v\")");
  ExpectNil(in, row, "(acet-reg-get " + R("G") + " \"v\")");
  Run(in, "(acet-reg-put " + R("G1") + " \"\" \"dflt\")");
  ExpectStr(in, row, "(acet-reg-get " + R("G1") + ")", "dflt");
  ExpectStr(in, row, "(acet-reg-get " + R("G1") + " nil)", "dflt");
  ExpectStr(in, row, "(acet-reg-get " + R("G1") + " \"v\")", "1");
  Run(in, "(acet-reg-put " + R("G1") + " \"e\" \"\")");
  ExpectStr(in, row, "(acet-reg-get " + R("G1") + " \"e\")", "");
  // a key with only a subkey
  Run(in, "(acet-reg-put " + R("G2\\\\Sub") + " \"v\" \"sub\")");
  ExpectNil(in, row, "(acet-reg-get " + R("G2") + " \"v\")");
  ExpectNil(in, row, "(acet-reg-get " + R("G2") + ")");
  ExpectStr(in, row, "(acet-reg-get " + R("G2\\\\Sub") + " \"v\")", "sub");
  // not case-sensitive
  ExpectStr(in, row, "(acet-reg-get \"SQ14\\\\g1\" \"V\")", "1");
  // read and write meet through the full path, and other roots stay apart
  ExpectStr(in, row, "(acet-reg-get " + K("G1") + " \"v\")", "1");
  ExpectNil(in, row, "(acet-reg-get \"HKEY_CLASSES_ROOT\\\\Sq14\\\\G1\" \"v\")");
  ExpectNil(in, row, "(acet-reg-get \"HKEY_LOCAL_MACHINE\\\\Sq14\\\\G1\" \"v\")");
  ExpectError(in, row, "(acet-reg-get 5)");
  ExpectError(in, row, "(acet-reg-get " + R("G1") + " 5)");
  ExpectError(in, row, "(acet-reg-get)");
  ExpectError(in, row, "(acet-reg-get " + R("G1") + " \"v\" \"x\")");
}

// D8-AUTOCAD-LISP-0528 (narrowed to the interpreter's own key store): "acet-reg-del deletes a registry key (never its subkeys) or, when a value name is
// supplied, only that named value, returning T on success."
// Clauses: with a name only that value goes (T) and the key, its other values and its default stay; the same value again, or an unknown value, answers nil;
// without a name the key and all its values go (T) and it reads nil afterwards; a missing key answers nil; a key that has a subkey is not deleted (nil), and
// it, its values and the subkey stay; a key whose name only begins like another is not a subkey; a non-string key or name, no argument and three arguments
// are refused.
// Oracle: the key tree definition; trees are built by the test.
D8_EXTRA_TEST(Sq14ScriptLisp0528RegDel) {
  Interp in;
  const char* row = "LISP-0528 acet-reg-del";
  ExpectNil(in, row, "(acet-reg-del " + R("E1") + ")");
  ExpectNil(in, row, "(acet-reg-del " + R("E1") + " \"v\")");
  Run(in, "(acet-reg-put " + R("E1") + " \"v\" \"1\")");
  Run(in, "(acet-reg-put " + R("E1") + " \"w\" \"2\")");
  Run(in, "(acet-reg-put " + R("E1") + " \"\" \"dflt\")");
  ExpectT(in, row, "(acet-reg-del " + R("E1") + " \"v\")");
  ExpectNil(in, row, "(acet-reg-get " + R("E1") + " \"v\")");
  ExpectStr(in, row, "(acet-reg-get " + R("E1") + " \"w\")", "2");
  ExpectStr(in, row, "(acet-reg-get " + R("E1") + ")", "dflt");
  ExpectNil(in, row, "(acet-reg-del " + R("E1") + " \"v\")");
  ExpectNil(in, row, "(acet-reg-del " + R("E1") + " \"nosuch\")");
  ExpectStr(in, row, "(acet-reg-get " + R("E1") + " \"w\")", "2");   // the key is still there
  ExpectT(in, row, "(acet-reg-del " + R("E1") + " \"\")");   // the default value
  ExpectNil(in, row, "(acet-reg-get " + R("E1") + ")");
  ExpectStr(in, row, "(acet-reg-get " + R("E1") + " \"w\")", "2");
  ExpectT(in, row, "(acet-reg-del " + R("E1") + ")");
  ExpectNil(in, row, "(acet-reg-get " + R("E1") + " \"w\")");
  ExpectNil(in, row, "(acet-reg-del " + R("E1") + ")");
  // a key with a subkey
  Run(in, "(acet-reg-put " + R("E2") + " \"v\" \"parent\")");
  Run(in, "(acet-reg-put " + R("E2\\\\Kid") + " \"v\" \"kid\")");
  ExpectNil(in, row, "(acet-reg-del " + R("E2") + ")");
  ExpectStr(in, row, "(acet-reg-get " + R("E2") + " \"v\")", "parent");
  ExpectStr(in, row, "(acet-reg-get " + R("E2\\\\Kid") + " \"v\")", "kid");
  ExpectT(in, row, "(acet-reg-del " + R("E2\\\\Kid") + ")");
  ExpectT(in, row, "(acet-reg-del " + R("E2") + ")");
  ExpectNil(in, row, "(acet-reg-get " + R("E2") + " \"v\")");
  // similar names are not subkeys
  Run(in, "(acet-reg-put " + R("E3") + " \"v\" \"e3\")");
  Run(in, "(acet-reg-put " + R("E3-b") + " \"v\" \"dash\")");
  Run(in, "(acet-reg-put " + R("E3 b") + " \"v\" \"space\")");
  Run(in, "(acet-reg-put " + R("E3[") + " \"v\" \"bracket\")");
  ExpectT(in, row, "(acet-reg-del " + R("E3") + ")");
  ExpectStr(in, row, "(acet-reg-get " + R("E3-b") + " \"v\")", "dash");
  ExpectStr(in, row, "(acet-reg-get " + R("E3 b") + " \"v\")", "space");
  ExpectStr(in, row, "(acet-reg-get " + R("E3[") + " \"v\")", "bracket");
  ExpectError(in, row, "(acet-reg-del 5)");
  ExpectError(in, row, "(acet-reg-del " + R("E3-b") + " 5)");
  ExpectError(in, row, "(acet-reg-del)");
  ExpectError(in, row, "(acet-reg-del " + R("E3-b") + " \"v\" \"x\")");
  ExpectStr(in, row, "(acet-reg-get " + R("E3-b") + " \"v\")", "dash");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
