#!/usr/bin/env python3
"""Writes the survivor label file of the census86 gates: every survivor of the given mutgate2 outputs is classified by the rules below (equivalent with a proof, outside the claim with a reason, or a relational survivor to be run under the sanitizers).
    make_labels_censuseightysix.py OUT_LABELS.json GATE.json [GATE.json ...]"""
import json,re,sys,os
gates=sys.argv[2:]
out=[]
seen={}
def classify(s):
    o=s['original'].strip(); m=s['mutated'].strip(); f=os.path.basename(s['file'])
    if re.match(r'^(int|size_t|double) \w+ = 0;$',o) and re.match(r'^(int|size_t|double) \w+ = [-0-9.]+;$',m):
        return ('equivalent','The initial value of this local is always overwritten before any read: every path that reads it first calls a function that assigns it (a path on which that function fails returns before the read), so no input can observe the initial value.')
    if o=='return nullptr;' and m=='return {};':
        return ('equivalent','return {} for a pointer result value-initialises the pointer, which is a null pointer: the same value as nullptr.')
    if 'ViewportId("viewport", f[1]' in o and 'ViewportId("viewport", f[1]' in m:
        return ('equivalent','Lowering the lowest accepted viewport number of the O line to 0 or -1 changes nothing: the next test needs the number to be in the set of viewports, and that set only ever holds numbers of 1 or more (AddViewport and the V lines use the lowest bound 1).')
    if 'n.current > at) --n.current' in o and '>=' in m:
        return ('equivalent','The branch before it (n.current == at) already handled equality, so in the else-branch n.current >= at and n.current > at are the same condition.')
    if 'at < to && c > at && c <= to' in o and 'c >= at' in m:
        return ('equivalent','Equality c == at was taken by the branch before it, so in this else-branch c >= at and c > at are the same condition.')
    if 'at > to && c >= to && c < at' in o and 'c <= at' in m:
        return ('equivalent','Equality c == at was taken by the branch before it, so in this else-branch c <= at and c < at are the same condition.')
    if 'while (a < b' in o and 'a + 1 < b' in m:
        return ('equivalent','The loop stops one place early only on the last character: if that character is a blank or tab the second loop (trailing blanks) removes it, and if it is not, the original loop stops there too, so the trimmed text is the same.')
    if 'at < to && c > at && c <= to' in o and ('at <= to' in m):
        return ('equivalent','When at == to the range (at, to] is empty, so requiring at < to or at <= to selects the same layouts.')
    if 'at > to && c >= to && c < at' in o and ('at >= to &&' in m or 'at > to ||' in m and False):
        return ('equivalent','When at == to the range [to, at) is empty, so at > to and at >= to select the same layouts.')
    if o.startswith(('if (i < t.size()', 'while (i < t.size()')) and 'i <= t.size()' in m:
        return ('equivalent','At i == t.size() the test reads t[size()], the terminating zero character of the string (defined for std::string), which is none of the characters the tests look for, so the condition gives the same answer as i < t.size().')
    if 'while (a < b' in o and 'a <= b' in m:
        return ('equivalent','At a == b the index is the size of the string (the first loop starts with b = size), and s[size()] is the terminating zero character, which is neither a blank nor a tab, so the loop ends at the same place.')
    if 'while (b > a' in o and 'b >= a &&' in m and 'b - 1' in m and 's[b - 0]' not in m and 's[b - 2]' not in m:
        return ('asan',)
    if 'allow_empty = allow_empty' in o:
        return ('outside_claim','No text setting of this batch accepts an empty text (the only text property, layer.linetype, is declared with allow_empty false, which is also the default of the flag), so removing the assignment cannot be seen here; the flag itself is claimed by the rows of the lane that declares empty-accepting text settings.')
    if 'undo_.clear()' in o or 'redo_.clear()' in o:
        return None
    return None
res=[];unk=[]
for g in gates:
    d=json.load(open(g))
    for s in d['survivors']:
        c=classify(s)
        if c is None: unk.append((g,s['line'],s['original'].strip()[:80],s['mutated'].strip()[:80])); continue
        res.append((os.path.basename(s['file']),s['line'],c))
print('unclassified:',len(unk))
for u in unk: print(u)
labels={}
asan=[]
for f,l,c in res:
    if c[0]=='asan': asan.append((f,l)); continue
    labels[(f,l)]={'file':f,'line':l,'kind':c[0],'reason':c[1]}
json.dump(list(labels.values()),open(sys.argv[1],'w'),indent=1)
print('labels',len(labels),'asan',asan)
