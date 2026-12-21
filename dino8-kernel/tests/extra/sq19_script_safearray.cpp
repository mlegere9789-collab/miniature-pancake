// SQ19 script squad: the safearray functions of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): vlax-make-safearray and the
// vlax-safearray-* family. One test per Parity Register row. Expected values come from the row statements, from the COM VARTYPE numbering (the vlax-vb constants
// are the VARTYPE codes of the public wtypes.h list: I2 = 2, I4 = 3, R4 = 4, R8 = 5, BSTR = 8, DISPATCH = 9, BOOL = 11, VARIANT = 12), from the IEEE 754 binary32
// rounding of 0.1 (13421773 * 2^-27) and from the row-major layout written out by hand (the first index selects the outer list). Never from a run of the
// interpreter. Every test has negative controls (a wrong type, a wrong index, a wrong argument count).
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {

using namespace sq12;

// A safearray value (the Vla value that holds one).
void ExpectSafearray(Interp& in, const char* row, const std::string& expr) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && o.v.t == Value::T::Vla && o.v.sa != nullptr, row, expr, "a safearray", Show(o));
}

// D8-AUTOCAD-LISP-0436: "(vlax-make-safearray type '(lbound . ubound) ...) creating a typed array of up to 16 dimensions with the vlax-vb type constants, with
// elements initialized to zero, empty string, :vlax-false, nil or an empty variant according to type."
// Clauses: the constants vlax-vbInteger 2, vlax-vbLong 3, vlax-vbSingle 4, vlax-vbDouble 5, vlax-vbString 8, vlax-vbObject 9, vlax-vbBoolean 11, vlax-vbVariant 12;
// the result is a safearray (type SAFEARRAY); one bounds pair per dimension, each of two integers with lbound <= ubound (equal is one element, negative
// bounds are allowed), any number of dimensions from 1 to 16 and 17 refused; the element count is the product of (ubound - lbound + 1); the initial element is
// the integer 0 for Integer and Long, the real 0.0 for Single and Double, "" for String, :vlax-false for Boolean, nil for Object and for an empty Variant; a
// type that is not one of the eight, a missing bounds pair, a bounds pair that is not a dotted pair of integers, and a request for more than 262144 elements
// are refused.
// Oracle (the statement and the VARTYPE numbering): the element lists printed by hand; the counts are products of the bounds written in the test.
D8_EXTRA_TEST(Sq19ScriptLisp0436MakeSafearray) {
  Interp in;
  const char* row = "LISP-0436 vlax-make-safearray";
  ExpectInt(in, row, "vlax-vbInteger", 2);
  ExpectInt(in, row, "vlax-vbLong", 3);
  ExpectInt(in, row, "vlax-vbSingle", 4);
  ExpectInt(in, row, "vlax-vbDouble", 5);
  ExpectInt(in, row, "vlax-vbString", 8);
  ExpectInt(in, row, "vlax-vbObject", 9);
  ExpectInt(in, row, "vlax-vbBoolean", 11);
  ExpectInt(in, row, "vlax-vbVariant", 12);
  ExpectInt(in, row, "vlax-vbEmpty", 0);                                              // the other variant type codes of the same list
  ExpectInt(in, row, "vlax-vbNull", 1);
  ExpectInt(in, row, "vlax-vbCurrency", 6);
  ExpectInt(in, row, "vlax-vbDate", 7);
  ExpectInt(in, row, "vlax-vbError", 10);
  ExpectInt(in, row, "vlax-vbDataObject", 13);
  ExpectInt(in, row, "vlax-vbDecimal", 14);
  ExpectInt(in, row, "vlax-vbByte", 17);
  ExpectInt(in, row, "vlax-vbArray", 8192);
  ExpectPrinted(in, row, ":vlax-true", ":VLAX-TRUE");                                  // the two boolean constants evaluate to themselves
  ExpectPrinted(in, row, ":vlax-false", ":VLAX-FALSE");
  ExpectNil(in, row, ":vlax-maybe");                                                    // any other name is an unbound symbol
  ExpectSafearray(in, row, "(vlax-make-safearray vlax-vbDouble '(0 . 2))");
  ExpectPrinted(in, row, "(type (vlax-make-safearray vlax-vbDouble '(0 . 2)))", "SAFEARRAY");
  ExpectPrinted(in, row, "(type (list 1))", "LIST");
  // Initial elements by type (the lists are the whole array, so the element count is checked too).
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(0 . 2)))", "(0 0 0)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbLong '(5 . 6)))", "(0 0)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbSingle '(0 . 1)))", "(0.0 0.0)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbDouble '(0 . 2)))", "(0.0 0.0 0.0)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbString '(1 . 2)))", "(\"\" \"\")");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbBoolean '(0 . 1)))", "(:VLAX-FALSE :VLAX-FALSE)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbObject '(0 . 1)))", "(nil nil)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbVariant '(0 . 1)))", "(nil nil)");
  ExpectT(in, row, "(= (car (vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(0 . 1)))) 0)");
  ExpectT(in, row, "(eq (type (car (vlax-safearray->list (vlax-make-safearray vlax-vbDouble '(0 . 1))))) 'REAL)");
  ExpectT(in, row, "(eq (type (car (vlax-safearray->list (vlax-make-safearray vlax-vbLong '(0 . 1))))) 'INT)");
  // The element type is kept (the code the call was given).
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbInteger '(0 . 1)))", 2);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbLong '(0 . 1)))", 3);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbSingle '(0 . 1)))", 4);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbDouble '(0 . 1)))", 5);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbString '(0 . 1)))", 8);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbObject '(0 . 1)))", 9);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbBoolean '(0 . 1)))", 11);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbVariant '(0 . 1)))", 12);
  // Bounds: the element count, one element for equal bounds, negative bounds, two dimensions.
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(3 . 3)))", "(0)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(-2 . 1)))", "(0 0 0 0)");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(1 . 2) '(0 . 2)))", "((0 0 0) (0 0 0))");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(0 . 2) '(7 . 7)))", "((0) (0) (0))");
  // Sixteen dimensions are accepted, seventeen refused.
  ExpectSafearray(in, row, "(progn (setq args (list vlax-vbInteger)) (repeat 16 (setq args (append args (list (cons 0 1))))) (apply 'vlax-make-safearray args))");
  ExpectInt(in, row, "(vlax-safearray-get-dim (apply 'vlax-make-safearray args))", 16);
  ExpectError(in, row, "(progn (setq args (append args (list (cons 0 1)))) (apply 'vlax-make-safearray args))");
  // Refusals.
  ExpectError(in, row, "(vlax-make-safearray)");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble)");                    // no bounds pair
  ExpectError(in, row, "(vlax-make-safearray \"double\" '(0 . 2))");              // the type is not an integer
  ExpectError(in, row, "(vlax-make-safearray 5.0 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray 0 '(0 . 2))");                       // not one of the eight types
  ExpectError(in, row, "(vlax-make-safearray 1 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray 6 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray 10 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray 13 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray 17 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray 8192 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray -5 '(0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0 2))");            // a list, not a dotted pair
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0 . 2.0))");        // the bounds are integers
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0.0 . 2))");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0 . \"2\"))");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble 2)");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble nil)");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(2 . 1))");          // upper bound below the lower
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0 . 2) '(1 . 0))");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0 . 99999999))");     // more than 262144 elements
  ExpectError(in, row, "(vlax-make-safearray vlax-vbDouble '(0 . 5000) '(0 . 5000))");
  ExpectError(in, row, "(vlax-make-safearray vlax-vbBoolean '(0 . 511) '(0 . 512))");   // 512 x 513 = 262656
  ExpectError(in, row, "(vlax-make-safearray vlax-vbBoolean '(0 . 262144))");           // 262145 elements
  ExpectInt(in, row, "(vlax-safearray-get-u-bound (vlax-make-safearray vlax-vbBoolean '(0 . 511) '(0 . 511)) 2)", 511);   // 512 x 512 = 262144 is the limit
  ExpectInt(in, row, "(vlax-safearray-get-u-bound (vlax-make-safearray vlax-vbBoolean '(0 . 262143)) 1)", 262143);
  ExpectError(in, row, "(vlax-make-safearray nil '(0 . 2))");
}

