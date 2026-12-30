#!/bin/bash
# build_kernel.sh <worktree> <builddir> [targets...]  (ccache shared across all worktrees)
. /tmp/claude-0/s/182825443961/scratchpad/kb/env.sh
W=$1; B=$2; shift 2; T=${@:-dino8_kernel_tests}
cmake -S $W/dino8-kernel -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER_LAUNCHER=ccache >$B.cfg.log 2>&1 || { tail -20 $B.cfg.log; exit 1; }
cmake --build $B --target $T -j4 2>&1 | tail -15
