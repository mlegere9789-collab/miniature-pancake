#!/usr/bin/env python3
"""Oracle generator of the census69 family: collaboration (worksharing), edit-session and project-store rows (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censussixtynine_data.h, dino8-kernel/tests/extra/fam_censussixtynine_tests.cpp and
tools/xo/family_harness/censussixtynine_rows.json. `--check` fails when a committed output differs.

Oracle: oracle_censussixtynine.py, a separately written model (dictionaries and lists, regular expressions for the text grammars, math for the
closed forms) built from the row texts; the spec table ROWS below says, in my own words, what each row is narrowed to and which scripts pin each
clause. Every expected text in the data header is what the oracle printed for the script; nothing reads a C++ table or runs C++.
"""
import json
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_censussixtynine as orc  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 850

# preambles shared by many scripts
W0 = ["enable|network|//srv/models/tower.cen", "workset|Structure", "workset|Facade", "local|ann", "local|bob", "addelem|1|-", "addelem|2|Structure", "addelem|3|Facade"]
W1 = W0 + ["editable|ann|1", "editable|bob|2"]
E0 = ["addbox|Block A|0|0|10|5|3", "addbox|Block B|20|0|4|4|2", "addbox|Block C|0|20|6|2|10"]
E1 = ["addbase|Old hall|50|50|10|10|2", "addbase|Old shed|70|50|5|4|1"] + E0
P0 = ["addhub|Studio", "addhub|Field office", "createproject|Studio|Harbour|-", "createproject|Studio|Park|campus"]

ROWS = []


def row(rid, prog, model, camel, stmt, rest, clauses, factory):
    ROWS.append({"id": rid, "program": prog, "model": model, "camel": camel, "statement": stmt, "rest": rest, "clauses": clauses, "factory": factory})


R, F = "revit", "forma"

# ---------------- worksharing rows ----------------
row("D8-REVIT-CENSUS-0534", R, "w", "CollaborationStart",
    "Dino 8 starts collaboration on a model from a mode word (cloud or network) and a central path: only those two modes and a non-empty path of at most 200 bytes without control bytes are accepted, a second start is refused, nothing else works before it, and a started model has one workset, revision 1 and no history.",
    "the dialog that offers the choice, the transfer of the file to a server or cloud, the permissions of the people who join, and everything a start does beyond the state the kernel keeps",
    [("starting with either mode reports on and the central line, trims the path and begins at revision 1 with one workset and empty history",
      ["central", "enable|network|  //srv/a.cen  ", "central", "revision", "worksets", "history", "locals"]),
     ("a model that is not started refuses every worksharing operation with the message that collaboration is off",
      ["workset|X", "local|ann", "addelem|1|-", "editable|ann|1", "sync|ann", "restore|1", "open|closed|", "detach|ann|preserve"]),
     ("an unknown mode, an empty, blank, over-long or control-byte path and a second start are refused with a message and change nothing",
      ["enable|hybrid|//srv/a.cen", "enable|network|", "enable|network|   ", "enable|network|//srv/\x01.cen", "enable|network|//srv/a\x1eb.cen", "enable|network|//srv/\x7f", "enable|network|/" + "a" * 200, "enable|network|/" + "a" * 199,
       "enable|network|//srv/a.cen", "enable|cloud|cloud:b", "central"]),
     ("the cloud mode started after a failed start works in the same fresh state",
      ["enable|hybrid|x", "enable|cloud|cloud:proj/1", "central", "revision"])], "collab-cloud")

row("D8-REVIT-CENSUS-0535", R, "w", "CollaborationCloud",
    "Dino 8 enables collaboration in the cloud mode only for a central path that starts with the text cloud: and refuses any other path in that mode, naming the rule.",
    "the sign-in to the cloud service, the hub and project the path stands for, and the upload itself",
    [("a path starting with cloud: is accepted in cloud mode, including the bare prefix and a path of exactly 200 bytes",
      ["enable|cloud|cloud:", "central"]),
     ("a path that does not start with cloud: is refused in cloud mode, also one that only contains it, one with a different case and one missing the colon",
      ["enable|cloud|//srv/a.cen", "enable|cloud|x cloud:a", "enable|cloud|Cloud:a", "enable|cloud|cloud/a", "enable|cloud|cloud", "enable|cloud|", "central"]),
     ("a cloud model keeps working after a refused start: the refused start left it off, then a valid one enables it",
      ["enable|cloud|local.cen", "locals", "enable|cloud|cloud:" + "a" * 194, "enable|cloud|cloud:b", "central"])], "collab-cloud")

row("D8-REVIT-CENSUS-0536", R, "w", "CollaborationNetwork",
    "Dino 8 enables collaboration on a network or local server in the network mode only for a central path that does not start with cloud: and refuses a cloud path in that mode, naming the rule.",
    "the server and its address, the file access of other computers, and the transfer of the file",
    [("a plain path and a path that only contains cloud: later are accepted in network mode",
      ["enable|network|D:/projects/tower.cen", "central"]),
     ("a path that starts with cloud: is refused in network mode, and the model stays off",
      ["enable|network|cloud:a", "enable|network|cloud:", "central", "locals"]),
     ("network mode accepts paths that merely look like the cloud prefix",
      ["enable|network|cloud/a", "central"]),
     ("network mode accepts a path that contains the prefix later and refuses one with a leading blank before it only when trimmed it starts with the prefix",
      ["enable|network|xcloud:a", "central", "enable|network|cloud:b"])], "collab-cloud")

row("D8-REVIT-CENSUS-0580", R, "w", "CloudWorksharing",
    "Dino 8 runs the whole worksharing cycle (local copy, make editable, edit, synchronise with a comment, history, restore a backup) on a model started in the cloud mode with the same results as on a network model.",
    "storing the model in a cloud service, the latency and conflicts of real sharing, and the viewers who see the shared model",
    [("a cloud model takes a local copy, ownership, an edit and a synchronise which makes revision 2 with one change and a history line",
      ["enable|cloud|cloud:p1", "local|ann", "addelem|1|-", "editable|ann|1", "edit|ann|1|42", "value|1", "lvalue|ann|1", "syncwith|ann|first|off", "value|1", "history", "central"]),
     ("a restore of the first backup on a cloud model returns the value and makes a new revision",
      ["enable|cloud|cloud:p1", "local|ann", "addelem|1|-", "editable|ann|1", "edit|ann|1|42", "sync|ann", "edit|ann|1|7", "sync|ann", "value|1", "restore|2", "value|1", "revision", "history"]),
     ("the cycle gives the same texts on a network model",
      ["enable|network|//srv/p1", "local|ann", "addelem|1|-", "editable|ann|1", "edit|ann|1|42", "value|1", "lvalue|ann|1", "syncwith|ann|first|off", "value|1", "history", "central"])], "collab-cloud")

row("D8-REVIT-CENSUS-0537", R, "w", "Worksets",
    "Dino 8 keeps a list of worksets in the order they were made, starting with one default workset: a new name is trimmed and must be 1 to 64 bytes without control bytes or the separators | ; , : =, must differ from every workset ignoring upper and lower case, and one workset is active; a new element joins the active workset unless one is named.",
    "the dialog that lists them, the open and editable columns, per-workset visibility and the user-created and system workset kinds",
    [("the default workset exists, new worksets are listed in creation order with trimmed names and the first becomes active until another is chosen",
      ["enable|network|//s/a", "worksets", "workset|  Structure ", "workset|Facade", "worksets", "active|Facade", "active|structure", "active|nothing"]),
     ("names that are empty, blank, over 64 bytes, hold a control byte or a separator, or repeat an existing name in another case are refused",
      ["enable|network|//s/a", "workset|", "workset|  ", "workset|" + "w" * 65, "workset|" + "w" * 64, "workset|a\x07b", "workset|a\x1eb", "workset|a\x7fb", "workset|ZZ", "workset|zz", "workset|AA", "workset|aa", "workset|@x", "workset|[x", "workset|a;b", "workset|a,b", "workset|a:b", "workset|a=b", "workset|WORKSET1", "workset|workset1", "worksets"]),
     ("a new element joins the active workset by default or the named one, and refuses an unknown workset, a repeated number and a number of zero",
      W0[:3] + ["addelem|1|-", "active|Facade", "addelem|2|-", "addelem|3|Structure", "addelem|4|Nope", "addelem|3|Facade", "addelem|0|-", "addelem|999999999|-", "addelem|1000000000|-", "addelem|0000000001|-", "addelem|-1|-", "elemws|1", "elemws|2", "elemws|3", "elemws|4"])], "collab-cloud")

row("D8-REVIT-CENSUS-0539", R, "w", "GrayInactiveWorksets",
    "Dino 8 reports an element as greyed exactly when the grey option is on and the element is not in the active workset; the report follows the active workset, switching the option off clears it, and an unknown element is never greyed.",
    "how the grey drawing looks, the effect on selection and the display in views",
    [("with the option off no element is greyed; switching it on greys the elements outside the active workset",
      W0 + ["grayed|1", "grayed|2", "gray|on", "grayed|1", "grayed|2", "grayed|3", "gray|off", "grayed|2"]),
     ("the greyed set follows the active workset and an unknown element is never greyed",
      W0 + ["gray|on", "active|Structure", "grayed|1", "grayed|2", "grayed|3", "active|Facade", "grayed|3", "grayed|2", "grayed|99"])], "collab-cloud")

row("D8-REVIT-CENSUS-0540", R, "w", "SynchronizeWithSettings",
    "Dino 8 synchronises a user's local changes into the central model with a comment of at most 200 bytes (without control bytes or | ; :) and a choice to relinquish ownership, makes those two choices the stored settings for later plain synchronises, and refuses a bad comment or a user without a local copy, changing nothing and keeping the earlier settings.",
    "the dialog with its options, the compact central model option, the save of the local file and conflicts between users",
    [("a synchronise with a comment records it in the history and, when relinquishing, releases every element the user owns",
      W1 + ["edit|ann|1|5", "syncwith|ann|moved wall|on", "history", "owner|1", "owner|2", "value|1"]),
     ("a synchronise without relinquish keeps the ownership",
      W1 + ["edit|ann|1|5", "syncwith|ann|keep|off", "owner|1", "history"]),
     ("a comment that is over 200 bytes, holds a control byte, | ; or : is refused and the earlier settings stay for the next plain synchronise",
      W1 + ["edit|ann|1|5", "syncwith|ann|" + "c" * 201, "syncwith|ann|a:b", "syncwith|ann|a\x1eb|on", "syncwith|ann|a\x7fb|on", "syncwith|ann|a;b", "syncwith|ann|a\x01b", "syncwith|zed|ok|on", "history", "owner|1", "syncwith|ann|" + "c" * 200 + "|off", "history"]),
     ("the settings given by a synchronise are used by the next plain synchronise",
      W1 + ["edit|ann|1|5", "syncwith|ann|first|on", "editable|ann|1", "edit|ann|1|6", "sync|ann", "history", "owner|1"])], "collab-cloud")