// D8-AUTOCAD-LISP-0447: "vlax-safearray->list, which converts a safearray into a list of its elements, producing nested lists for multi-dimensional arrays and real
// numbers for double arrays."
// Clauses: a one-dimensional array gives a flat list in index order (lower bound first); a double array gives reals (an integer stored becomes a real); two and
// three dimensions give nested lists with the first dimension as the outer list; the list has one entry per element; the array is not changed by the call;
// an argument that is not a safearray (a list, nil, a number, a string) is refused, as are no argument and two arguments.
// Oracle (the statement and the row sketch): double array filled with 100 100 0 gives (100.0 100.0 0.0); 2 x 2 strings give (("a" "b") ("c" "d")); a 2 x 3
// integer array filled by hand with 10..60 in row order gives ((10 20 30) (40 50 60)); the element put at index (1 0) of a 2 x 2 array lands second list, first place.
D8_EXTRA_TEST(Sq19ScriptLisp0447SafearrayToList) {
  Interp in;
  const char* row = "LISP-0447 vlax-safearray->list";
  Run(in, "(setq d (vlax-make-safearray vlax-vbDouble '(0 . 2)))");
  Run(in, "(vlax-safearray-fill d '(100 100 0))");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(100.0 100.0 0.0)");
  ExpectT(in, row, "(eq (type (car (vlax-safearray->list d))) 'REAL)");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(100.0 100.0 0.0)");       // unchanged by the first call
  Run(in, "(setq m (vlax-make-safearray vlax-vbString '(0 . 1) '(0 . 1)))");
  Run(in, "(vlax-safearray-fill m '((\"a\" \"b\") (\"c\" \"d\")))");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((\"a\" \"b\") (\"c\" \"d\"))");
  Run(in, "(setq r (vlax-make-safearray vlax-vbInteger '(1 . 2) '(0 . 2)))");
  Run(in, "(vlax-safearray-fill r '((10 20 30) (40 50 60)))");
  ExpectPrinted(in, row, "(vlax-safearray->list r)", "((10 20 30) (40 50 60))");
  ExpectInt(in, row, "(length (vlax-safearray->list r))", 2);
  ExpectInt(in, row, "(length (car (vlax-safearray->list r)))", 3);
  Run(in, "(setq p (vlax-make-safearray vlax-vbString '(0 . 1) '(0 . 1)))");
  Run(in, "(vlax-safearray-put-element p 1 0 \"x\")");
  ExpectPrinted(in, row, "(vlax-safearray->list p)", "((\"\" \"\") (\"x\" \"\"))");
  Run(in, "(setq c (vlax-make-safearray vlax-vbInteger '(0 . 1) '(0 . 1) '(0 . 1)))");
  Run(in, "(vlax-safearray-fill c '(((1 2) (3 4)) ((5 6) (7 8))))");
  ExpectPrinted(in, row, "(vlax-safearray->list c)", "(((1 2) (3 4)) ((5 6) (7 8)))");
  ExpectPrinted(in, row, "(vlax-safearray->list (vlax-make-safearray vlax-vbInteger '(0 . 0)))", "(0)");
  ExpectError(in, row, "(vlax-safearray->list '(1 2 3))");
  ExpectError(in, row, "(vlax-safearray->list nil)");
  ExpectError(in, row, "(vlax-safearray->list 5)");
  ExpectError(in, row, "(vlax-safearray->list \"abc\")");
  ExpectError(in, row, "(vlax-safearray->list (vlax-get-acad-object))");
  ExpectError(in, row, "(vlax-safearray->list)");
  ExpectError(in, row, "(vlax-safearray->list d d)");
}

// D8-AUTOCAD-LISP-0448: "vlax-safearray-fill, which stores a quoted list of values into a safearray (a list of lists for multiple dimensions), leaving elements
// untouched if fewer values than elements are given, and returning the array."
// Clauses: values go in index order from the lower bound; the array is returned (the same array: eq); fewer values leave the later elements as they were, also for
// a missing last sublist and for a short sublist of a two-dimensional array; the values are converted to the element type (integers become reals in a double
// array; integers outside the 16-bit range of the Integer type or the 32-bit range of the Long type are refused); a value of the wrong kind for the type (a string in
// a double array, a real in an integer array, a number in a string array, anything but :vlax-true and :vlax-false in a boolean array), more values than
// elements (also in a sublist) and a list that is not nested deep enough for the dimensions are refused; the first argument must be a safearray, the second a
// list; an empty list (nil) changes nothing.
// Oracle (the row sketch): fill a 3-double array with (1 2 3), then with (-66): the list is (-66.0 2.0 3.0).
D8_EXTRA_TEST(Sq19ScriptLisp0448SafearrayFill) {
  Interp in;
  const char* row = "LISP-0448 vlax-safearray-fill";
  Run(in, "(setq d (vlax-make-safearray vlax-vbDouble '(0 . 2)))");
  ExpectT(in, row, "(eq (vlax-safearray-fill d '(1 2 3)) d)");
  ExpectNil(in, row, "(eq d (vlax-make-safearray vlax-vbDouble '(0 . 2)))");             // another array of the same kind is not the same array
  ExpectNil(in, row, "(equal d (vlax-make-safearray vlax-vbDouble '(0 . 2)))");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(1.0 2.0 3.0)");
  Run(in, "(vlax-safearray-fill d '(-66))");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(-66.0 2.0 3.0)");
  Run(in, "(vlax-safearray-fill d '(7.5 8.25))");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(7.5 8.25 3.0)");
  Run(in, "(vlax-safearray-fill d nil)");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(7.5 8.25 3.0)");
  // Two dimensions: a missing last sublist and a short sublist leave the rest alone.
  Run(in, "(setq m (vlax-make-safearray vlax-vbInteger '(1 . 2) '(1 . 3)))");
  Run(in, "(vlax-safearray-fill m '((1 2 3) (4 5 6)))");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((1 2 3) (4 5 6))");
  Run(in, "(vlax-safearray-fill m '((9)))");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((9 2 3) (4 5 6))");
  Run(in, "(vlax-safearray-fill m '(nil (7 8)))");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((9 2 3) (7 8 6))");
  // Strings and booleans.
  Run(in, "(setq s (vlax-make-safearray vlax-vbString '(0 . 1)))");
  Run(in, "(vlax-safearray-fill s '(\"p\" \"q\"))");
  ExpectPrinted(in, row, "(vlax-safearray->list s)", "(\"p\" \"q\")");
  Run(in, "(setq b (vlax-make-safearray vlax-vbBoolean '(0 . 1)))");
  Run(in, "(vlax-safearray-fill b '(:vlax-true))");
  ExpectPrinted(in, row, "(vlax-safearray->list b)", "(:VLAX-TRUE :VLAX-FALSE)");
  Run(in, "(setq v (vlax-make-safearray vlax-vbVariant '(0 . 2)))");
  Run(in, "(vlax-safearray-fill v '(1 \"two\" (3 4)))");
  ExpectPrinted(in, row, "(vlax-safearray->list v)", "(1 \"two\" (3 4))");
  // The single type rounds to 32 bits: 0.1 is 13421773 * 2^-27 = 0.100000001490116119384765625 (IEEE 754 binary32), a double keeps 0.1.
  Run(in, "(setq f (vlax-make-safearray vlax-vbSingle '(0 . 0)))");
  Run(in, "(vlax-safearray-fill f '(0.1))");
  ExpectReal(in, row, "(car (vlax-safearray->list f))", 0.100000001490116119384765625, 1e-15);
  Run(in, "(setq e (vlax-make-safearray vlax-vbDouble '(0 . 0)))");
  Run(in, "(vlax-safearray-fill e '(0.1))");
  ExpectReal(in, row, "(car (vlax-safearray->list e))", 0.1, 1e-15);
  // The integer types: the 16-bit and 32-bit ranges (the sizes of the COM types the codes name), no reals, objects only in object arrays.
  Run(in, "(setq i (vlax-make-safearray vlax-vbInteger '(0 . 1)))");
  Run(in, "(vlax-safearray-fill i '(32767 -32768))");
  ExpectPrinted(in, row, "(vlax-safearray->list i)", "(32767 -32768)");
  ExpectError(in, row, "(vlax-safearray-fill i '(32768))");
  ExpectError(in, row, "(vlax-safearray-fill i '(-32769))");
  Run(in, "(setq l (vlax-make-safearray vlax-vbLong '(0 . 1)))");
  Run(in, "(vlax-safearray-fill l '(2147483647 -2147483648))");
  ExpectPrinted(in, row, "(vlax-safearray->list l)", "(2147483647 -2147483648)");
  ExpectError(in, row, "(vlax-safearray-fill l '(2147483648))");
  ExpectError(in, row, "(vlax-safearray-fill l '(-2147483649))");
  ExpectError(in, row, "(vlax-safearray-fill l '(1.0))");
  Run(in, "(setq o (vlax-make-safearray vlax-vbObject '(0 . 1)))");
  Run(in, "(vlax-safearray-fill o (list (vlax-get-acad-object) nil))");
  ExpectT(in, row, "(eq (type (car (vlax-safearray->list o))) 'VLA-OBJECT)");
  ExpectNil(in, row, "(cadr (vlax-safearray->list o))");
  ExpectError(in, row, "(vlax-safearray-fill o '(5))");
  ExpectError(in, row, "(vlax-safearray-fill o '(\"obj\"))");
  Run(in, "(vlax-safearray-fill b '(:vlax-false :vlax-true))");
  ExpectPrinted(in, row, "(vlax-safearray->list b)", "(:VLAX-FALSE :VLAX-TRUE)");
  ExpectError(in, row, "(vlax-safearray-fill b '(nil))");
  ExpectError(in, row, "(vlax-safearray-fill b '(0))");
  Run(in, "(vlax-safearray-fill f '(3))");                                          // an integer becomes a real in a single array
  ExpectReal(in, row, "(car (vlax-safearray->list f))", 3.0, 0.0);
  ExpectError(in, row, "(vlax-safearray-fill f '(\"3\"))");
  // Refusals.
  ExpectError(in, row, "(vlax-safearray-fill d '(\"x\"))");                     // a string in a double array
  ExpectError(in, row, "(vlax-safearray-fill m '((1.5)))");                       // a real in an integer array
  ExpectError(in, row, "(vlax-safearray-fill s '(1))");                           // a number in a string array
  ExpectError(in, row, "(vlax-safearray-fill b '(T))");                           // a boolean array takes only :vlax-true / :vlax-false
  ExpectError(in, row, "(vlax-safearray-fill d '(1 2 3 4))");                     // more values than elements
  ExpectError(in, row, "(vlax-safearray-fill m '((1 2 3 4)))");                   // more than a row holds
  ExpectError(in, row, "(vlax-safearray-fill m '((1) (2) (3)))");                 // more rows than the array has
  ExpectError(in, row, "(vlax-safearray-fill m '(1 2))");                         // the sublists are missing
  ExpectError(in, row, "(vlax-safearray-fill d 5)");                              // the values are not a list
  ExpectError(in, row, "(vlax-safearray-fill '(1 2 3) '(1 2 3))");                // the array is not a safearray
  ExpectError(in, row, "(vlax-safearray-fill nil '(1))");
  ExpectError(in, row, "(vlax-safearray-fill (vlax-get-acad-object) '(1))");
  ExpectError(in, row, "(vlax-safearray-fill d)");
  ExpectError(in, row, "(vlax-safearray-fill d '(1) '(2))");
}

// D8-AUTOCAD-LISP-0449: "vlax-safearray-get-dim, which returns the number of dimensions of a safearray and signals an error if the argument is not a safearray."
// Clauses: one bounds pair gives 1, two give 2, three give 3, sixteen give 16; the count does not depend on the element type or on the bounds; an integer, a
// real, a string, a list, nil, T and a non-array VLA object are refused, and so are no argument and two arguments.
// Oracle (the statement and the row sketch): the number of bounds pairs written in the make call.
D8_EXTRA_TEST(Sq19ScriptLisp0449SafearrayGetDim) {
  Interp in;
  const char* row = "LISP-0449 vlax-safearray-get-dim";
  ExpectInt(in, row, "(vlax-safearray-get-dim (vlax-make-safearray vlax-vbDouble '(0 . 2)))", 1);
  ExpectInt(in, row, "(vlax-safearray-get-dim (vlax-make-safearray vlax-vbString '(1 . 2) '(1 . 3)))", 2);
  ExpectInt(in, row, "(vlax-safearray-get-dim (vlax-make-safearray vlax-vbInteger '(1 . 1) '(0 . 5) '(-1 . 1)))", 3);
  ExpectInt(in, row, "(vlax-safearray-get-dim (vlax-make-safearray vlax-vbVariant '(5 . 5)))", 1);
  Run(in, "(setq args (list vlax-vbDouble))");
  Run(in, "(repeat 16 (setq args (append args (list (cons 0 1)))))");
  ExpectInt(in, row, "(vlax-safearray-get-dim (apply 'vlax-make-safearray args))", 16);
  ExpectInt(in, row, "(vlax-safearray-get-dim (vlax-make-safearray vlax-vbBoolean '(0 . 1) '(0 . 1) '(0 . 1) '(0 . 1)))", 4);
  ExpectError(in, row, "(vlax-safearray-get-dim 2)");
  ExpectError(in, row, "(vlax-safearray-get-dim 2.0)");
  ExpectError(in, row, "(vlax-safearray-get-dim \"array\")");
  ExpectError(in, row, "(vlax-safearray-get-dim '(0 1 2))");
  ExpectError(in, row, "(vlax-safearray-get-dim nil)");
  ExpectError(in, row, "(vlax-safearray-get-dim T)");
  ExpectError(in, row, "(vlax-safearray-get-dim (vlax-get-acad-object))");
  ExpectError(in, row, "(vlax-safearray-get-dim)");
  ExpectError(in, row, "(vlax-safearray-get-dim (vlax-make-safearray vlax-vbDouble '(0 . 2)) 1)");
}

// D8-AUTOCAD-LISP-0450: "vlax-safearray-get-element, which returns the element at the given index (one index per dimension) of a safearray."
// Clauses: one integer index per dimension, each from its lower to its upper bound inclusive (index 1 of the 1-based string matrix, bounds with a negative lower
// bound, the first and the last element); the first index selects the outer list of the row-major layout; a new element reads as its initial value; an index just
// below the lower bound or just above the upper bound, a real index, a missing or an extra index, a non-safearray first argument, and no index at all are refused.
// Oracle (the row sketch and the layout): the 2 x 2 string matrix indexed from 1 and filled a b c d reads "b" at (1 2); a 2 x 3 integer array indexed (1..2, 0..2)
// filled 10 20 30 / 40 50 60 reads 30 at (1 2), 40 at (2 0), 50 at (2 1).
D8_EXTRA_TEST(Sq19ScriptLisp0450SafearrayGetElement) {
  Interp in;
  const char* row = "LISP-0450 vlax-safearray-get-element";
  Run(in, "(setq m (vlax-make-safearray vlax-vbString '(1 . 2) '(1 . 2)))");
  Run(in, "(vlax-safearray-fill m '((\"a\" \"b\") (\"c\" \"d\")))");
  ExpectStr(in, row, "(vlax-safearray-get-element m 1 2)", "b");
  ExpectStr(in, row, "(vlax-safearray-get-element m 1 1)", "a");
  ExpectStr(in, row, "(vlax-safearray-get-element m 2 1)", "c");
  ExpectStr(in, row, "(vlax-safearray-get-element m 2 2)", "d");
  Run(in, "(setq r (vlax-make-safearray vlax-vbInteger '(1 . 2) '(0 . 2)))");
  Run(in, "(vlax-safearray-fill r '((10 20 30) (40 50 60)))");
  ExpectInt(in, row, "(vlax-safearray-get-element r 1 2)", 30);
  ExpectInt(in, row, "(vlax-safearray-get-element r 2 0)", 40);
  ExpectInt(in, row, "(vlax-safearray-get-element r 2 1)", 50);
  ExpectInt(in, row, "(vlax-safearray-get-element r 1 0)", 10);
  ExpectInt(in, row, "(vlax-safearray-get-element r 2 2)", 60);
  // One dimension with a negative lower bound; a new array reads its initial values; a double array gives reals.
  Run(in, "(setq n (vlax-make-safearray vlax-vbDouble '(-2 . 1)))");
  ExpectReal(in, row, "(vlax-safearray-get-element n -2)", 0.0, 0.0);
  Run(in, "(vlax-safearray-fill n '(1 2 3 4))");
  ExpectReal(in, row, "(vlax-safearray-get-element n -2)", 1.0, 0.0);
  ExpectReal(in, row, "(vlax-safearray-get-element n -1)", 2.0, 0.0);
  ExpectReal(in, row, "(vlax-safearray-get-element n 0)", 3.0, 0.0);
  ExpectReal(in, row, "(vlax-safearray-get-element n 1)", 4.0, 0.0);
  ExpectNil(in, row, "(vlax-safearray-get-element (vlax-make-safearray vlax-vbObject '(0 . 1)) 1)");
  ExpectStr(in, row, "(vlax-safearray-get-element (vlax-make-safearray vlax-vbString '(0 . 1)) 0)", "");
  // Refusals.
  ExpectError(in, row, "(vlax-safearray-get-element m 0 1)");                     // just below the lower bound
  ExpectError(in, row, "(vlax-safearray-get-element m 3 1)");                     // just above the upper bound
  ExpectError(in, row, "(vlax-safearray-get-element m 1 0)");
  ExpectError(in, row, "(vlax-safearray-get-element m 1 3)");
  ExpectError(in, row, "(vlax-safearray-get-element n -3)");
  ExpectError(in, row, "(vlax-safearray-get-element n 2)");
  ExpectError(in, row, "(vlax-safearray-get-element r 1 3)");                     // the upper bound of the second dimension is 2
  ExpectError(in, row, "(vlax-safearray-get-element r 3 0)");
  ExpectError(in, row, "(vlax-safearray-get-element m 1.0 2)");                   // an index is an integer
  ExpectError(in, row, "(vlax-safearray-get-element m \"1\" 2)");
  ExpectError(in, row, "(vlax-safearray-get-element m 1)");                       // one index per dimension
  ExpectError(in, row, "(vlax-safearray-get-element m 1 2 1)");
  ExpectError(in, row, "(vlax-safearray-get-element n 0 0)");
  ExpectError(in, row, "(vlax-safearray-get-element m)");
  ExpectError(in, row, "(vlax-safearray-get-element)");
  ExpectError(in, row, "(vlax-safearray-get-element '(1 2 3) 0)");                // not a safearray
  ExpectError(in, row, "(vlax-safearray-get-element nil 0)");
  ExpectError(in, row, "(vlax-safearray-get-element 7 0)");
  ExpectError(in, row, "(vlax-safearray-get-element (vlax-get-acad-object) 0)");
}

// D8-AUTOCAD-LISP-0451: "vlax-safearray-get-l-bound, which returns the lower index bound of a given dimension (dimensions numbered from 1) of a safearray."
// D8-AUTOCAD-LISP-0452: "vlax-safearray-get-u-bound, which returns the upper index bound of a given dimension (dimensions numbered from 1) of a safearray."
// Clauses (both): the bound is the number written in that dimension's pair of the make call, an integer; dimensions are numbered from 1 (first pair is 1); a
// negative bound and equal bounds are returned as written; the bounds are not changed by filling; dimension 0, one past the last dimension, a negative or
// a real or a string dimension, a missing dimension argument, an extra argument, and a first argument that is not a safearray are refused.
// Oracle (the row sketches): bounds (0 . 2) give lower 0 and upper 2 for dimension 1; bounds (1 . 2) and (1 . 3) give upper 2 for dimension 1 and 3 for
// dimension 2; (1 . 2) gives lower 1.
D8_EXTRA_TEST(Sq19ScriptLisp0451SafearrayGetLBound) {
  Interp in;
  const char* row = "LISP-0451 vlax-safearray-get-l-bound";
  Run(in, "(setq a (vlax-make-safearray vlax-vbDouble '(0 . 2)))");
  Run(in, "(setq b (vlax-make-safearray vlax-vbString '(1 . 2) '(1 . 3)))");
  Run(in, "(setq c (vlax-make-safearray vlax-vbInteger '(-3 . 4) '(7 . 7) '(10 . 12)))");
  ExpectInt(in, row, "(vlax-safearray-get-l-bound a 1)", 0);
  ExpectInt(in, row, "(vlax-safearray-get-l-bound b 1)", 1);
  ExpectInt(in, row, "(vlax-safearray-get-l-bound b 2)", 1);
  ExpectInt(in, row, "(vlax-safearray-get-l-bound c 1)", -3);
  ExpectInt(in, row, "(vlax-safearray-get-l-bound c 2)", 7);
  ExpectInt(in, row, "(vlax-safearray-get-l-bound c 3)", 10);
  Run(in, "(vlax-safearray-fill c '(((1 2 3))))");
  ExpectInt(in, row, "(vlax-safearray-get-l-bound c 1)", -3);
  ExpectError(in, row, "(vlax-safearray-get-l-bound a 0)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a 2)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound c 4)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a -1)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a 1.0)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a \"1\")");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a nil)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound a 1 1)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound '(0 1) 1)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound 5 1)");
  ExpectError(in, row, "(vlax-safearray-get-l-bound (vlax-get-acad-object) 1)");               // an object that is not a safearray
  ExpectError(in, row, "(vlax-safearray-get-l-bound)");
}

