#!/usr/bin/env python3
"""Row specifications of the bimarch3 batch (shared by gen_bimarch3.py and apply_register_bimarch3.py): narrowed statements in our own words,
registered test names, clause lists (clause id, text, support check) and the text of the open remainder row of each narrowed row."""

A = "D8-AUTOCAD-DWGFID-"

TAB_CLAUSES = {
    "layout": ("the table builder lays out TABLE, the name, the header groups, the 70 count, the entries in order and ENDTAB", "CheckTabBuild"),
    "count": ("the 70 count equals the number of entries present, also for an empty table", "CheckTabCounts"),
    "ascii": ("the written ASCII file equals the reference layout (code right-aligned in three columns, CR LF line ends)", "CheckTabAscii"),
    "binary": ("the written binary file equals the reference layout (wide codes; the narrow form with 255 escape for release 12)", "CheckTabBinary"),
    "parse": ("the table parser returns the same names, header groups and entry records in order", "CheckTabParse"),
    "probes": ("a value outside the type of its group code is refused and a value on the type limit is accepted, in both encodings", "CheckTabProbes"),
    "bad_build": ("the builder refuses an unknown table name, an entry of another type and a 70 group in the header", "CheckTabBadBuild"),
    "bad_parse": ("the table parser refuses a table without ENDTAB, an entry of another type, an unknown table name, a table without a name, a table with two counts and groups before the first table", "CheckTabBadParse"),
    "typed": ("a record holding one value of each type (real, 16-bit, 32-bit, 64-bit, boolean, binary chunk, string) is written in the reference layout in ASCII and binary, with the 255 escape of release 12", "CheckTabTypedFiles"),
    "kinds": ("the value type of every group code from -2 to 1079 is the one of the reference table (strings 0-9, reals 10-59, 16-bit 60-79, 32-bit 90-99 and so on)", "CheckTabKinds"),
    "cprobes": ("a group outside 0 to 1071 is refused, a typed value on the limit of its type is accepted and one just beyond is refused at both ends of every range, in both encodings; a code without a type is written in ASCII only; a chunk of 255 bytes is written in binary and one of 256 is not", "CheckTabCodeProbes"),
}

COMMON_TAB = ["layout", "ascii", "binary", "parse", "probes"]


def tab_row(rid, test, key, statement, corpus_what, notes, rem, checks=COMMON_TAB, extra=None):
    cl = []
    for i, k in enumerate(checks):
        cl.append(("c%d" % (i + 1), TAB_CLAUSES[k][0], TAB_CLAUSES[k][1]))
    return {"id": A + rid, "test": test, "kind": "tab", "key": key, "statement": statement, "corpus_what": corpus_what, "notes": notes,
            "clauses": cl, "rem": rem}