row("D8-REVIT-CENSUS-0541", R, "w", "SynchronizeNow",
    "Dino 8 synchronises with the stored settings: a user's pending edits become one new central revision whose history line carries the user, the change count and the stored comment; with no pending edit the revision and history stay as they are; the result names the revision and the count.",
    "the network transfer, the merge of other users' changes and the progress and result display",
    [("pending edits make a new revision with a history line, the stored comment and the stored relinquish choice",
      W1 + ["syncsettings|batch one|off", "edit|ann|1|9", "sync|ann", "history", "owner|1", "value|1", "revision", "base|ann", "base|bob"]),
     ("a synchronise with nothing pending keeps revision and history, and still lets go of ownership when the stored choice says so",
      W1 + ["sync|ann", "revision", "history", "syncsettings|x|on", "sync|ann", "owner|1", "owner|2", "revision"]),
     ("the stored settings refuse a bad comment and keep the old ones; a user without a local copy is refused",
      W1 + ["syncsettings|good|off", "syncsettings|bad;text|on", "edit|ann|1|1", "sync|ann", "history", "sync|zed"]),
     ("two users' synchronises make two revisions in order",
      W1 + ["edit|ann|1|1", "edit|bob|2|2", "syncsettings|r|off", "sync|ann", "sync|bob", "history", "revision", "value|1", "value|2"])], "collab-cloud")

row("D8-REVIT-CENSUS-0542", R, "w", "RelinquishAllMine",
    "Dino 8 releases every element a user owns that has no unsynchronised change, returns how many were released, leaves elements with pending changes and elements of other users owned, and refuses a user without a local copy.",
    "the extra release options of a synchronise, the effect on other users' views and borrowed worksets",
    [("all owned elements without pending changes are released and counted, elements of the other user stay",
      W0 + ["editable|ann|1", "editable|ann|2", "editable|bob|3", "relall|ann", "owned|ann", "owned|bob", "owner|1", "owner|3"]),
     ("an element with a pending change stays owned and is not counted",
      W0 + ["editable|ann|1", "editable|ann|2", "edit|ann|2|8", "relall|ann", "owned|ann", "relall|ann", "sync|ann", "relall|ann", "owned|ann"]),
     ("a user without a local copy is refused and nothing changes; a user who owns nothing gets zero",
      W0 + ["editable|ann|1", "relall|zed", "relall|bob", "owned|ann"])], "collab-cloud")

row("D8-REVIT-CENSUS-0543", R, "w", "ShowHistory",
    "Dino 8 lists the central model's synchronisation history as lines revision:user:changes:comment in the order they happened, starting empty, with a line for a saved central file and one for each restore (user empty, zero changes).",
    "the history window, its filters, the export of the list and times and dates",
    [("a new central model has an empty history and each synchronise with changes adds one line in order",
      W1 + ["history", "edit|ann|1|1", "syncwith|ann|a|off", "edit|bob|2|2", "syncwith|bob|b|off", "history"]),
     ("a synchronise with nothing pending adds no line; a restore adds a line with an empty user and zero changes",
      W1 + ["sync|ann", "history", "edit|ann|1|1", "sync|ann", "restore|1", "history", "revision"]),
     ("saving as a central file starts a new history of one line",
      W1 + ["edit|ann|1|1", "sync|ann", "saveascentral|//srv/new.cen", "history", "revision"])], "collab-cloud")

row("D8-REVIT-CENSUS-0544", R, "w", "RestoreBackup",
    "Dino 8 keeps the element values of every revision and restores one of them: the values return, the revision number goes up by one (history line 'restored n'), a revision that is the current one, a later one or never existed is refused, and nothing changes on refusal.",
    "the backup folders on disk, choosing a backup by date and the effect on other users' local copies",
    [("restoring revision 1 or 2 returns the values of that revision as a new latest revision",
      W1 + ["edit|ann|1|10", "sync|ann", "edit|bob|2|20", "sync|bob", "restore|2", "value|1", "value|2", "revision", "restore|1", "value|1", "value|2", "revision", "history"]),
     ("the current revision, a later one and revision 0 are refused",
      W1 + ["edit|ann|1|10", "sync|ann", "restore|2", "restore|3", "restore|9", "restore|0", "revision", "value|1"]),
     ("an element added after the restored revision returns to value zero",
      ["enable|network|//s/a", "local|ann", "addelem|1|-", "editable|ann|1", "edit|ann|1|3", "sync|ann", "addelem|2|-", "editable|ann|2", "edit|ann|2|4", "sync|ann", "restore|2", "value|1", "value|2", "restore|1", "value|1", "value|2"]),
     ("a restored element counts as changed centrally for an older copy, and a restore itself can be restored",
      ["enable|network|//s/a", "local|ann", "addelem|1|-", "editable|ann|1", "edit|ann|1|7", "sync|ann", "relinquish|ann|1", "local|bob", "restore|1", "value|1", "editable|bob|1", "sync|bob", "editable|bob|1", "restore|2", "value|1", "restore|3", "value|1", "restore|4", "value|1", "history"])], "collab-cloud")

row("D8-REVIT-CENSUS-0545", R, "w", "EditingRequests",
    "Dino 8 lists the pending requests for the elements a user owns as element:requester pairs in the order they were placed, only for elements that user currently owns, and the list follows grants, denials and releases.",
    "the window with its columns, the notification to the owner and live updating",
    [("the list holds the requests for the owner's elements in placement order and nothing for other owners",
      W1 + ["request|bob|1", "request|ann|2", "requests|ann", "requests|bob", "requests|zed"]),
     ("several requesters on one element are kept in placement order and an empty list is empty text",
      W0 + ["local|cy", "editable|ann|1", "requests|ann", "request|bob|1", "request|cy|1", "requests|ann"]),
     ("a release, a grant and a denial remove the entries they settle",
      W0 + ["local|cy", "editable|ann|1", "editable|ann|2", "request|bob|1", "request|cy|1", "request|bob|2", "deny|ann|1|cy", "requests|ann", "grant|ann|2|bob", "requests|ann", "requests|bob", "relinquish|ann|1", "requests|ann"])], "collab-cloud")

row("D8-REVIT-CENSUS-0546", R, "w", "PlaceRequest",
    "Dino 8 lets a user place a request for an element owned by someone else, returning the owner; it refuses an unowned element, one's own element, a repeated request, an unknown element and a user without a local copy, each with a message.",
    "sending the request to the person, waiting for the answer and the edit that follows",
    [("a request on another user's element succeeds and names the owner",
      W1 + ["request|bob|1", "request|ann|2", "requests|ann", "requests|bob"]),
     ("unowned, own, repeated and unknown element requests and a user without a local copy are refused",
      W1 + ["request|bob|3", "request|ann|1", "request|bob|1", "request|bob|1", "request|bob|99", "request|zed|1", "request|bob|0", "requests|ann"])], "collab-cloud")

row("D8-REVIT-CENSUS-0547", R, "w", "GrantRequest",
    "Dino 8 lets the owner grant a request: ownership passes to the requester and the request goes; other requests on the element stay and now address the new owner; it refuses a wrong owner, a missing request, an unknown element and an owner whose change on the element is not yet synchronised.",
    "the messages other people see, the work done by the new owner and the handling of simultaneous requests",
    [("granting passes ownership, removes the request and leaves other requests addressed to the new owner",
      W0 + ["local|cy", "editable|ann|1", "request|bob|1", "request|cy|1", "grant|ann|1|bob", "owner|1", "requests|ann", "requests|bob", "owned|ann"]),
     ("a wrong owner, a missing request and an unknown element are refused",
      W0 + ["editable|ann|1", "request|bob|1", "grant|bob|1|bob", "grant|ann|1|cy", "grant|ann|9|bob", "grant|zed|1|bob", "owner|1"]),
     ("an owner with an unsynchronised change must synchronise before granting",
      W0 + ["editable|ann|1", "request|bob|1", "edit|ann|1|4", "grant|ann|1|bob", "owner|1", "sync|ann", "grant|ann|1|bob", "owner|1"]),
     ("a second user owning an element with an unsynchronised change must also synchronise before granting",
      W1 + ["request|ann|2", "edit|bob|2|4", "grant|bob|2|ann", "owner|2", "sync|bob", "grant|bob|2|ann", "owner|2"])], "collab-cloud")

row("D8-REVIT-CENSUS-0548", R, "w", "DenyRequest",
    "Dino 8 lets the owner deny a request: the request is removed and ownership stays; it refuses a wrong owner, a missing request, an unknown element and a repeated denial.",
    "the notice sent to the requester and any reason text",
    [("denying removes only the named request and keeps the owner",
      W0 + ["local|cy", "editable|ann|1", "request|bob|1", "request|cy|1", "deny|ann|1|bob", "requests|ann", "owner|1"]),
     ("a repeated denial, a wrong owner and an unknown element are refused",
      W0 + ["editable|ann|1", "request|bob|1", "deny|bob|1|bob", "deny|ann|1|bob", "deny|ann|1|bob", "deny|ann|7|bob", "requests|ann"]),
     ("after a denial the same user may place the request again",
      W0 + ["editable|ann|1", "request|bob|1", "deny|ann|1|bob", "request|bob|1", "requests|ann"])], "collab-cloud")

row("D8-REVIT-CENSUS-0549", R, "w", "WorksharingDisplayOptions",
    "Dino 8 colours an element by one of four display modes: off gives none, owners gives the colour of the owner's place in the order users made local copies (six colours repeating) or the free colour when unowned, checkout gives the colour for free, mine or others relative to a viewer, and worksets gives the colour of the workset's place in the list; an unknown mode, element or viewer is refused.",
    "the colours of the reference application, the model updates mode, the legend and the drawing of the colours",
    [("display off gives none; an unknown mode is refused and keeps the mode",
      W1 + ["ecolour|1|ann", "display|colourful", "ecolour|1|ann", "display|off", "ecolour|99|ann"]),
     ("owners mode colours by the owner's place among the local copies and unowned elements get the free colour",
      W1 + ["display|owners", "ecolour|1|ann", "ecolour|2|ann", "ecolour|3|ann", "local|cy", "local|d4", "local|d5", "local|d6", "local|d7", "editable|d7|3", "ecolour|3|ann"]),
     ("checkout mode colours free, mine and others relative to the viewer and refuses a viewer without a local copy",
      W1 + ["display|checkout", "ecolour|1|ann", "ecolour|1|bob", "ecolour|3|ann", "ecolour|1|zed"]),
     ("worksets mode colours by the place of the workset in the list",
      W1 + ["display|worksets", "ecolour|1|ann", "ecolour|2|ann", "ecolour|3|ann", "workset|W4", "workset|W5", "workset|W6", "workset|W7", "addelem|7|W7", "ecolour|7|ann"])], "collab-cloud")

