#!/bin/bash
# presubmit.sh: the author's mandatory self-check (fails closed). See tools/xo/README.md.
# Usage: tools/xo/presubmit.sh [--manifest tools/xo/batch.json] [--worktree DIR] [--integration-ref REF] [--base REF]
#                              [--test-binary PATH] [--skip N,N] [--legacy-ok]
# Exit 0 only if every check passes. One line per failure; last line is PRESUBMIT PASS or PRESUBMIT FAIL.
exec python3 "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/presubmit.py" "$@"
