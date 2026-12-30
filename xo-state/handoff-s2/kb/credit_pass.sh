#!/bin/bash
# credit_pass.sh <full-run-id> <sha8> <outdir> <worktree-with-the-Register>   -> percent.json, credits.json in outdir
R=mlegere9789-collab/miniature-pancake; K=$(cd "$(dirname "$0")" && pwd)
run=$1; sha=$2; O=$3; W=$4; rm -rf $O; mkdir -p $O/logs; cd $O
gh api repos/$R/actions/runs/$run/jobs --paginate -q '.jobs[]|[.id,.name,.conclusion]|@tsv' > jobs.tsv
echo "jobs: $(awk -F'\t' '{print $3}' jobs.tsv | sort | uniq -c | tr '\n' ' ')"
: > kernel_all.log; : > app_all.log
while IFS=$'\t' read -r id name c; do
  case "$name" in "Shard "*) f=kernel_all.log;; "App sections"*) f=app_all.log;; *) continue;; esac
  gh api repos/$R/actions/jobs/$id/logs > logs/$id.log 2>/dev/null; cat logs/$id.log >> $f
done < jobs.tsv
sed -E 's/^\xEF\xBB\xBF//; s/^[0-9T:.-]+Z //' kernel_all.log > kernel_clean.log; sed -E 's/^\xEF\xBB\xBF//; s/^[0-9T:.-]+Z //' app_all.log > app_clean.log
python3 -I $K/recon.py $run $sha $O/ev kernel=$O/kernel_clean.log app=$O/app_clean.log
cd $W && python3 -I parity/tools/percent.py --register parity/register --evidence $O/ev --out $O/percent.json --credits-out $O/credits.json --run-id $run --commit $sha 2>&1 | tail -2