row("D8-REVIT-CENSUS-0554", R, "w", "WorksharingDisplaySettings",
    "Dino 8 keeps three settable colours (free, mine, others) for the checkout display, accepting only a # and six hex digits, storing them in lower case, refusing another slot or form with a message, and using them at once in the checkout display.",
    "the dialog, the colours of the other display modes and how the colours are drawn",
    [("a valid colour is stored in lower case for each slot and shows in the checkout display",
      W1 + ["display|checkout", "colour|free|#A0B1C2", "colour|mine|#00ff7f", "colour|others|#ABCDEF", "ecolour|3|ann", "ecolour|1|ann", "ecolour|1|bob"]),
     ("another slot, a missing hash, wrong length, non-hex digit and short text are refused and the old colour stays",
      W1 + ["display|checkout", "colour|owner|#112233", "colour|free|112233", "colour|free|#12345", "colour|free|#1234567", "colour|free|#12345g", "colour|free|#12345G", "colour|free|", "colour|free|#12 456", "ecolour|3|ann", "colour|free|#00000f", "ecolour|3|ann"]),
     ("every hex digit class is accepted: digits, lower and upper case letters at both ends",
      W1 + ["display|checkout", "colour|free|#09afAF", "ecolour|3|ann", "colour|free|#0aFf9A", "ecolour|3|ann"])], "collab-cloud")

row("D8-REVIT-CENSUS-0563", R, "w", "SaveAsCentral",
    "Dino 8 saves the current model as a central file at a path: the path must be valid and different from the current central path, the model becomes a started model (network when it was not) with revision 1, a single history line, no owners and no requests or local copies, and its worksets and elements stay.",
    "writing the file, the folder permissions and the first local copies made from it",
    [("saving from a started model keeps worksets and elements, clears ownership and local copies and resets the revision",
      W1 + ["edit|ann|1|6", "sync|ann", "revision", "saveascentral|//srv/b.cen", "central", "revision", "history", "worksets", "owner|1", "locals", "describe", "requests|ann"]),
     ("the same path, an empty path and a control byte are refused and the model is unchanged",
      W1 + ["saveascentral|//srv/tower.cen", "saveascentral|", "saveascentral|a\x02b", "central", "owner|1"]),
     ("saving as central from a stand-alone model starts a network central file",
      W1 + ["edit|ann|1|6", "detach|ann|preserve", "central", "saveascentral|//srv/c.cen", "central", "describe", "history", "revision"]),
     ("requests, the open set, the last-viewed record and the active workset are cleared or kept as stated, and the first backup holds the saved values",
      W1 + ["edit|ann|1|6", "sync|ann", "active|Facade", "request|bob|1", "open|specify|Facade", "closefile", "open|editable|", "saveascentral|//srv/e.cen", "requests|ann", "openlist", "open|last|", "addelem|9|-", "elemws|9", "local|ann", "editable|ann|1", "requests|ann", "edit|ann|1|9", "sync|ann", "restore|1", "value|1", "history"])], "collab-cloud")

row("D8-REVIT-CENSUS-0564", R, "w", "CreateNewLocal",
    "Dino 8 makes a named local copy of the central model that remembers the central revision at the time; a user name is 1 to 64 bytes without control bytes or separators and has only one local copy; a not started model refuses.",
    "copying the file to the user's disk, naming the file and the opening that follows",
    [("a local copy remembers the revision it was made at and the list names the users in order",
      W1 + ["edit|ann|1|1", "sync|ann", "local|cy", "locals", "base|ann", "base|cy", "base|zed"]),
     ("a repeated, empty, over-long or separator user name is refused",
      W0 + ["local|ann", "local|", "local|" + "u" * 65, "local|a\x1eb", "local|a\x7fb", "local|a;b", "local|a,b", "local|a:b", "local|a=b", "local| tom ", "locals"])], "collab-cloud")

for rid, how, camel, stmt, c2 in [
    ("D8-REVIT-CENSUS-0565", "preserve", "DetachFromCentral", "Dino 8 detaches a model from its central file into a stand-alone model that is off, has no owners, history or local copies, restarts at revision 1, carries the detaching user's local values and keeps its elements; an unknown user or option is refused.", None),
    ("D8-REVIT-CENSUS-0566", "preserve", "DetachPreserveWorksets", "Dino 8 detaches with the preserve option so that the stand-alone model keeps its worksets and each element's workset, and the active workset is kept.", None),
    ("D8-REVIT-CENSUS-0567", "discard", "DetachDiscardWorksets", "Dino 8 detaches with the discard option so that the stand-alone model has the single default workset and every element belongs to it.", None)]:
    if rid.endswith("0565"):
        cl = [("the detached model is off, carries the user's pending value and has no history or locals",
               W1 + ["edit|ann|1|77", "sync|ann", "edit|ann|1|78", "detach|ann|preserve", "central", "describe", "history", "locals", "revision", "owner|1", "locals"]),
              ("an unknown user or option is refused and the model stays started",
               W1 + ["detach|zed|preserve", "detach|ann|keep", "detach|ann|", "central", "locals"]),
              ("a stand-alone model refuses collaboration operations until it is started or saved as central",
               W1 + ["detach|ann|discard", "local|ann", "workset|Z", "editable|ann|1", "relinquish|ann|1", "relall|ann", "request|ann|1", "edit|ann|1|1", "restore|1", "addelem|8|-", "grant|ann|1|bob", "deny|ann|1|bob", "sync|ann", "active|Z", "enable|network|//srv/z.cen", "central", "describe"])]
    elif how == "preserve":
        cl = [("the worksets, each element's workset and the active workset are kept",
               W1 + ["active|Facade", "detach|bob|preserve", "describe", "worksets"]),
              ("the elements and values of the detaching user show in the preserved model",
               W1 + ["edit|bob|2|5", "detach|bob|preserve", "describe"]),
               ("the active workset is kept for new elements",
                W1 + ["active|Facade", "detach|ann|preserve", "saveascentral|//srv/d.cen", "addelem|9|-", "elemws|9"])]
    else:
        cl = [("one default workset remains and all elements belong to it",
               W1 + ["detach|ann|discard", "describe", "worksets"]),
              ("the values of the detaching user are kept",
               W1 + ["edit|bob|2|5", "detach|bob|discard", "describe"]),
               ("new elements join the one remaining workset",
                W1 + ["active|Facade", "detach|ann|discard", "saveascentral|//srv/d.cen", "addelem|9|-", "elemws|9"])]
    row(rid, R, "w", camel, stmt, "the file written, the prompt text, the effect on the original central file and other users",
        cl, "collab-cloud")

row("D8-REVIT-CENSUS-0569", R, "w", "OpenSpecify",
    "Dino 8 opens exactly the named worksets when opened with the specify option: a comma list of names (blanks around names ignored, case ignored), each must exist; the open set is reported in workset order, and an unknown name refuses and leaves the open set as it was.",
    "the dialog for choosing worksets and loading the file",
    [("the named worksets are open and listed in workset order, whatever the order and case given",
      W0 + ["open|specify|Facade, structure", "openlist", "open|specify|Workset1", "openlist", "open|specify|Workset1,Workset1", "openlist"]),
     ("an unknown name, an empty list and an empty part are refused and the open set stays",
      W0 + ["open|specify|Facade", "open|specify|Nope", "open|specify|", "open|specify|Facade,", "open|specify|,Facade", "openlist"])], "collab-cloud")

row("D8-REVIT-CENSUS-0570", R, "w", "OpenNewLocal",
    "Dino 8 opens with the new-local option by making a local copy for the named user and opening every workset; a repeated or invalid user name is refused and opens nothing.",
    "the file copy, the naming of the local file and the user interface",
    [("the option makes the copy and opens all worksets in workset order",
      W0[:3] + ["open|newlocal|cy", "locals", "openlist", "base|cy"]),
     ("an existing user, an empty name and a not started model are refused",
      W0 + ["open|closed|", "open|newlocal|ann", "open|newlocal|", "openlist", "locals"])], "collab-cloud")

row("D8-REVIT-CENSUS-0571", R, "w", "OpenLastViewed",
    "Dino 8 opens with the last-viewed option the worksets that were open when the file was last closed, and refuses it when no earlier session exists; closing records the open set and empties it.",
    "restoring the view state of windows and the per-user setting file",
    [("closing records the open set and the last-viewed option opens it again after other opens",
      W0 + ["open|last|", "open|specify|Structure,Facade", "closefile", "openlist", "open|closed|", "open|last|", "openlist", "open|editable|", "closefile", "open|last|"]),
     ("with no earlier close the option is refused; a close of nothing records an empty set",
      W0 + ["open|last|", "closefile", "open|last|", "openlist", "open|editable|", "open|last|", "openlist"])], "collab-cloud")

row("D8-REVIT-CENSUS-0572", R, "w", "OpenEditable",
    "Dino 8 opens every workset when opened with the editable option, reported in workset order, including worksets made afterwards.",
    "per-workset editability by other users and loading time",
    [("all worksets are opened in workset order",
      W0 + ["open|editable|", "openlist"]),
     ("worksets made after the open are part of the next editable open",
      W0 + ["open|specify|Facade", "workset|Late", "openlist", "open|editable|", "openlist"])], "collab-cloud")

row("D8-REVIT-CENSUS-0573", R, "w", "OpenClosed",
    "Dino 8 opens no workset when opened with the closed option and reports an empty list; an unknown open option is refused with a message.",
    "unloading of geometry and the speed of opening",
    [("the closed option empties the open set",
      W0 + ["open|editable|", "open|closed|", "openlist"]),
     ("an unknown option is refused and the open set stays",
      W0 + ["open|editable|", "open|everything|", "open|Closed|", "open||", "openlist"])], "collab-cloud")

row("D8-REVIT-CENSUS-0574", R, "w", "SaveReminderInterval",
    "Dino 8 keeps a save reminder interval that accepts only 0 (off), 15, 30, 60 or 120 minutes, starts at 30, and reports a save as due when the interval is above zero and the minutes since the last save reach it.",
    "the dialog drawn at the due moment and the clock",
    [("the five declared values are accepted and a refused value keeps the interval",
      ["enable|network|//s/a", "savereminder|15", "savereminder|0", "savereminder|120", "savereminder|45", "savereminder|1", "savereminder|121", "savereminder|abc"]),
     ("a save is due exactly from the interval on, never when off, and the start value is 30",
      ["enable|network|//s/a", "savedue|29", "savedue|30", "savedue|31", "savereminder|15", "savedue|14", "savedue|15", "savereminder|0", "savedue|1000", "savereminder|60", "savedue|59", "savedue|60"])], "collab-cloud")

row("D8-REVIT-CENSUS-0575", R, "w", "SynchronizeReminderInterval",
    "Dino 8 keeps a synchronise reminder interval that accepts only 0 (off), 30, 60, 120 or 240 minutes, starts at 60, and reports a synchronise as due when the interval is above zero and the minutes since the last synchronise reach it.",
    "the dialog drawn at the due moment and the clock",
    [("the five declared values are accepted and a refused value keeps the interval",
      ["enable|network|//s/a", "syncreminder|30", "syncreminder|0", "syncreminder|240", "syncreminder|15", "syncreminder|45", "syncreminder|241", "syncreminder|x"]),
     ("a synchronise is due exactly from the interval on, never when off, and the start value is 60",
      ["enable|network|//s/a", "syncdue|59", "syncdue|60", "syncdue|61", "syncreminder|30", "syncdue|29", "syncdue|30", "syncreminder|0", "syncdue|1000", "syncreminder|240", "syncdue|239", "syncdue|240"])], "collab-cloud")

