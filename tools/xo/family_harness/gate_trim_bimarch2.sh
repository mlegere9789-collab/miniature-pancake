#!/bin/bash
# gate_trim_bimarch2.sh <branch worktree> <gate worktree dir>: (re)creates the reduced git repository the mutation gate runs in. Files are copied
# byte for byte from the branch worktree; the repository gets one commit per call so mutgate2 can check cleanliness.
set -e
W=$1; G=$2
mkdir -p $G/dino8-kernel/include/dino8/kernel $G/dino8-kernel/src $G/dino8-kernel/tests/extra/data
[ -d $G/.git ] || git -C $G init -q
cp $W/dino8-kernel/include/dino8/kernel/sq15_bim_calc.h $W/dino8-kernel/include/dino8/kernel/sq30_bimarch2_calc.h $G/dino8-kernel/include/dino8/kernel/
cp $W/dino8-kernel/src/sq15_bim_layout.cpp $G/dino8-kernel/src/
cp $W/dino8-kernel/tests/test_registry.h $G/dino8-kernel/tests/
cp $W/dino8-kernel/tests/extra/fam_bimarch2_tests.cpp $G/dino8-kernel/tests/extra/
cp $W/dino8-kernel/tests/extra/data/fam_bimarch2_data.h $G/dino8-kernel/tests/extra/data/
cp $W/tools/xo/family_harness/gate_trim/mini_main.cpp $G/dino8-kernel/tests/
cp $W/tools/xo/family_harness/gate_trim/CMakeLists.dino8-kernel.txt $G/dino8-kernel/CMakeLists.txt
cp $W/tools/xo/family_harness/gate_trim/CMakeLists.tests.txt $G/dino8-kernel/tests/CMakeLists.txt
git -C $G add -A
git -C $G -c user.name=gate -c user.email=gate@example.invalid commit -q --allow-empty -m "gate tree for $(git -C $W rev-parse --short HEAD 2>/dev/null)" || true