D8_EXTRA_TEST(Sq19ScriptLisp0452SafearrayGetUBound) {
  Interp in;
  const char* row = "LISP-0452 vlax-safearray-get-u-bound";
  Run(in, "(setq a (vlax-make-safearray vlax-vbDouble '(0 . 2)))");
  Run(in, "(setq b (vlax-make-safearray vlax-vbString '(1 . 2) '(1 . 3)))");
  Run(in, "(setq c (vlax-make-safearray vlax-vbInteger '(-3 . 4) '(7 . 7) '(10 . 12)))");
  ExpectInt(in, row, "(vlax-safearray-get-u-bound a 1)", 2);
  ExpectInt(in, row, "(vlax-safearray-get-u-bound b 1)", 2);
  ExpectInt(in, row, "(vlax-safearray-get-u-bound b 2)", 3);
  ExpectInt(in, row, "(vlax-safearray-get-u-bound c 1)", 4);
  ExpectInt(in, row, "(vlax-safearray-get-u-bound c 2)", 7);
  ExpectInt(in, row, "(vlax-safearray-get-u-bound c 3)", 12);
  Run(in, "(vlax-safearray-fill c '(((1 2 3))))");
  ExpectInt(in, row, "(vlax-safearray-get-u-bound c 3)", 12);
  ExpectError(in, row, "(vlax-safearray-get-u-bound a 0)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a 2)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound c 4)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a -1)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a 1.0)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a \"1\")");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a nil)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound a 1 1)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound '(0 1) 1)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound 5 1)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound (vlax-get-acad-object) 1)");
  ExpectError(in, row, "(vlax-safearray-get-u-bound)");
}