row("D8-REVIT-CENSUS-0576", R, "w", "MakeElementsEditable",
    "Dino 8 gives a user ownership of an element when it is free and the user's local copy is as new as the element's last change; it is idempotent for the owner and refuses another user's element, an element changed in the central model since the copy, an unknown element and a user without a local copy.",
    "the dialog that asks, the borrowing of whole worksets and the effect on the drawing",
    [("a free element becomes owned, repeating is accepted and the owner list shows it",
      W0 + ["editable|ann|1", "editable|ann|1", "owner|1", "owned|ann", "editable|ann|2", "owned|ann"]),
     ("another user's element, an unknown element and a user without a copy are refused",
      W0 + ["editable|ann|1", "editable|bob|1", "editable|ann|99", "editable|zed|1", "owner|1"]),
     ("an element changed centrally after the local copy was made needs a synchronise first, and then works",
      W0 + ["editable|ann|1", "edit|ann|1|5", "syncwith|ann|x|on", "owner|1", "editable|bob|1", "sync|bob", "editable|bob|1", "owner|1", "editable|ann|1"]),
     ("an element added after the copy was made is as new as the copy only when added before it",
      ["enable|network|//s/a", "local|ann", "addelem|1|-", "editable|ann|1", "local|bob", "editable|bob|1", "editable|bob|1", "relinquish|ann|1", "editable|bob|1", "owner|1"]),
     ("an element added at a later revision is newer than an older local copy",
      ["enable|network|//s/a", "local|ann", "local|bob", "addelem|1|-", "editable|ann|1", "edit|ann|1|1", "sync|ann", "addelem|2|-", "editable|bob|2", "sync|bob", "editable|bob|2", "editable|ann|2"])], "collab-cloud")

row("D8-REVIT-CENSUS-0577", R, "w", "ElementOwnership",
    "Dino 8 reports which user owns an element, or none, through its life: free at first, the user after make-editable, the requester after a grant, none after a release, a restore or a synchronise with relinquish; an unknown element reports none.",
    "colouring by owner and the properties display",
    [("the owner follows make-editable, grant and release",
      W0 + ["owner|1", "editable|ann|1", "owner|1", "request|bob|1", "grant|ann|1|bob", "owner|1", "relinquish|bob|1", "owner|1", "owner|99"]),
     ("a synchronise with relinquish releases and a plain one keeps",
      W0 + ["editable|ann|1", "editable|ann|2", "edit|ann|1|2", "syncwith|ann|x|off", "owner|1", "owner|2", "syncwith|ann|y|on", "owner|1", "owner|2"])], "collab-cloud")

row("D8-REVIT-CENSUS-0593", R, "w", "CentralFilePath",
    "Dino 8 reports the central file path as the mode word and the trimmed path, off when not started, and a new path after save-as-central.",
    "the file dialog, relative and network path forms and path length limits of operating systems",
    [("the path is the trimmed text given at the start in either mode and off before it",
      ["central", "enable|network|  //srv/m.cen\t", "central"]),
     ("a new central path replaces it and keeps the mode",
      ["enable|cloud|cloud:m", "saveascentral|cloud:n", "central", "saveascentral|cloud:n", "central"]),
     ("the cloud mode path is reported with the cloud word",
      ["enable|cloud|cloud:m/1", "central"])], "collab-cloud")

row("D8-REVIT-CENSUS-0594", R, "w", "RelinquishOwnership",
    "Dino 8 lets an owner release one element, which becomes free for others; it refuses a user who is not the owner, an element with an unsynchronised change, an unknown element and a user without a local copy.",
    "releasing borrowed worksets and notices to the others",
    [("the owner releases and another user can then take it",
      W0 + ["editable|ann|1", "relinquish|ann|1", "owner|1", "editable|bob|1", "owner|1"]),
     ("a non-owner, an unknown element, a free element and an unknown user are refused",
      W0 + ["editable|ann|1", "relinquish|bob|1", "relinquish|ann|99", "relinquish|ann|2", "relinquish|zed|1", "owner|1"]),
     ("an element with a pending change must be synchronised first",
      W0 + ["editable|ann|1", "edit|ann|1|3", "relinquish|ann|1", "sync|ann", "owner|1", "relinquish|ann|1", "owner|1"])], "collab-cloud")

row("D8-REVIT-CENSUS-0595", R, "w", "CentralModel",
    "Dino 8 treats the central model as the shared master: element values change in it only by a synchronise or a restore; a user's pending edit shows in that user's own view but not in the central value; an edit needs ownership.",
    "the file on disk, the loss of the central file and the rules of who may open it",
    [("a pending edit shows locally and reaches the central value only at a synchronise",
      W1 + ["edit|ann|1|11", "value|1", "lvalue|ann|1", "lvalue|bob|1", "sync|ann", "value|1", "lvalue|bob|1"]),
     ("an edit without ownership, of an unknown element or by an unknown user is refused",
      W1 + ["edit|bob|1|3", "edit|ann|3|3", "edit|ann|99|3", "edit|zed|1|3", "value|1", "value|99", "lvalue|ann|99", "lvalue|zed|1"]),
     ("a second edit of the same element before a synchronise replaces the first",
      W1 + ["edit|ann|1|11", "edit|ann|1|12", "sync|ann", "value|1", "history"])], "collab-cloud")

# ---------------- issue rows (project store) ----------------
row("D8-REVIT-CENSUS-0587", R, "p", "CreateIssue",
    "Dino 8 creates an issue with a title (1 to 64 bytes, no control bytes or separators) on an element number, a named view, a point of a sheet or a point of a model, numbering issues i1, i2 in order; a bad title, an unknown kind, a sheet that was not published and bad numbers are refused with a message.",
    "the dialog, the assignee, status workflow, the snapshot of the view and the sync with a cloud service",
    [("an issue on each kind of place is made, numbered in order and the log starts with created",
      ["publish|A-101|Plan", "issue|Crack|element|12||", "issue|Check view|view|Level 1||", "issue|Pin|pinsheet|A-101|1.5|2", "issue|Spot|pinmodel|1|2|-3", "reopen|i1", "reopen|i2", "reopen|i3", "reopen|i4", "ilog|i1"]),
     ("a bad title, unknown kind, unknown sheet, element number of zero and bad coordinates are refused and the numbering is not used up",
      ["issue||element|1||", "issue|a:b|element|1||", "issue|T|zone|1||", "issue|T|pinsheet|A-9|1|1", "publish|A-9|Plan", "issue|T|pinsheet|A-9|x|1", "issue|T|element|0||", "issue|T|element|x||", "issue|T|view|||", "issue|T|pinmodel|1|2|", "issue|T|element|7||", "issue|T|element|1||", "reopen|i1", "reopen|i2", "reopen|i3"]),
     ("an unknown issue reference is refused",
      ["reopen|i1", "reopen|x1", "reopen|i0", "reopen|", "ilog|i1"])], "collab-cloud")

row("D8-FORMA-CENSUS-0031", F, "p", "IssuePushpins",
    "Dino 8 places an issue pushpin at a point on a published sheet (sheet number and x, y) or at a point in a model (x, y, z) and gives back that place as text when the issue is reopened, with the numbers written with at most six decimals; an unpublished sheet or a bad number is refused.",
    "opening the view on a click, the camera of the stored view and the pin drawing",
    [("a sheet pin and a model pin give back their place with trimmed decimals",
      ["publish|S1|Site plan", "issue|Pin A|pinsheet|S1|10.250000|-3", "issue|Pin B|pinmodel|0.1234567|2|3.5", "issue|Pin C|pinmodel|-0|0|0", "reopen|i1", "reopen|i2", "reopen|i3"]),
     ("an unpublished sheet and bad numbers are refused",
      ["issue|P|pinsheet|S1|1|1", "publish|S1|Plan", "issue|P|pinsheet|S1|1|", "issue|P|pinsheet|S1|1.|1", "issue|P|pinsheet|S1|.5|1", "issue|P|pinmodel|a|1|1", "issue|P|pinmodel|1|1|1e3", "issue|P|pinmodel|1|1|123456789012345678901", "reopen|i1"])], "collab-cloud")

row("D8-FORMA-CENSUS-0033", F, "p", "IssueAttachments",
    "Dino 8 keeps attachments on an issue, each a name and a size of 1 to 52428800 bytes, listed in the order added and recorded in the issue's log next to its creation; a bad name, size or issue is refused.",
    "the files themselves, photos, thumbnails and the transfer",
    [("attachments are listed in order with their sizes and the log shows each addition",
      ["issue|Leak|view|Roof||", "attach|i1|photo1.png|1", "attach|i1|notes.pdf|52428800", "attachments|i1", "ilog|i1"]),
     ("a size of zero or over the limit, a bad name, a bad size text and an unknown issue are refused and nothing is added",
      ["issue|Leak|view|Roof||", "attach|i1|a|0", "attach|i1|a|52428801", "attach|i1||5", "attach|i1|a:b|5", "attach|i1|a|x", "attach|i1|a|", "attach|i2|a|5", "attachments|i1", "attachments|i2", "ilog|i1"])], "collab-cloud")

# ---------------- edit-session rows ----------------
row("D8-FORMA-CENSUS-0010", F, "e", "SelectTool",
    "Dino 8 selects one element of the current proposal by number, replacing the earlier selection and reporting the selected numbers; an element that is not in the proposal (also a base-scene item or one of another proposal) is refused and the selection stays.",
    "picking by a click in the view, the highlighting and the status text",
    [("selecting replaces the selection and reports it",
      E0 + ["selected", "select|1", "select|3", "selected"]),
     ("an element that is not in the proposal, a base item and a number of zero are refused and the selection stays",
      E1 + ["select|3", "select|1", "select|9", "select|0", "selected", "select|x"]),
     ("elements of another proposal are not selectable until it is used",
      E0 + ["proposal|Option B", "use|2", "select|3", "addbox|Own|0|0|1|1|1", "select|6", "use|1", "select|6", "select|3", "selected"])], "direct-modeling")

row("D8-FORMA-CENSUS-0011", F, "e", "MultiSelect",
    "Dino 8 adds an element to the selection or removes it when it is chosen again with the toggle, keeping the order of choosing, and applies the following attribute edits and moves to all selected elements; an element not in the proposal is refused.",
    "the modifier key and the rectangle selection",
    [("toggling adds in order and removes a chosen element, keeping the order of the others",
      E0 + ["toggle|1", "toggle|3", "toggle|2", "toggle|3", "toggle|3", "selected"]),
     ("an attribute edit and a move apply to every selected element",
      E0 + ["toggle|1", "toggle|2", "set|floors|7", "move|1|2", "get|1|floors", "get|2|floors", "get|3|floors", "get|1|poly", "get|2|poly", "get|3|poly"]),
     ("an unknown element is refused and the selection stays; clearing empties it",
      E0 + ["toggle|1", "toggle|9", "toggle|0", "selected", "clearsel", "selected", "set|floors|2"])], "direct-modeling")

