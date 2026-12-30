#!/bin/bash
# kv.sh push <ref> <label>   full verification (kernel shards + 12 app section groups, evidence lines in the logs) of <ref>
#       pushes ONLY to refs/heads/kverify/<label>-<time> (throwaway ref); prints the run id.
# kv.sh wait <run-id>        blocks <= 100 s, prints status/conclusion
# kv.sh results <run-id>     per-job summary lines + every FAIL line
R=mlegere9789-collab/miniature-pancake
K=$(cd "$(dirname "$0")" && pwd)
case "$1" in
 push)
  br="$2"; label="$(echo "$3" | tr -cd 'A-Za-z0-9_-')-$(date +%H%M%S)"
  [ -n "$br" ] && [ -n "$3" ] || { echo "usage: kv.sh push <ref> <label>"; exit 2; }
  git cat-file -e "$br^{commit}" || { echo "bad ref $br"; exit 1; }
  tmp=$(mktemp -d); git show "$br:.github/workflows/kernel-verify.yml" > $tmp/in.yml || exit 1
  python3 $K/patch_kv.py $tmp/in.yml $tmp/out.yml || exit 1
  idx=$(mktemp); rm -f $idx; export GIT_INDEX_FILE=$idx
  git read-tree "$br" && git update-index --add --cacheinfo 100644,$(git hash-object -w $tmp/out.yml),.github/workflows/kernel-verify.yml
  tree=$(git write-tree); unset GIT_INDEX_FILE; rm -rf $idx $tmp
  c=$(git commit-tree "$tree" -p "$br" -m "kverify: $label")
  git push origin "$c:refs/heads/kverify/$label" 2>&1 | tail -1
  for i in 1 2 3 4 5 6 7 8 9 10; do sleep 6
    id=$(gh api "repos/$R/actions/runs?branch=kverify/$label&per_page=1" --jq '.workflow_runs[0].id // empty' 2>/dev/null)
    [ -n "$id" ] && { gh api "repos/$R/actions/runs/$id" --jq '"run \(.id) \(.status) \(.head_sha[0:8])"'; exit 0; }
  done; echo "run not visible yet: check kverify/$label";;
 wait)
  for i in $(seq 1 16); do
    s=$(gh api "repos/$R/actions/runs/$2" --jq '[.status,.conclusion]|@tsv'); case "$s" in completed*) echo "$s"; exit 0;; esac; sleep 6
  done; echo "$s";;
 results)
  gh api "repos/$R/actions/runs/$2/jobs" --paginate -q '.jobs[]|[.id,.name,.conclusion]|@tsv' | while IFS=$'\t' read -r id name c; do
    case "$name" in Shard*|App\ sections*) echo "== $name: $c"; gh api "repos/$R/actions/jobs/$id/logs" 2>/dev/null | sed -E 's/^\xEF\xBB\xBF//; s/^[0-9T:.-]+Z //' | grep -E "^(shard [0-9]+/[0-9]+ exit|group [0-9]+ exit|filter |FAIL|FAILED)" | head -20;; *) echo "== $name: $c";; esac
  done;;
 *) sed -n 2,6p "$0";;
esac