ROWS = [
    tab_row("0110", "extra::BimArch3DxfTableScaffold", "scaffold",
            "A symbol-table section is written as a sequence of tables in the order given, each as the record TABLE, the group 2 table name, the header groups, the group 70 "
            "holding the number of entries actually present (zero for an empty table, so an entry left out is not counted), the entries and the record ENDTAB; "
            "all nine table names are accepted and any other name is refused; the file written for it equals the reference layout in ASCII and in binary and the section "
            "parses back to the same tables; an entry whose type is not the table's name, an empty entry, an entry that does not start with group 0 and a 70 group "
            "inside the header (the builder owns the count) are refused, and the parser refuses a table without ENDTAB, an entry of another type, an unknown table name, "
            "a table without a name, a table with two counts and groups before the first table.",
            "LTYPE before LAYER, an empty table, all nine table names, a release 12 file without handles",
            "the handle group of each table (105 on DIMSTYLE), the 100 AcDbSymbolTable marker as a requirement, readers that do not use the 70 count (the parser here compares the count with the entries present) and deleted entries are outside the claim.",
            "that the 70 count is only an upper bound for readers (a reader must read entries up to ENDTAB whatever the count says), the table handle rules per release including DIMSTYLE, the AcDbSymbolTable marker as a requirement, and deleted entries left in the table",
            checks=["layout", "count", "ascii", "binary", "parse", "probes", "bad_build", "bad_parse"]),
    tab_row("0111", "extra::BimArch3DxfTableHeaderCodes", "header",
            "The header groups of a symbol table (the handle in 5 or 105, an extension-dictionary group 102 {ACAD_XDICTIONARY with its 360 entry and the closing 102 }, "
            "the owner handle 330 and the subclass marker 100 AcDbSymbolTable) follow the table name in the order given and precede the 70 count, in the builder output, "
            "in the written ASCII and binary file, and in the parser result.",
            "a LAYER table with handle, owner and marker, one with an extension dictionary, a DIMSTYLE table whose handle is group 105, a table with no header groups",
            "which of 5 or 105 a given release uses for each table and the requirement of the marker are not claimed.",
            "the rule which release and table uses group 5 or 105 for its handle, the marker and owner as required groups, and reading files whose header groups come in another order",
            checks=["layout", "ascii", "binary", "parse"]),
    tab_row("0112", "extra::BimArch3DxfTableEntryCodes", "entrycodes",
            "The groups common to every symbol-table entry (the type in 0, the handle in 5 or in 105 for a DIMSTYLE entry, persistent-reactor groups 102 {ACAD_REACTORS with "
            "330 entries and the closing 102 }, an extension-dictionary group, the owner 330 and the subclass markers 100) keep their order and values in the builder output, "
            "in the written ASCII and binary file and in the parser result; an entry whose type is not the table's name is refused; the value type of every group code is the "
            "one of the reference table (strings for 0-9, 100-102, 105, 300-309, 320-369, 390-399, 410-419, 430-439, 470-481 and 999-1009, reals for 10-59, 110-149, 210-239, 460-469 and 1010-1059, "
            "16-bit integers for 60-79, 170-179, 270-289, 370-389, 400-409 and 1060-1070, 32-bit integers for 90-99, 420-429, 440-459 and 1071, 64-bit integers for 160-169, booleans for 290-299, "
            "binary chunks for 310-319, no type elsewhere), a group with a code outside 0 to 1071 is refused for writing, a value just beyond the limit of its type is refused and a value on the limit "
            "accepted at both ends of every range in ASCII and binary, a code without a type is written in ASCII only, and a binary chunk record holds at most 255 bytes.",
            "LAYER, STYLE and DIMSTYLE entries with handle, reactors, extension dictionary, owner and markers; every code from -2 to 1079 against the type table, and typed values on and beyond the limits at the ends of every range",
            "the content of each table type's own groups is claimed by the rows for the individual tables, extended data (group 1001 and above) is not claimed, and text escapes in strings are not claimed.",
            "extended application data on entries (group 1001 and above), the per-release rule for which common groups must be present, and reading entries whose common groups come in another order",
            checks=["layout", "ascii", "binary", "parse", "bad_build", "kinds", "cprobes", "typed"]),
    tab_row("0113", "extra::BimArch3DxfAppIdTable", "appid",
            "An APPID table with entries holding the registered name (2) and the flags (70, with the externally-dependent bits 16 and 48) is written as the reference layout "
            "in ASCII and binary, the section parses back to the same entries, and the 70 flags value is held to the 16-bit integer range (32767 and -32768 accepted, "
            "32768 and -32769 refused).",
            "ACAD and other applications with flags 0, 16 and 48, an empty table and a release 12 table",
            "the meaning of the flag bits and renaming of xref-dependent entries is not claimed.",
            "the meaning of the flag bits (externally dependent, resolved), resolving or renaming xref-dependent entries, and handle and owner semantics"),
    tab_row("0114", "extra::BimArch3DxfDimStyleTable", "dimstyle",
            "A DIMSTYLE table with entries holding the style name (2), flags (70), the text codes 3 and 4 and the numeric variable groups 40 to 48 and 140 to 145 (real numbers), "
            "71 to 78 and 170 to 178 (16-bit integers) and the handle 340 is written as the reference layout in ASCII and binary and parsed back to the same entries; "
            "real-number groups refuse text that is not a number, integer groups refuse values outside the 16-bit range.",
            "an inch style, a metric style with a different set of values and a release 12 style",
            "the meaning of each dimension variable and its default value is not claimed.",
            "the meaning and default of each dimension variable, the groups introduced after release 2000, and style overrides on single dimensions"),
    tab_row("0115", "extra::BimArch3DxfLayerTable", "layer",
            "A LAYER table with entries holding the name (2), the flags (70), the colour number (62, a negative number for an off layer), the linetype name (6) and, from release 2000, "
            "the plot flag (290, a boolean), the line weight (370) and the plot-style handle (390) is written as the reference layout in ASCII and binary and parsed back to the same entries; "
            "the colour and flags groups hold 16-bit integers and the plot flag only 0 or 1.",
            "layers that are on, off (negative colour), frozen and locked, with and without the release 2000 groups, and a release 12 table",
            "how a layer's state affects display and how the flags are combined is not claimed.",
            "the effect of the freeze, lock and off states on display and plotting, the true-colour and transparency groups, and layer-state records"),
    tab_row("0116", "extra::BimArch3DxfStyleTable", "textstyle",
            "A STYLE table with entries holding the name (2), the flags (70), the fixed height (40), the width factor (41), the oblique angle (50), the generation flags (71), "
            "the last height used (42) and the font file names (3 and 4) is written as the reference layout in ASCII and binary and parsed back to the same entries; "
            "real-number groups refuse non-numeric text and integer groups hold 16-bit values.",
            "a standard style, a condensed oblique style and a vertical shape-file style, with and without handles",
            "font substitution and the interpretation of the flags is not claimed.",
            "font file substitution and lookup, the interpretation of the shape and vertical flags, and big-font handling"),
    tab_row("0117", "extra::BimArch3DxfUcsTable", "ucs",
            "A UCS table with entries holding the name (2), the flags (70), the origin (10, 20, 30), the X axis direction (11, 21, 31), the Y axis direction (12, 22, 32), "
            "the orthographic type (79) and the elevation (146) is written as the reference layout in ASCII and binary and parsed back to the same entries; "
            "coordinates and elevation are real numbers and the type is a 16-bit integer.",
            "a plan UCS, a rotated UCS and a UCS with an elevation, with and without handles",
            "that the two axes are perpendicular unit vectors and the meaning of the orthographic type are not claimed.",
            "the check that the axes are perpendicular and of unit length, the meaning of the orthographic type, and the base UCS reference"),
    tab_row("0118", "extra::BimArch3DxfViewTable", "view",
            "A VIEW table with entries holding the name (2), the flags (70), the height (40) and width (41), the centre (10, 20), the view direction (11, 21, 31), the target (12, 22, 32), "
            "the lens length (42), the clipping distances (43, 44), the twist angle (50), the view mode (71) and from release 2000 the render mode (281) is written as the reference layout "
            "in ASCII and binary and parsed back to the same entries; coordinates are real numbers and the modes are 16-bit integers.",
            "a plan view, a perspective view with clipping and a named view in paper space, with and without handles",
            "how a stored view is restored on screen and the camera and background groups are not claimed.",
            "restoring the view on screen, the camera, background and visual style groups, and the UCS associated with the view"),
    {"id": A + "0121", "test": "extra::BimArch3DxfBlockDefinitions", "kind": "blk", "key": "defs",
     "statement": "A block section holds one definition per block in the order given, each written as BLOCK, its layer, name, flags, base point and the second name group, an optional "
                  "external-reference path in group 1, the entity records in the same record format as the entities section and ENDBLK; the anonymous blocks of a hatch or a dimension "
                  "(names beginning with an asterisk, flag 1) are written like any other, an INSERT may appear inside a definition and a definition may not contain BLOCK, ENDBLK, "
                  "SECTION, ENDSEC or EOF records (no nesting); the external-reference flags 4 and 8 need a path and a path needs one of them; the file written equals the reference layout "
                  "in ASCII and binary and the section parses back to the same definitions; a block name has 1 to 255 bytes and none of the characters < > / \\ \" : ; ? * | , = ` (an asterisk only as its first "
                  "character) and two names that differ only by the case of ASCII letters are one name, refused the second time; text values (names, layers, paths) are written in UTF-8 from "
                  "release 2007 and with every character above 127 as a \\U+XXXX escape (two for a character above U+FFFF) before it, a backslash that would read back as the start of such an escape "
                  "being written as \\U+005C, and the binary encoding refuses a text holding a NUL byte.",
     "corpus_what": "plain blocks with a line and a nested INSERT, anonymous hatch and dimension blocks, an external reference with a path, flags up to 127, a release 12 file, names of every allowed character and of 255 characters, 39 refused names and pairs of names, text outside ASCII with backslash sequences written in releases 2000, 2004, 2007 and 2018 and in release 12, and NUL bytes in a layer, a path and a name",
     "notes": "the handle groups of the block-record table, text that is not well-formed UTF-8 and a NUL in text written in the ASCII encoding are outside the claim.",
     "clauses": [("c1", "the builder lays out BLOCK, layer, name, flags, base point, second name, optional path, entities and ENDBLK in order, with the release 2000 handle, owner and marker groups", "CheckBlkBuild"),
                 ("c2", "the written ASCII file equals the reference layout", "CheckBlkAscii"),
                 ("c3", "the written binary file equals the reference layout", "CheckBlkBinary"),
                 ("c4", "the parser returns the same definitions (name, layer, flags, base point, path, handles and entity records)", "CheckBlkParse"),
                 ("c5", "an entity record of type BLOCK, ENDBLK, SECTION, ENDSEC or EOF, a malformed entity, external-reference flags without a path, a path without the flags, flags outside 0 to 127, missing handles, an empty or too long name, a forbidden character, a star after the first character and a name used twice (letters compared without case) are refused", "CheckBlkBadBuild"),
                 ("c6", "the parser refuses a BLOCK inside a block, an ENDBLK without BLOCK, a block without ENDBLK, an entity outside a block, a BLOCK with two names or two flag groups, a path without the flags and flags outside 0 to 127", "CheckBlkBadParse"),
                 ("c7", "a value outside the type of its group code is refused and a value on the type limit accepted, in both encodings", "CheckBlkProbes"),
                 ("c8", "a text value holding a NUL byte (layer or path) is refused by the binary writer without a file, and a name holding one by the builder", "CheckBlkNul")],
     "rem": "text values that are not well-formed UTF-8, a NUL inside a text written in the ASCII encoding, entities of every type inside blocks, the block-record table linkage and the handle rules, and reading definitions written by other programs"},
    {"id": A + "0122", "test": "extra::BimArch3DxfEndBlock", "kind": "blk", "key": "endblk",
     "statement": "The ENDBLK record that closes each block definition carries, from release 2000, its own handle (5), the owner handle (330) equal to that of the BLOCK record, the layer (8) of the block "
                  "and the subclass marker 100 AcDbBlockEnd after the marker AcDbEntity; before release 2000 it carries the layer only; the written ASCII and binary files equal the reference layout, "
                  "the parser reads the ENDBLK handle, an ENDBLK whose owner differs from the BLOCK's, an ENDBLK without BLOCK and a missing handle (from release 2000) are refused.",
     "corpus_what": "blocks on layers other than 0 with end handles, a block with entities, a release 12 block and the refusals",
     "notes": "ENDBLK for blocks inside paper space layouts and the handle assignment are outside the claim.",
     "clauses": [("c1", "the builder lays out ENDBLK, handle, owner, AcDbEntity marker, layer and AcDbBlockEnd marker (layer only before release 2000)", "CheckBlkBuild"),
                 ("c2", "the written ASCII file equals the reference layout", "CheckBlkAscii"),
                 ("c3", "the written binary file equals the reference layout", "CheckBlkBinary"),
                 ("c4", "the parser reads the ENDBLK handle", "CheckBlkParse"),
                 ("c5", "a missing ENDBLK handle (release 2000 on) is refused by the builder and an ENDBLK owner that differs from the BLOCK's or an ENDBLK without a BLOCK is refused by the parser", "CheckBlkBadBuild"),
                 ("c6", "the parser refuses an ENDBLK whose owner differs and an ENDBLK without BLOCK", "CheckBlkBadParse")],
     "rem": "ENDBLK of layout and paper-space blocks, handle assignment for new records, and reading ENDBLK records written by other programs that omit the handle"},
    {"id": A + "0223", "test": "extra::BimArch3DxfThumbnailPresence", "kind": "file", "key": "thumbpresence",
     "statement": "A file is written with a THUMBNAILIMAGE section only when the section is supplied and the release is 2000 (AC1015) or later; for the releases AC1009, AC1012 and AC1014 the "
                  "supplied section is left out and the rest of the file is unchanged; a file without the section is written with no trace of it; the written ASCII and binary files equal the reference layout.",
     "corpus_what": "a preview image supplied for each of the nine releases, and no preview for each of AC1009, AC1015 and AC1032",
     "notes": "reading a file with or without the section is outside the claim.",
     "clauses": [("c1", "the section is written for AC1015 and later and left out before, ASCII bytes equal the reference layout", "CheckFileAscii"),
                 ("c2", "the same in the binary encoding", "CheckFileBinary")],
     "rem": "reading: that import accepts a file with or without the section and ignores an unreadable image, the switch that decides whether a preview is saved, and creating the preview image"},
    {"id": A + "0224", "test": "extra::BimArch3DxfThumbnailChunks", "kind": "thumb", "key": "thumbchunks",
     "statement": "The THUMBNAILIMAGE section holds the byte count of the preview in group 90 followed by the bytes in 310 records of at most 127 bytes (254 hexadecimal characters, upper case), "
                  "the last record shorter, none for an empty image; the written ASCII and binary files equal the reference layout (hexadecimal digits are kept in the case supplied); "
                  "the reader function returns the original bytes (upper or lower case digits) and refuses a section that is empty, does not start with 90, has a negative or non-numeric count, a count that differs from the bytes held, "
                  "holds a group other than 310 after the count, or holds a chunk that is not an even-length hexadecimal string or holds more than 127 bytes.",
     "corpus_what": "images of 0, 1, 2, 126, 127, 128, 254, 255, 256, 381, 382 and 500 bytes",
     "notes": "decoding the image format and chunks of other lengths in files from other programs are outside the claim.",
     "clauses": [("c1", "the section builder gives the count and the chunks of at most 127 bytes", "CheckThumbBuild"),
                 ("c2", "the written ASCII file equals the reference layout", "CheckThumbAscii"),
                 ("c3", "the written binary file equals the reference layout", "CheckThumbBinary"),
                 ("c4", "the reader function returns the original bytes", "CheckThumbBytes"),
                 ("c5", "empty, wrongly started, miscounted, foreign-group and malformed-chunk sections are refused", "CheckThumbBad"),
                 ("c6", "a value outside the type of its group code is refused and a value on the type limit accepted, in both encodings", "CheckThumbProbes")],
     "rem": "chunks longer than 127 bytes written by other programs, decoding and displaying the preview image, and the 256-character chunk form of the reference"},
    {"id": A + "0001", "test": "extra::BimArch3DxfReleaseIds", "kind": "ver", "key": "release",
     "statement": "The release ids AC1009 (R12), AC1012, AC1014, AC1015 (2000), AC1018, AC1021, AC1024, AC1027 and AC1032 are the recognised $ACADVER values and every other text is refused for writing; "
                  "a file written for a release carries that id as the first header variable (a stale $ACADVER in the supplied header is replaced and the other header variables kept); "
                  "the CLASSES and OBJECTS sections exist from AC1012, THUMBNAILIMAGE from AC1015 and ACDSDATA from AC1027, and a section that does not exist in the release is left out when the file is written; "
                  "the written ASCII and binary files equal the reference layout, and a target that cannot be created is refused.",
     "corpus_what": "all nine ids, twelve refused texts, the section matrix for nine releases and ten section names, and header-merge cases",
     "notes": "reading and validating the id on open, the binary DWG container and R12 as a DXF-only output are outside the claim.",
     "clauses": [("c1", "the nine ids are recognised and other texts (including a trailing blank, lower case and unlisted releases) are not", "CheckVerKnown"),
                 ("c2", "a file for an unknown id is refused and no file is made", "CheckFileRefused"),
                 ("c3", "the written ASCII file for each release equals the reference layout", "CheckFileAscii"),
                 ("c4", "the written binary file equals the reference layout", "CheckFileBinary"),
                 ("c5", "section availability by release matches the matrix", "CheckVerAvail")],
     "rem": "opening a drawing and validating its version id with a clear error, the DWG container itself, offering R12 only as a DXF output, saving to an earlier release with a loss report, and newer ids than AC1032"},
    {"id": A + "0030", "test": "extra::BimArch3InsertionUnitScale", "kind": "unit", "key": "units",
     "statement": "Content drawn in one of the unit codes 1 to 20 of the insertion-units variable placed in a drawing whose unit code is also 1 to 20 is scaled by the length of the content's unit in metres "
                  "over the length of the drawing's unit in metres (inch 0.0254, foot 12 inches, mile 5280 feet, millimetre, centimetre, metre, kilometre, microinch, mil, yard, angstrom, nanometre, "
                  "micron, decimetre, decameter, hectometre, gigametre, astronomical unit 149597870700, light year of 365.25 days, parsec 648000 over pi astronomical units); a content code outside 1 to 20 (0 unspecified, or beyond the range) "
                  "or an unspecified drawing code (0) gives the factor 1; metres into millimetres give 1000, millimetres into metres 0.001, and equal codes give 1.",
     "corpus_what": "every pair of content codes -1 to 21 and drawing codes 0 to 20 (483 pairs)",
     "notes": "the drawing code is held by the insertion-units store, which refuses a value above 20, so drawing codes are 0 to 20 only; applying the factor to blocks, images and external references, the prompts, and units kept with geographic data are outside the claim.",
     "clauses": [("c1", "the factor for every pair of unit codes equals content metres over drawing metres, and 1 when the content code is outside 1 to 20 or the drawing code is unspecified (the drawing side cannot be set outside 0 to 20)", "CheckUnitFactors")],
     "rem": "applying the factor automatically to inserted blocks, images and external references, the default source unit and mismatch prompts, and preserving units and scale factors stored in geographic data"},
]