row("D8-FORMA-CENSUS-0012", F, "e", "PropertiesPanel",
    "Dino 8 shows the name, function, floors, footprint area and gross floor area of an element and edits name (a valid name), function (one of housing, office, retail, civic, industry) and floors (a whole number 1 to 200) of the selected elements together, refusing anything else with nothing changed; the area is the polygon area and the gross area is that times floors.",
    "the panel layout, other attributes, units and the order of fields",
    [("area and gross area follow the footprint and floors, and edits change name, function and floors",
      E0 + ["get|1|area", "get|1|gross", "get|1|name", "get|1|function", "get|2|gross", "select|1", "set|name|  Tower ", "set|function|office", "set|floors|4", "get|1|name", "get|1|function", "get|1|floors", "get|1|gross"]),
     ("a bad name, function, floors (0, 201, text, empty), unknown attribute and an empty selection are refused and change nothing",
      E0 + ["set|floors|2", "select|1", "set|name|", "set|name|a;b", "set|function|park", "set|function|Housing", "set|floors|0", "set|floors|201", "set|floors|x", "set|floors|", "set|floors|3.5", "set|colour|red", "get|1|name", "get|1|function", "get|1|floors", "depth", "addbox|Top|0|0|1|1|200", "addbox|Over|0|0|1|1|201", "addbox|Low|0|0|1|1|1", "addbox|Zero|0|0|1|1|0", "get|4|floors", "get|5|floors", "depth"]),
     ("the floors limits 1 and 200 are accepted and the whole edit is one undo step",
      E0 + ["toggle|1", "toggle|2", "set|floors|200", "set|floors|1", "get|1|floors", "depth", "undo", "get|2|floors", "undo", "get|2|floors"])], "direct-modeling")

row("D8-FORMA-CENSUS-0014", F, "e", "MoveTool",
    "Dino 8 moves the selected elements by a typed distance, adding it to every footprint vertex, and with snapping rounds each distance to the nearest multiple of a positive grid (halves rounding up) first; it refuses an empty selection, a bad number and a grid that is not above zero.",
    "dragging a handle, snapping to other geometry and the drawing of the move",
    [("a typed move adds the distance to every vertex of the selected elements only",
      E0 + ["select|2", "move|1.5|-2", "get|1|poly", "get|2|poly", "get|2|area"]),
     ("snapping rounds each distance to the grid, halves up, also for negative values",
      E0 + ["select|1", "movesnap|2.4|-2.6|1", "get|1|poly", "movesnap|0.5|-0.5|1", "get|1|poly", "movesnap|7|7|5", "get|1|poly", "movesnap|2.5|2.4999|0.5", "get|1|poly"]),
     ("an empty selection, bad numbers, a zero or negative grid are refused",
      E0 + ["move|1|1", "select|1", "move|a|1", "move|1|", "movesnap|1|1|0", "movesnap|1|1|-1", "movesnap|1|1|x", "movesnap|x|1|1", "get|1|poly", "depth"]),
     ("a decimal number is at most 20 bytes, digits with an optional minus and one point with digits after it; other forms are refused",
      E0 + ["select|1", "move|0.123456789012345678|0", "get|1|poly", "move|0.1234567890123456789|0", "move|1.5x|0", "move|1x|0", "move|1..5|0", "move|-|0", "move|.|0", "move|-1.|0", "move|1.5.5|0", "move|--1|0", "move|+1|0", "move|1e2|0", "move|-0|0", "move|-1.5|-2.50", "move| 1|0", "get|1|poly"])], "direct-modeling")

row("D8-FORMA-CENSUS-0015", F, "e", "RotateTool",
    "Dino 8 rotates the selected elements about a vertical axis through the mean of their footprint vertices by a typed angle in degrees (positive counter-clockwise), by the closed form of a plane rotation; a bad angle or an empty selection is refused.",
    "dragging the rotation, the snapping of angles and rotation about a chosen pivot",
    [("quarter and half turns give the exact corners about the vertex mean",
      E0 + ["select|1", "rotate|90", "get|1|poly", "rotate|90", "get|1|poly", "rotate|-180", "get|1|poly", "rotate|360", "get|1|poly"]),
     ("an oblique angle follows the rotation formula and keeps the footprint area",
      E0 + ["select|2", "rotate|30", "get|2|poly", "get|2|area", "rotate|-30", "get|2|poly", "rotate|45", "get|2|poly"]),
     ("two selected elements turn about their common vertex mean; bad angle and empty selection are refused",
      E0 + ["rotate|10", "toggle|1", "toggle|2", "rotate|180", "get|1|poly", "get|2|poly", "rotate|a", "rotate|", "depth"])], "direct-modeling")

row("D8-FORMA-CENSUS-0016", F, "e", "CopyPaste",
    "Dino 8 copies the selected elements and pastes them into a chosen proposal with new numbers, keeping name, function, floors and footprint; pasting into the current proposal selects the new elements; an empty selection or clipboard and an unknown proposal are refused.",
    "copying between documents, the offset of pasted items and the system clipboard",
    [("pasted copies keep their attributes and get new numbers in the same proposal, which become the selection",
      E0 + ["select|1", "set|floors|5", "toggle|2", "copy", "paste|1", "selected", "get|4|floors", "get|4|poly", "get|5|name", "total"]),
     ("pasting into another proposal leaves the selection and the first proposal as they are",
      E0 + ["proposal|Option B", "select|1", "copy", "paste|2", "selected", "visible", "use|2", "visible", "get|4|name", "total"]),
     ("an empty selection, an empty clipboard and an unknown proposal are refused",
      E0 + ["copy", "paste|1", "select|1", "copy", "paste|2", "paste|0", "visible"]),
     ("a paste is one undo step and the copied elements are unchanged by later edits to the originals",
      E0 + ["select|1", "copy", "move|100|0", "paste|1", "get|4|poly", "get|1|poly", "undo", "visible", "redo", "visible"])], "direct-modeling")

row("D8-FORMA-CENSUS-0017", F, "e", "UndoCommand",
    "Dino 8 undoes the last edit, one step at a time, across drawing, attribute change, move, rotate, vertex edit, paste, delete, proposal creation and removing a base item, restoring the earlier scene, and refuses when there is nothing to undo; selection is not an edit.",
    "undo of file operations, the history list and grouped steps",
    [("each kind of edit is undone in reverse order and the depth counts them",
      E0 + ["depth", "select|1", "set|floors|9", "move|5|5", "rotate|90", "movev|1|0|-1|-1", "depth", "get|1|poly", "undo", "get|1|poly", "undo", "undo", "undo", "get|1|floors", "get|1|poly", "depth"]),
     ("a draw, paste, delete and proposal are undone too and selection changes do not count",
      E0 + ["select|1", "toggle|2", "copy", "paste|1", "delete", "proposal|B", "depth", "undo", "undo", "undo", "visible", "undo", "undo", "visible", "depth", "selected"]),
     ("with nothing to undo the command is refused and nothing changes; undoing a base-item removal restores it",
      E1 + ["demolish|1", "visible", "undo", "visible", "undo", "undo", "undo", "undo", "undo", "undo", "undo", "undo", "visible", "undo", "depth"])], "direct-modeling")

row("D8-FORMA-CENSUS-0018", F, "e", "RedoCommand",
    "Dino 8 reapplies the last undone edit, one step at a time, refuses when nothing was undone, and loses the undone steps as soon as a new edit is made; undoing and redoing give back the same scene.",
    "redo shortcuts, the history list and grouped steps",
    [("redo reapplies undone edits in order and refuses at the end",
      E0 + ["select|1", "set|floors|9", "move|5|5", "undo", "undo", "depth", "redo", "get|1|floors", "get|1|poly", "redo", "get|1|poly", "redo", "depth"]),
     ("a new edit clears what could be redone",
      E0 + ["select|1", "set|floors|9", "undo", "depth", "move|1|1", "depth", "redo", "get|1|floors"]),
     ("redo with nothing undone is refused; a selection change does not clear redo",
      E0 + ["redo", "select|1", "set|floors|3", "undo", "select|2", "toggle|1", "depth", "redo", "get|1|floors"]),
     ("redoing a deletion drops the deleted element from the selection, and undoing a drawing does too",
      E0 + ["select|1", "delete", "undo", "select|1", "redo", "selected", "visible", "addbox|N|0|0|1|1|1", "select|4", "selected", "undo", "selected", "visible", "redo", "selected", "visible"])], "direct-modeling")

row("D8-FORMA-CENSUS-0019", F, "e", "DeleteCommand",
    "Dino 8 deletes the selected elements from the current proposal, empties the selection, returns how many were removed, and the totals (count and gross floor area) follow; it refuses an empty selection; one undo restores them.",
    "confirmation prompts, deleting from other tables and analysis recomputation",
    [("selected elements are removed and the totals update",
      E0 + ["total", "toggle|1", "toggle|3", "delete", "selected", "visible", "total", "get|1|name"]),
     ("an empty selection is refused and nothing changes",
      E0 + ["delete", "total", "depth"]),
     ("one undo restores all deleted elements with their data, in place",
      E0 + ["toggle|1", "toggle|2", "delete", "undo", "visible", "total", "get|2|poly", "redo", "visible"])], "direct-modeling")

row("D8-FORMA-CENSUS-0020", F, "e", "VertexEditing",
    "Dino 8 moves one footprint vertex of an element to typed coordinates so that the footprint area, the gross floor area and the totals follow; a vertex number out of range, an unknown element and bad coordinates are refused and change nothing.",
    "dragging corners, snapping, keeping the polygon simple and the display of dimensions",
    [("moving a corner changes the polygon, its area and the totals by the shoelace formula",
      E0 + ["get|1|area", "movev|1|2|12|8", "get|1|poly", "get|1|area", "get|1|gross", "total", "movev|1|0|-2|-2", "get|1|area", "get|1|poly"]),
     ("vertex 4, a negative vertex, an unknown element and bad coordinates are refused",
      E0 + ["movev|1|4|1|1", "movev|9|0|1|1", "movev|1|0|a|1", "movev|1|0|1|", "get|1|poly", "depth"]),
     ("the edit is one undo step and an element of the base scene cannot be edited",
      E1 + ["movev|3|3|0|11", "get|3|area", "undo", "get|3|area", "movev|1|0|1|1", "get|1|poly"])], "direct-modeling")