// D8-AUTOCAD-LISP-0453: "vlax-safearray-put-element, which assigns a value to the element addressed by one index per dimension of a safearray and returns the
// assigned value."
// Clauses: the element at the indexes takes the value and no other element changes; the value returned is the value the element now holds (an integer put into a
// double array comes back as a real); a two-dimensional array takes (put-element m 1 2 "b") and keeps the other elements; indexes outside the bounds, a wrong
// number of indexes, a value of the wrong kind for the element type (a string in a double array, a real in an integer array, an integer outside the 16-bit range
// of the Integer type and outside the 32-bit range of the Long type) and a first argument that is not a safearray are refused and leave the array as it was.
// Oracle (the row sketch and the type definitions): 100 put at 0 of a double array reads back (100.0 ...); the 16-bit range is -32768 to 32767, the 32-bit range is
// -2147483648 to 2147483647 (the sizes of the COM types the codes name).
D8_EXTRA_TEST(Sq19ScriptLisp0453SafearrayPutElement) {
  Interp in;
  const char* row = "LISP-0453 vlax-safearray-put-element";
  Run(in, "(setq d (vlax-make-safearray vlax-vbDouble '(0 . 2)))");
  ExpectReal(in, row, "(vlax-safearray-put-element d 0 100)", 100.0, 0.0);
  ExpectReal(in, row, "(vlax-safearray-put-element d 1 100)", 100.0, 0.0);
  ExpectReal(in, row, "(vlax-safearray-put-element d 2 0)", 0.0, 0.0);
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(100.0 100.0 0.0)");
  ExpectReal(in, row, "(vlax-safearray-put-element d 1 2.5)", 2.5, 0.0);
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(100.0 2.5 0.0)");
  Run(in, "(setq m (vlax-make-safearray vlax-vbString '(1 . 2) '(1 . 2)))");
  ExpectStr(in, row, "(vlax-safearray-put-element m 1 2 \"b\")", "b");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((\"\" \"b\") (\"\" \"\"))");
  ExpectStr(in, row, "(vlax-safearray-put-element m 2 1 \"c\")", "c");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((\"\" \"b\") (\"c\" \"\"))");
  // Integer type ranges (16 bit) and Long (32 bit).
  Run(in, "(setq i (vlax-make-safearray vlax-vbInteger '(0 . 0)))");
  ExpectInt(in, row, "(vlax-safearray-put-element i 0 32767)", 32767);
  ExpectInt(in, row, "(vlax-safearray-put-element i 0 -32768)", -32768);
  ExpectError(in, row, "(vlax-safearray-put-element i 0 32768)");
  ExpectError(in, row, "(vlax-safearray-put-element i 0 -32769)");
  ExpectPrinted(in, row, "(vlax-safearray->list i)", "(-32768)");
  Run(in, "(setq l (vlax-make-safearray vlax-vbLong '(0 . 0)))");
  ExpectInt(in, row, "(vlax-safearray-put-element l 0 2147483647)", 2147483647LL);
  ExpectInt(in, row, "(vlax-safearray-put-element l 0 -2147483648)", -2147483648LL);
  ExpectError(in, row, "(vlax-safearray-put-element l 0 2147483648)");
  ExpectError(in, row, "(vlax-safearray-put-element l 0 -2147483649)");
  ExpectPrinted(in, row, "(vlax-safearray->list l)", "(-2147483648)");
  ExpectError(in, row, "(vlax-safearray-put-element i 0 1.5)");
  // Refusals leave the array as it was.
  ExpectError(in, row, "(vlax-safearray-put-element d 0 \"x\")");
  ExpectError(in, row, "(vlax-safearray-put-element d 3 1)");
  ExpectError(in, row, "(vlax-safearray-put-element d -1 1)");
  ExpectError(in, row, "(vlax-safearray-put-element d 0 0 1)");                  // too many indexes
  ExpectError(in, row, "(vlax-safearray-put-element m 1 5)");                     // one index too few: "5" is taken as the value
  ExpectError(in, row, "(vlax-safearray-put-element m 3 1 \"z\")");
  ExpectError(in, row, "(vlax-safearray-put-element m 1 0 \"z\")");
  ExpectError(in, row, "(vlax-safearray-put-element m 1 1 5)");                   // a number in a string array
  ExpectError(in, row, "(vlax-safearray-put-element d 0.0 1)");
  ExpectError(in, row, "(vlax-safearray-put-element d 0)");
  ExpectError(in, row, "(vlax-safearray-put-element d)");
  ExpectError(in, row, "(vlax-safearray-put-element '(1 2 3) 0 1)");
  ExpectError(in, row, "(vlax-safearray-put-element nil 0 1)");
  ExpectError(in, row, "(vlax-safearray-put-element (vlax-get-acad-object) 0 1)");
  ExpectPrinted(in, row, "(vlax-safearray->list d)", "(100.0 2.5 0.0)");
  ExpectPrinted(in, row, "(vlax-safearray->list m)", "((\"\" \"b\") (\"c\" \"\"))");
  // Booleans and objects.
  Run(in, "(setq b (vlax-make-safearray vlax-vbBoolean '(0 . 1)))");
  ExpectPrinted(in, row, "(vlax-safearray-put-element b 1 :vlax-true)", ":VLAX-TRUE");
  ExpectPrinted(in, row, "(vlax-safearray->list b)", "(:VLAX-FALSE :VLAX-TRUE)");
  ExpectPrinted(in, row, "(vlax-safearray-put-element b 1 :vlax-false)", ":VLAX-FALSE");
  ExpectPrinted(in, row, "(vlax-safearray->list b)", "(:VLAX-FALSE :VLAX-FALSE)");
  ExpectError(in, row, "(vlax-safearray-put-element b 0 T)");
  ExpectError(in, row, "(vlax-safearray-put-element b 0 nil)");
  ExpectError(in, row, "(vlax-safearray-put-element b 0 1)");
  Run(in, "(setq o (vlax-make-safearray vlax-vbObject '(0 . 0)))");
  ExpectNil(in, row, "(vlax-safearray-put-element o 0 nil)");
  ExpectT(in, row, "(eq (type (vlax-safearray-put-element o 0 (vlax-get-acad-object))) 'VLA-OBJECT)");
  ExpectError(in, row, "(vlax-safearray-put-element o 0 5)");
}

// D8-AUTOCAD-LISP-0454: "vlax-safearray-type, which returns the integer element-type code of a safearray (for example 5 for double, 8 for string, 12 for variant)
// and errors if the argument is not a safearray."
// Clauses: the code is the VARTYPE number given to make: 2 Integer, 3 Long, 4 Single, 5 Double, 8 String, 9 Object, 11 Boolean, 12 Variant, as an integer;
// it does not depend on the bounds or the dimension count; a list, nil, a number, a string and a non-array VLA object are refused, and so are no argument
// and two arguments.
// Oracle (the row sketch and the VARTYPE numbering): the code written in the make call.
D8_EXTRA_TEST(Sq19ScriptLisp0454SafearrayType) {
  Interp in;
  const char* row = "LISP-0454 vlax-safearray-type";
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbInteger '(0 . 1)))", 2);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbLong '(0 . 1)))", 3);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbSingle '(0 . 1)))", 4);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbDouble '(0 . 2)))", 5);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbString '(1 . 2) '(1 . 2)))", 8);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbObject '(0 . 1)))", 9);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbBoolean '(0 . 1)))", 11);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbVariant '(0 . 3) '(2 . 4) '(0 . 0)))", 12);
  ExpectInt(in, row, "(vlax-safearray-type (vlax-make-safearray 5 '(0 . 1)))", 5);                  // the code itself works as well as the constant
  ExpectError(in, row, "(vlax-safearray-type '(5 8))");
  ExpectError(in, row, "(vlax-safearray-type nil)");
  ExpectError(in, row, "(vlax-safearray-type 5)");
  ExpectError(in, row, "(vlax-safearray-type \"double\")");
  ExpectError(in, row, "(vlax-safearray-type (vlax-get-acad-object))");
  ExpectError(in, row, "(vlax-safearray-type)");
  ExpectError(in, row, "(vlax-safearray-type (vlax-make-safearray vlax-vbDouble '(0 . 1)) 1)");
}

}  // namespace

#endif  // DINO8_TEST_HAS_APP_DRAFTING