row("D8-FORMA-CENSUS-0021", F, "e", "TypedDimensionEntry",
    "Dino 8 reads a typed length as a decimal number with an optional unit m, cm or mm (metres when none) that must be above zero, gives it in metres, and finds the end point of a typed length and direction angle from a start point by the polar formula; bad text, zero, a negative length and a bad angle are refused.",
    "typing during every drawing tool, the on-screen entry field and other units or expressions",
    [("lengths with and without a unit are given in metres",
      ["dim|12.5", "dim|12.5m", "dim|250cm", "dim|1500mm", "dim|0.001", "dim|7", "dim|3.1234567m"]),
     ("zero, negative, empty, unit-only, double unit, space and exponent forms are refused",
      ["dim|0", "dim|0cm", "dim|-3", "dim|", "dim|m", "dim|cm", "dim|mm", "dim|1 m", "dim|1e3", "dim|1.m", "dim|.5", "dim|5km", "dim|5mm5"]),
     ("the end point follows the polar formula in all quadrants and refuses a negative length or text",
      ["polar|0|0|10|0", "polar|0|0|10|90", "polar|1|1|2|180", "polar|0|0|2|-90", "polar|3|4|0|33", "polar|0|0|10|30", "polar|-5|2.5|3|225", "polar|0|0|-1|0", "polar|0|0|a|0", "polar|0|0|1|", "polar|a|0|1|0"])], "direct-modeling")

row("D8-FORMA-CENSUS-0024", F, "e", "BaseScene",
    "Dino 8 keeps a base scene of existing items shared beneath every proposal: all proposals list the base items first, adding a base item or editing a proposal never changes another proposal, and the totals add the base items' gross floor area to the proposal's own.",
    "terrain, trees and the import of existing context, and drawing the base scene differently from a proposal",
    [("every proposal lists the base items first and then its own elements",
      E1 + ["proposal|B", "visible", "use|2", "visible", "addbox|Own|0|0|2|2|1", "visible", "use|1", "visible"]),
     ("the totals count the base items and the proposal's own elements by gross floor area",
      E1 + ["total", "get|1|gross", "get|2|gross", "proposal|B", "use|2", "total", "addbox|Own|0|0|2|2|3", "total", "use|1", "total"]),
     ("a base item cannot be selected as proposal content and shows its data through get",
      E1 + ["select|1", "get|1|name", "get|2|poly", "get|9|name", "addbase|bad||0|1|1|1", "addbase|Big|0|0|1|1|201", "addbase|Z|0|0|0|1|1", "addbase|Z|0|0|1|-1|1", "visible"])], "direct-modeling")

row("D8-FORMA-CENSUS-0052", F, "e", "RemoveContextBuilding",
    "Dino 8 removes a base-scene item from the current proposal only, so that it is missing from that proposal's list and totals but present in the others; removing a non-base item or the same item twice is refused; an undo brings it back.",
    "the drawing of a demolition, phasing and analyses that react to it",
    [("the item is missing from the proposal's list and totals only",
      E1 + ["proposal|B", "demolish|1", "visible", "total", "use|2", "visible", "total", "use|1", "visible"]),
     ("a proposal element, an unknown number and a repeated removal are refused",
      E1 + ["demolish|3", "demolish|99", "demolish|1", "demolish|1", "visible", "depth"]),
     ("undo and redo restore and remove it again",
      E1 + ["demolish|2", "total", "undo", "total", "redo", "total", "visible"])], "direct-modeling")

row("D8-FORMA-CENSUS-0039", F, "e", "MeasureTool",
    "Dino 8 measures with a calibration scale (a known real length over the length measured on the drawing, both above zero, starting at 1): distance between two points, the area of a polygon of at least three points (times the scale squared) and the angle at the middle of three points in degrees from 0 to 180; bad numbers, too few points and an arm without length are refused.",
    "picking points in the viewer, 3D models, units, snapping and the on-screen readout",
    [("the calibration sets the scale used by distances and areas, with the starting scale 1",
      ["scale", "dist|0|0|3|4", "calibrate|10|4", "scale", "dist|0|0|3|4", "parea|0 0;4 0;4 3", "calibrate|0|1", "calibrate|1|0", "calibrate|a|1", "calibrate|3|7", "scale"]),
     ("the polygon area follows the shoelace formula for either orientation and refuses fewer than three points or bad numbers",
      ["parea|0 0;10 0;10 5;0 5", "parea|0 5;10 5;10 0;0 0", "parea|0 0;4 0", "parea|0 0;4 0;x 1", "parea|", "parea|0 0;4;1 1", "parea|0 0;1 0;1 1;0 1;-3 0.5"]),
     ("the angle covers acute, right, obtuse, straight and reflex arms and refuses wrong counts and zero-length arms",
      ["angle|1 0;0 0;0 1", "angle|1 0;0 0;1 1", "angle|1 0;0 0;-1 1", "angle|1 0;0 0;-1 0", "angle|1 0;0 0;1 0", "angle|0 1;0 0;1 0", "angle|1 0;0 0;0 -1", "angle|1 0;0 0", "angle|0 0;0 0;1 1", "angle|1 1;0 0;0 0", "angle|1 0;0 0;0 1;5 5", "angle|5 5;3 5;3 9", "angle|2 1;0 0;-1 2", "angle|4 4;1 2;5 -3", "angle|1 0;0 0;0 1;x", "parea|0 0;1 0;1 1;x", "parea|2 3;5 3;5 7;2 7", "parea|-1 -1;2 -1;2 3"])], "direct-modeling")

# ---------------- project-store rows ----------------
row("D8-FORMA-CENSUS-0001", F, "p", "CreateProject",
    "Dino 8 creates a project in a chosen hub with a name (1 to 64 bytes, no separators, different from every project name of that hub ignoring case) and an optional template (blank, residential, mixed_use or campus), numbers projects p1, p2 in order and opens the new project with no sites; an unknown hub, template or bad or repeated name is refused.",
    "the window, the hub list from a service, the contents of a template and the first site's creation",
    [("a project is created with and without a template and becomes the current project with no sites",
      P0 + ["current", "pinfo|p1", "pinfo|p2", "pinfo|p3", "createproject|Field office|Harbour|blank", "pinfo|p3", "recent"]),
     ("an unknown hub, unknown or wrongly cased template, empty name, separator name and a repeated name in the same hub are refused, the same name in another hub is not",
      ["addhub|Studio", "addhub|Field office", "createproject|Nowhere|A|-", "createproject|Studio|A|villa", "createproject|Studio|A|Blank", "createproject|Studio||-", "createproject|Studio|A;B|-", "createproject|Studio|Harbour|-", "createproject|Studio|HARBOUR|-", "createproject|Field office|Harbour|-", "recent", "pinfo|p2"]),
     ("hubs are unique ignoring case and need valid names",
      ["addhub|Studio", "addhub|studio", "addhub|", "addhub|a|b", "createproject|studio|X|-"])], "interop-migration")

row("D8-FORMA-CENSUS-0002", F, "p", "SitesList",
    "Dino 8 lists the sites of a project as number, name, location and last edit time, newest edit first and then by name, leaves deleted sites out, and opens a site by its number making it the current site; site names are unique inside a project ignoring case; unknown, bad or deleted sites are refused.",
    "thumbnails, the date display, one-click opening in the interface and sorting by other columns",
    [("sites are listed newest edit first, equal times by name, with their location",
      P0 + ["addsite|p1|Quay|North shore|100", "addsite|p1|Dock|South shore|300", "addsite|p1|Alley|West end|300", "sites|p1", "sites|p2", "editsite|s1|400", "sites|p1", "editsite|s1|399", "editsite|s1|400", "editsite|s1|x", "editsite|s1|", "editsite|s9|5", "siteproposal|s1|a;b", "siteproposal|s1|", "siteproposal|s9|A", "siteproposal|s1|One", "siteproposal|s1|ONE", "siteproposals|s1"]),
     ("opening a site makes it current and refuses unknown or malformed references",
      P0 + ["addsite|p1|Quay|North shore|100", "opensite|s1", "current", "opensite|s2", "opensite|x1", "opensite|s0", "opensite|1", "current", "pinfo|x", "pinfo|p0", "pinfo|p1"]),
     ("repeated names (any case), bad names, bad locations, bad times and unknown projects are refused",
      P0 + ["addsite|p1|Quay|North|5", "addsite|p1|QUAY|North|5", "addsite|p2|Quay|North|5", "addsite|p1||North|5", "addsite|p1|X||5", "addsite|p1|X|North|-5", "addsite|p1|X|North|", "addsite|p9|X|North|5", "addsite|q1|X|North|5", "addsite|p1|a;b|North|5", "sites|p1"]),
     ("sites with equal names compare by bytes so upper case sorts before lower case",
      P0 + ["addsite|p1|b|x|7", "addsite|p1|B2|x|7", "addsite|p1|a|x|7", "addsite|p1|A|x|7", "sites|p1"])], "interop-migration")

row("D8-FORMA-CENSUS-0004", F, "p", "DeleteSite",
    "Dino 8 deletes a site only when confirmed (the word yes), takes it and its proposals out of the lists, keeps it in a bin and recovers it while at most 30 days (2592000 seconds) have passed since the deletion, refusing later recovery, an unconfirmed deletion, an unknown site and a name that has been taken again.",
    "the confirmation window, the purge after the limited time and notification of other people",
    [("an unconfirmed deletion is refused and a confirmed one removes the site from the list and the current site",
      P0 + ["addsite|p1|Quay|North|100", "addsite|p1|Dock|South|200", "opensite|s1", "deletesite|s1|no|500", "deletesite|s1||500", "deletesite|s1|YES|500", "sites|p1", "deletesite|s1|yes|500", "current", "sites|p1", "opensite|s1", "deletesite|s1|yes|600", "addsite|p1|Late|x|100", "deletesite|s3|yes|99", "deletesite|s3|yes|x", "deletesite|s3|yes|100", "bin|100", "sites|p1"]),
     ("recovery works at exactly 30 days and not a second later, and not before the deletion",
      P0 + ["addsite|p1|Quay|North|100", "deletesite|s1|yes|1000", "bin|1000", "bin|2593000", "bin|2593001", "recover|s1|999", "recover|s1|2593001", "bin|2593000", "recover|s1|2593000", "sites|p1", "bin|2593000"]),
     ("a site's proposals go with it and return on recovery; a name taken again blocks recovery",
      P0 + ["addsite|p1|Quay|North|100", "siteproposal|s1|Scheme 1", "siteproposal|s1|Scheme 2", "siteproposals|s1", "deletesite|s1|yes|200", "siteproposals|s1", "addsite|p1|quay|Elsewhere|201", "recover|s1|300", "deletesite|s2|yes|301", "recover|s1|302", "siteproposals|s1", "recover|s1|303", "recover|s9|303", "recover|x|303", "addsite|p1|Keep|x|400", "addsite|p1|Gone|x|401", "deletesite|s3|yes|402", "recover|s3|402", "bin|402"]),
     ("the bin lists deleted sites in order of deletion and a time that is not a number gives an empty list",
      P0 + ["addsite|p1|A|x|1", "addsite|p1|B|x|2", "addsite|p1|C|x|3", "deletesite|s3|yes|10", "deletesite|s1|yes|10", "deletesite|s2|yes|5", "bin|11", "bin|x", "recover|s1|abc", "bin|3000000"])], "interop-migration")

row("D8-FORMA-CENSUS-0053", F, "p", "HomePage",
    "Dino 8 keeps the home page lists: the five most recently opened projects, newest first without repeats, where creating or opening a project or a site of it counts as opening, and a quick site creation that adds a site to the most recent project; it refuses a quick site when no project has been opened.",
    "thumbnails, the layout of the page and the lists from a cloud service",
    [("opening moves a project to the front without repeats and the list stops at five",
      ["addhub|H"] + ["createproject|H|P%d|-" % i for i in range(1, 7)] + ["recent", "openproject|p3", "recent", "openproject|p3", "recent", "openproject|p1", "recent", "openproject|p9", "openproject|x", "recent"]),
     ("opening a site brings its project to the front",
      ["addhub|H", "createproject|H|P1|-", "createproject|H|P2|-", "addsite|p1|S|x|1", "recent", "opensite|s1", "recent", "current"]),
     ("a quick site goes into the most recent project and is refused when none was opened",
      ["quicksite|Q|x|1", "addhub|H", "createproject|H|P1|-", "createproject|H|P2|-", "quicksite|Q|x|5", "sites|p2", "sites|p1", "quicksite|Q|x|6", "quicksite||x|6", "openproject|p1", "quicksite|Q|x|7", "sites|p1"]),
     ("references and times of several digits work: twelve projects, a twelve digit time, and a thirteen digit time refused",
      ["addhub|H"] + ["createproject|H|P%d|-" % i for i in range(1, 13)] + ["openproject|p12", "openproject|p10", "recent", "pinfo|p12", "addsite|p12|S|x|999999999999", "addsite|p12|T|x|1000000000000", "addsite|p12|U|x|99999999999", "opensite|s1", "sites|p12", "current"])], "interop-migration")

row("D8-FORMA-CENSUS-0036", F, "p", "SheetsTool",
    "Dino 8 holds sheets by number and title: publishing a number makes version 1, publishing it again makes the next version with the new title, the list is in byte order of the numbers with the latest title and version, and any earlier version's title can be read; bad names and unknown versions are refused.",
    "the drawings themselves, publishing from models and the viewing of sheets",
    [("a published sheet lists its latest title and version, sorted by number",
      ["sheets", "publish|A-2|Section", "publish|A-10|Plan", "publish|A-1|Cover", "sheets", "publish|A-2|Section B", "sheets"]),
     ("earlier versions stay reachable by number and version; wrong versions and sheets are refused",
      ["publish|A-1|One", "publish|A-1|Two", "publish|A-1|Three", "sheetver|A-1|1", "sheetver|A-1|3", "sheetver|A-1|0", "sheetver|A-1|4", "sheetver|A-1|x", "sheetver|A-2|1"]),
     ("an empty or separator number or title is refused and nothing is published",
      ["publish||T", "publish|N|", "publish|a:b|T", "publish|N|a;b", "publish|" + "n" * 65 + "|T", "sheets"])], "interop-migration")

row("D8-FORMA-CENSUS-0037", F, "p", "SheetVersionSets",
    "Dino 8 issues the latest version of every sheet as a named set that stays unchanged when sheets are published again; set names are unique and valid, and an issue with no sheets, a repeated or a bad set name and an unknown set are refused.",
    "revision clouds, transmittal records and who receives a set",
    [("a set freezes the latest versions at the time and later publishing does not change it",
      ["publish|A-1|One", "publish|A-2|Two", "issueset|Set 1", "publish|A-1|Three", "publish|A-3|New", "issueset|Set 2", "setcontents|Set 1", "setcontents|Set 2", "sheets"]),
     ("no sheets, a repeated name, a bad name and an unknown set are refused",
      ["issueset|S", "publish|A-1|One", "issueset|S", "issueset|S", "issueset|", "issueset|a:b", "setcontents|T", "setcontents|S"])], "interop-migration")

row("D8-FORMA-CENSUS-0040", F, "p", "ModelBrowser",
    "Dino 8 keeps the element tree of a model as nodes with a number, a parent (0 for a root) and a name, lists it depth first with depth numbers, children in number order, and isolates one node so that only it and its descendants are shown, until the isolation is removed; bad numbers, repeated numbers, unknown parents and bad names are refused.",
    "the panel, expanding and collapsing, search, visibility in the 3D view and hidden states",
    [("the tree is listed depth first with depths and children ordered by number",
      ["tree", "node|1|0|Site", "node|5|1|Block", "node|2|1|Road", "node|7|5|Floor", "node|3|0|Other", "node|4|2|Lane", "tree"]),
     ("isolating a node shows it and its descendants and unisolating shows all",
      ["node|1|0|A", "node|2|1|B", "node|3|2|C", "node|4|0|D", "shown", "isolate|2", "shown", "isolate|4", "shown", "isolate|9", "shown", "unisolate", "shown"]),
     ("zero or repeated numbers, unknown parents, bad names and bad numbers are refused and the tree stays",
      ["node|0|0|A", "node|1|0|A", "node|1|0|B", "node|2|9|B", "node|2|1|", "node|2|1|a|b", "node|x|0|A", "node|3|y|A", "tree"])], "interop-migration")

# ---------------- random scripts ----------------


def fuzz_w(seed, n):
    r = random.Random(seed)
    users = ["ann", "bob", "cy", "zed"]
    ids = ["1", "2", "3", "4", "5", "99", "x"]
    wsn = ["Workset1", "Structure", "Facade", "Late", "nope", "-"]
    cmds = ["enable|network|//srv/f%d.cen" % seed, "local|ann", "local|bob", "workset|Structure", "workset|Facade"]
    for i in range(n):
        k = r.choice(["addelem", "editable", "editable", "edit", "edit", "sync", "syncwith", "relinquish", "relall", "request", "grant", "deny", "restore", "local", "workset", "active", "open", "closefile",
                      "ecolour", "display", "colour", "gray", "grayed", "value", "lvalue", "owner", "owned", "requests", "history", "revision", "describe", "savereminder", "syncreminder", "savedue", "syncdue", "detach", "saveascentral", "syncsettings", "base", "elemws"])
        u, e = r.choice(users), r.choice(ids)
        if k == "addelem": c = "addelem|%s|%s" % (r.choice(["1", "2", "3", "4", "5"]), r.choice(wsn))
        elif k == "editable": c = "editable|%s|%s" % (u, e)
        elif k == "edit": c = "edit|%s|%s|%d" % (u, e, r.randint(0, 50))
        elif k == "sync": c = "sync|" + u
        elif k == "syncwith": c = "syncwith|%s|%s|%s" % (u, r.choice(["", "note", "a:b", "ok"]), r.choice(["on", "off"]))
        elif k == "relinquish": c = "relinquish|%s|%s" % (u, e)
        elif k == "relall": c = "relall|" + u
        elif k == "request": c = "request|%s|%s" % (u, e)
        elif k in ("grant", "deny"): c = "%s|%s|%s|%s" % (k, u, e, r.choice(users))
        elif k == "restore": c = "restore|%d" % r.randint(0, 5)
        elif k == "local": c = "local|" + r.choice(["cy", "dee", "ann", ""])
        elif k == "workset": c = "workset|" + r.choice(["Late", "late", "Roof", "x\x1ey"])
        elif k == "active": c = "active|" + r.choice(wsn)
        elif k == "open": c = "open|%s|%s" % (r.choice(["specify", "last", "editable", "closed", "newlocal", "bad"]), r.choice(["Facade", "Structure,Late", "Workset1, facade", "eve", "nope"]))
        elif k == "closefile": c = "closefile"
        elif k == "ecolour": c = "ecolour|%s|%s" % (e, u)
        elif k == "display": c = "display|" + r.choice(["off", "owners", "checkout", "worksets", "bad"])
        elif k == "colour": c = "colour|%s|%s" % (r.choice(["free", "mine", "others", "x"]), r.choice(["#102030", "#ABCDEF", "bad", "#12345"]))
        elif k == "gray": c = "gray|" + r.choice(["on", "off"])
        elif k == "grayed": c = "grayed|" + e
        elif k in ("value", "owner", "elemws"): c = "%s|%s" % (k, e)
        elif k == "lvalue": c = "lvalue|%s|%s" % (u, e)
        elif k in ("owned", "requests", "base"): c = "%s|%s" % (k, u)
        elif k in ("history", "revision", "describe", "closefile"): c = k
        elif k in ("savereminder", "syncreminder"): c = "%s|%d" % (k, r.choice([0, 15, 30, 45, 60, 120, 240]))
        elif k in ("savedue", "syncdue"): c = "%s|%d" % (k, r.choice([0, 14, 15, 29, 30, 59, 60, 119, 120, 500]))
        elif k == "detach": c = "detach|%s|%s" % (u, r.choice(["preserve", "discard", "x"])) if r.random() < 0.15 else "revision"
        elif k == "saveascentral": c = "saveascentral|" + r.choice(["//srv/n%d.cen" % r.randint(0, 3), "", "//srv/f%d.cen" % seed]) if r.random() < 0.3 else "central"
        elif k == "syncsettings": c = "syncsettings|%s|%s" % (r.choice(["", "note", "a;b"]), r.choice(["on", "off"]))
        cmds.append(c)
    return cmds


def fuzz_e(seed, n):
    r = random.Random(seed)
    nums = ["0", "1", "2", "2.5", "-3", "10", "0.5", "7", "abc", "", "-0.25"]
    ids = ["1", "2", "3", "4", "5", "6", "7", "8", "99"]
    cmds = ["addbox|A|0|0|10|5|3", "addbox|B|20|0|4|4|2", "addbase|Old|50|50|10|10|2", "addbox|C|0|20|6|2|10"]
    for i in range(n):
        k = r.choice(["addbox", "addbase", "proposal", "use", "select", "toggle", "toggle", "clearsel", "set", "set", "move", "movesnap", "rotate", "movev", "copy", "paste", "delete", "demolish",
                      "undo", "undo", "redo", "depth", "selected", "visible", "total", "get", "dim", "polar", "calibrate", "dist", "parea", "angle", "scale"])
        if k in ("addbox", "addbase"): c = "%s|%s|%s|%s|%s|%s|%s" % (k, r.choice(["N1", "N2", "", "a\x1eb"]), r.choice(nums), r.choice(nums), r.choice(nums), r.choice(nums), r.choice(["1", "2", "5", "0", "201", "x"]))
        elif k == "proposal": c = "proposal|" + r.choice(["P2", "p2", "P3", ""])
        elif k == "use": c = "use|" + r.choice(["1", "2", "3", "0"])
        elif k in ("select", "toggle", "demolish"): c = "%s|%s" % (k, r.choice(ids))
        elif k == "set": c = "set|%s|%s" % (r.choice(["name", "function", "floors", "x"]), r.choice(["office", "housing", "5", "0", "Name Z", "", "park", "200"]))
        elif k == "move": c = "move|%s|%s" % (r.choice(nums), r.choice(nums))
        elif k == "movesnap": c = "movesnap|%s|%s|%s" % (r.choice(nums), r.choice(nums), r.choice(["1", "0.5", "5", "0", "2.5"]))
        elif k == "rotate": c = "rotate|" + r.choice(["90", "180", "-90", "45", "30", "360", "a", "0"])
        elif k == "movev": c = "movev|%s|%s|%s|%s" % (r.choice(ids), r.choice(["0", "1", "2", "3", "4"]), r.choice(nums), r.choice(nums))
        elif k == "paste": c = "paste|" + r.choice(["1", "2", "3"])
        elif k == "get": c = "get|%s|%s" % (r.choice(ids), r.choice(["name", "function", "floors", "area", "gross", "poly", "x"]))
        elif k == "dim": c = "dim|" + r.choice(["5", "5m", "50cm", "500mm", "0", "-1", "x", "1.5cm"])
        elif k == "polar": c = "polar|%s|%s|%s|%s" % (r.choice(nums), r.choice(nums), r.choice(nums), r.choice(["0", "90", "30", "-45", "180"]))
        elif k == "calibrate": c = "calibrate|%s|%s" % (r.choice(["1", "2", "10", "0", "x"]), r.choice(["1", "4", "3", "0"]))
        elif k == "dist": c = "dist|%s|%s|%s|%s" % (r.choice(nums), r.choice(nums), r.choice(nums), r.choice(nums))
        elif k == "parea": c = "parea|" + r.choice(["0 0;4 0;4 3", "0 0;1 0", "0 0;5 0;5 5;0 5", "1 1;2 2;x 3"])
        elif k == "angle": c = "angle|" + r.choice(["1 0;0 0;0 1", "1 0;0 0;-1 0", "0 0;0 0;1 1", "2 2;1 1;1 2"])
        else: c = k
        cmds.append(c)
    return cmds


def fuzz_p(seed, n):
    r = random.Random(seed)
    cmds = ["addhub|H", "addhub|G", "createproject|H|P1|-", "createproject|G|P2|campus"]
    refs = ["p1", "p2", "p3", "s1", "s2", "s3", "s9", "i1", "i2", "i3", "x"]
    tm = ["0", "10", "500", "2592010", "2592011", "x", "100"]
    for i in range(n):
        k = r.choice(["createproject", "openproject", "addsite", "quicksite", "sites", "opensite", "editsite", "siteproposal", "siteproposals", "deletesite", "bin", "recover", "publish", "sheets", "sheetver", "issueset",
                      "setcontents", "issue", "reopen", "attach", "attachments", "ilog", "node", "tree", "isolate", "unisolate", "shown", "recent", "current", "pinfo"])
        t = r.choice(tm)
        if k == "createproject": c = "createproject|%s|%s|%s" % (r.choice(["H", "G", "Z"]), r.choice(["P1", "P3", "p1", "Q"]), r.choice(["-", "blank", "campus", "x"]))
        elif k in ("openproject", "opensite", "siteproposals", "sites", "pinfo", "reopen", "attachments", "ilog"): c = "%s|%s" % (k, r.choice(refs))
        elif k == "addsite": c = "addsite|%s|%s|%s|%s" % (r.choice(["p1", "p2", "p9"]), r.choice(["S1", "S2", "s1", ""]), r.choice(["north", "south"]), t)
        elif k == "quicksite": c = "quicksite|%s|%s|%s" % (r.choice(["Q1", "Q2"]), "loc", t)
        elif k == "editsite": c = "editsite|%s|%s" % (r.choice(refs), t)
        elif k == "siteproposal": c = "siteproposal|%s|%s" % (r.choice(refs), r.choice(["A", "a", "B"]))
        elif k == "deletesite": c = "deletesite|%s|%s|%s" % (r.choice(refs), r.choice(["yes", "no"]), t)
        elif k == "bin": c = "bin|" + t
        elif k == "recover": c = "recover|%s|%s" % (r.choice(refs), t)
        elif k == "publish": c = "publish|%s|%s" % (r.choice(["A-1", "A-2", "B"]), r.choice(["T1", "T2", ""]))
        elif k == "sheetver": c = "sheetver|%s|%s" % (r.choice(["A-1", "A-2", "Z"]), r.choice(["1", "2", "3", "0"]))
        elif k == "issueset": c = "issueset|" + r.choice(["S1", "S2", ""])
        elif k == "setcontents": c = "setcontents|" + r.choice(["S1", "S2", "S3"])
        elif k == "issue": c = "issue|%s|%s|%s|%s|%s" % (r.choice(["T", "U", ""]), r.choice(["element", "view", "pinsheet", "pinmodel", "zone"]), r.choice(["3", "V1", "A-1", "1.5", "x"]), r.choice(["2", "0", "x"]), r.choice(["3", "-1", ""]))
        elif k == "attach": c = "attach|%s|%s|%s" % (r.choice(refs), r.choice(["f.png", "", "g"]), r.choice(["1", "52428800", "52428801", "0", "x"]))
        elif k == "node": c = "node|%s|%s|%s" % (r.choice(["1", "2", "3", "4", "5", "0"]), r.choice(["0", "1", "2", "3", "9"]), r.choice(["Nd", ""]))
        elif k == "isolate": c = "isolate|" + r.choice(["1", "2", "3", "7"])
        else: c = k
        cmds.append(c)
    return cmds


FUZZ = {"w": [("fuzzw%02d" % i, fuzz_w(7000 + i, 70)) for i in range(14)],
        "e": [("fuzze%02d" % i, fuzz_e(8000 + i, 70)) for i in range(14)],
        "p": [("fuzzp%02d" % i, fuzz_p(9000 + i, 70)) for i in range(14)]}

# ---------------- emit ----------------


def cstr(s):
    out = []
    for ch in s.encode("utf-8", "surrogateescape"):
        if 0x20 <= ch < 0x7F and chr(ch) not in '"\\?':
            out.append(chr(ch))
        else:
            out.append("\\%03o" % ch)
    return '"' + "".join(out) + '"'


def camel_row(r):
    return "FamCensusSixtyNine" + r["camel"]


def build():
    scen = []     # (id, cmds)
    rows = []
    for r in ROWS:
        cl = []
        for k, (text, cmds) in enumerate(r["clauses"], 1):
            sid = "%s_c%d" % (r["id"][3:].replace("-", "").lower(), k)
            scen.append((sid, cmds))
            cl.append({"id": "c%d" % k, "text": text, "scenario": sid})
        kc = len(r["clauses"]) + 1
        names = [n for n, _c in FUZZ[r["model"]]]
        model_word = {"w": "worksharing", "e": "edit-session", "p": "project-store"}[r["model"]]
        cl.append({"id": "c%d" % kc, "text": "the whole %s model agrees with the oracle on %d shared random scripts of 70 commands each, valid and refused alike" % (model_word, len(names)), "fuzz": r["model"]})
        rows.append(dict(r, clause_list=cl))
    used = {n for n in set(sum([[s for s in [c.get("fuzz")]] for r in rows for c in r["clause_list"]], [])) if n}
    for m in sorted(used):
        for n, cmds in FUZZ[m]:
            scen.append((n, cmds))
    return scen, rows


def expected(cmds):
    return orc.run(cmds)


def emit():
    scen, rows = build()
    H = ["// GENERATED by tools/xo/family_harness/gen_censussixtynine.py - do not edit; regenerate with the script.",
         "// Scripts of the census69 family with the texts the oracle printed for each command (oracle_censussixtynine.py).",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censussixtynine_types.h"', "", "namespace fam_censussixtynine {", "",
         "inline const std::vector<Scenario> k_scenarios = {"]
    nsteps = nfail = 0
    for sid, cmds in scen:
        H.append("    {%s, {" % cstr(sid))
        for c, ok, text in expected(cmds):
            H.append("        {%s, %s, %s}," % (cstr(c), "true" if ok else "false", cstr(text)))
            nsteps += 1
            nfail += 0 if ok else 1
        H.append("    }},")
    H.append("};")
    H.append("")
    H.append("}  // namespace fam_censussixtynine")
    T = ["// GENERATED by tools/xo/family_harness/gen_censussixtynine.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's scripts from data/fam_censussixtynine_data.h.",
         '#include "data/fam_censussixtynine_data.h"', '#include "fam_censussixtynine_support.h"', '#include "test_registry.h"', ""]
    out_rows = []
    for r in rows:
        T.append("D8_EXTRA_TEST(%s) {" % camel_row(r))
        for c in r["clause_list"]:
            T.append("  // clause: %s %s" % (r["id"], c["id"]))
            if "scenario" in c:
                T.append('  fam_censussixtynine::Run("%s", "%s", "%s");' % (r["id"], c["id"], c["scenario"]))
            else:
                for n, _x in FUZZ[c["fuzz"]]:
                    T.append('  fam_censussixtynine::Run("%s", "%s", "%s");' % (r["id"], c["id"], n))
        T.append("}")
        T.append("")
        nrow = len(out_rows)
        split = "D8-%s-SPLITB-%04d" % (r["program"].upper(), SPLIT0 + nrow)
        notes = ("P2 census69 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censussixtynine_tests.cpp, scripts from tools/xo/family_harness/gen_censussixtynine.py "
                 "(oracle: oracle_censussixtynine.py, a separately written model); clauses %s all asserted; narrowed to the kernel's own %s model, remainder in open row %s") % (
            camel_row(r), ", ".join(c["id"] for c in r["clause_list"]), {"w": "worksharing", "e": "edit-session", "p": "project-store"}[r["model"]], split)
        out_rows.append({"id": r["id"], "split_id": split, "test": "extra::" + camel_row(r), "program": r["program"], "statement": r["statement"], "rest": r["rest"],
                         "factory": r["factory"], "model": r["model"], "op": "the kernel's own " + {"w": "worksharing", "e": "edit-session", "p": "project-store"}[r["model"]] + " model (collab_session_model.h)",
                         "corpus": "fam_censussixtynine_tests.cpp: %d scripts of commands on the kernel model (data/fam_censussixtynine_data.h), %d of them specific to this row and %d random ones shared by the family; every command's result or refusal text is compared with the oracle's" % (
                             len(r["clause_list"]) - 1 + len(FUZZ[r["model"]]), len(r["clause_list"]) - 1, len(FUZZ[r["model"]])),
                         "tolerance": {"class": "EXACT", "threshold": "every result and refusal text equal to the oracle's; numbers are written with six decimals from closed forms the oracle computes with its own math library"},
                         "clauses": [{"id": c["id"], "text": c["text"]} for c in r["clause_list"]], "notes": notes})
    return "\n".join(H) + "\n", "\n".join(T) + "\n", out_rows, (len(scen), nsteps, nfail)


def main():
    data, tests, rows, stats = emit()
    paths = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtynine_data.h"): data,
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtynine_tests.cpp"): tests,
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtynine_rows.json"): json.dumps(rows, indent=1, ensure_ascii=False) + "\n",
    }
    if "--check" in sys.argv:
        bad = [p for p, c in paths.items() if not os.path.exists(p) or open(p, encoding="utf-8").read() != c]
        if bad:
            print("DIFFERS: %s" % bad)
            sys.exit(1)
        print("up to date")
        return
    for p, c in paths.items():
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(c)
    print("rows %d, scenarios %d, steps %d, refused steps %d" % (len(rows), stats[0], stats[1], stats[2]))


if __name__ == "__main__":
    main()
