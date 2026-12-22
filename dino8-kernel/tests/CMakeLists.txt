add_executable(dino8_kernel_tests test_basic.cpp test_registry.cpp)
target_link_libraries(dino8_kernel_tests PRIVATE dino8_kernel)

# Every tests/extra/*.cpp is compiled into the test binary and self-registers
# (D8_EXTRA_TEST in test_registry.h), so a new test is its own small
# translation unit and needs no edit to the ~99,000-line test_basic.cpp.
# CONFIGURE_DEPENDS re-runs the glob at build time, so a new file is picked up
# by a plain `ninja` without re-running cmake by hand. See README_extra.md.
file(GLOB DINO8_EXTRA_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/extra/*.cpp)
if(DINO8_EXTRA_TEST_SOURCES)
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_EXTRA_TEST_SOURCES})
endif()
target_include_directories(dino8_kernel_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# The capped-Loft regression (TestLoftPlanarCapsMeshClosedAndVolumeExact)
# checks what the APP's mesher (dino8-app's face-by-face BrepMesher, behind
# MeshOf()) makes of the kernel's solids, so compile that one self-contained
# translation unit (it needs only opennurbs and the kernel's public headers)
# into the test binary when the app sources are checked out next to the
# kernel. A standalone kernel checkout simply skips those checks.
set(DINO8_APP_BREP_MESHER ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/geom/BrepMesher.cpp)
if(EXISTS ${DINO8_APP_BREP_MESHER})
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_APP_BREP_MESHER})
  target_include_directories(dino8_kernel_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src)
  target_compile_definitions(dino8_kernel_tests PRIVATE DINO8_TEST_HAS_APP_MESHER=1)
endif()

# SQ10 mesh squad: the app's quadric-error decimator (geom/Remesh.cpp: opennurbs and the kernel's public headers only) so that
# extra/sq10_mesh_decimate_tests.cpp can check ReduceMesh's collapse against closed forms. Compiled out when the app sources are absent.
set(DINO8_APP_REMESH ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/geom/Remesh.cpp)
if(EXISTS ${DINO8_APP_REMESH})
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_APP_REMESH})
  target_include_directories(dino8_kernel_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src)
  target_compile_definitions(dino8_kernel_tests PRIVATE DINO8_TEST_HAS_APP_REMESH=1)
endif()

# The Dino Flow graph engine (dino8-app/src/flow: data model, solver, .dflow persistence, graph undo and the component palette)
# has no GUI dependency apart from FlowEditor/FlowPreview, which are not listed. Compiling it into this test binary lets the
# extra/sq6_splits_*.cpp tests build real graphs, solve them headlessly, save them to .dflow text, reload and undo. A standalone
# kernel checkout without the app sources skips those tests (DINO8_TEST_HAS_FLOW_ENGINE is then undefined). The same files and
# the same define are listed by other test groups; CMake drops duplicate source entries.
if(EXISTS ${DINO8_APP_BREP_MESHER} AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/flow/FlowGraph.cpp)
  get_filename_component(DINO8_SPLITS_APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src ABSOLUTE)
  target_sources(dino8_kernel_tests PRIVATE
    ${DINO8_SPLITS_APP_SRC}/flow/FlowData.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowGraph.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesCore.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesVector.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesCurve.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesSurface.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesSolver.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesRows.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesRows2.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesRows3.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesBlender.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesBlender2.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesBlender3.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesIntersect.cpp
    ${DINO8_SPLITS_APP_SRC}/flow/FlowNodesOutput.cpp
    ${DINO8_SPLITS_APP_SRC}/util/json_mini.cpp)
  target_compile_definitions(dino8_kernel_tests PRIVATE DINO8_TEST_HAS_FLOW_ENGINE=1)
endif()

# SQ6 cad squad: self-contained app sources whose behaviour the drafting rows are tested against (extra/sq6_cad_app_*.cpp): the hatch pattern
# library (drafting/HatchLibrary.cpp: needs only opennurbs and the kernel's public headers) and the Lisp interpreter (script/Lisp.cpp: standard
# library only). Skipped, with the tests compiled out, when the app sources are not checked out next to the kernel.
set(DINO8_APP_HATCH_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/drafting/HatchLibrary.cpp)
set(DINO8_APP_LISP ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/script/Lisp.cpp)
if(EXISTS ${DINO8_APP_HATCH_LIBRARY} AND EXISTS ${DINO8_APP_LISP})
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_APP_HATCH_LIBRARY} ${DINO8_APP_LISP})
  # The code-signature check (io/DigitalSignature.cpp) with the big-number and SHA-256 sources it is built on; app/Settings.h's ConfigDirectory() is
  # stubbed in extra/sq6_cad_app.cpp, as the application's own tests/test_digital_signature.cpp does.
  set(DINO8_APP_SIGNATURE ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/io/DigitalSignature.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/util/BigUint.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src/util/Sha256.cpp)
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_APP_SIGNATURE})
  target_include_directories(dino8_kernel_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src)
  target_compile_definitions(dino8_kernel_tests PRIVATE DINO8_TEST_HAS_APP_DRAFTING=1)
endif()

add_test(NAME dino8_kernel_smoke COMMAND dino8_kernel_tests)
add_executable(dino8_scratch_test scratch_test.cpp)
target_link_libraries(dino8_scratch_test PRIVATE dino8_kernel)
# Standalone BooleanCombineGeneral coverage sweep (a measurement harness,
# deliberately NOT registered with add_test - see its own top comment).
add_executable(dino8_general_boolean_sweep general_boolean_sweep.cpp)
target_link_libraries(dino8_general_boolean_sweep PRIVATE dino8_kernel)

# Edge continuity, second pass (rational-adjacent LoftMatched, derivative-row re-weighting): a small standalone executable
# so it builds in seconds instead of adding to the very large test_basic.cpp translation unit.
add_executable(dino8_continuity2_tests continuity2_tests.cpp)
target_link_libraries(dino8_continuity2_tests PRIVATE dino8_kernel)
add_test(NAME dino8_continuity2_tests COMMAND dino8_continuity2_tests)

# The Dino Flow graph engine (dino8-app/src/flow: data model, solver, .dflow persistence and every component of the
# palette) has no GUI dependency apart from FlowEditor/FlowPreview, which are not listed here. Compiling the engine into
# the kernel test binary (same arrangement as the app mesher above) lets the extra/sq6_nodes_*.cpp tests build real
# graphs, wire nodes, solve them headlessly, save them to .dflow text, reload them and compare the outputs with closed
# forms. A standalone kernel checkout without the app sources skips them (DINO8_TEST_HAS_FLOW_ENGINE is then undefined).
set(DINO8_APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../dino8-app/src)
if(EXISTS ${DINO8_APP_SRC}/flow/FlowGraph.cpp AND EXISTS ${DINO8_APP_BREP_MESHER})
  set(DINO8_FLOW_ENGINE_SOURCES
    ${DINO8_APP_SRC}/flow/FlowData.cpp
    ${DINO8_APP_SRC}/flow/FlowGraph.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesCore.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesVector.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesCurve.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSurface.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSolver.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesRows.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesRows2.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesRows3.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesBlender.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesBlender2.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesBlender3.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesIntersect.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesOutput.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq6.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq11Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq13Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq13More.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq15Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq17Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq21Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq24Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq26Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq26Flow2.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq27Flow.cpp
    ${DINO8_APP_SRC}/flow/FlowNodesSq27Flow2.cpp
    ${DINO8_APP_SRC}/util/json_mini.cpp)
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_FLOW_ENGINE_SOURCES})
  target_compile_definitions(dino8_kernel_tests PRIVATE DINO8_TEST_HAS_FLOW_ENGINE=1)
endif()

# SQ8 outscape: the dependency-free image codecs of the app (render/ImageIO.cpp with util/Inflate.cpp) so that extra/sq8_outscape_image_tests.cpp can write real
# .hdr and .exr files and check them with decoders written in the test. Skipped, with the tests compiled out, when the app sources are not checked out next to the kernel.
if(EXISTS ${DINO8_APP_SRC}/render/ImageIO.cpp AND EXISTS ${DINO8_APP_SRC}/util/Inflate.cpp)
  target_sources(dino8_kernel_tests PRIVATE ${DINO8_APP_SRC}/render/ImageIO.cpp ${DINO8_APP_SRC}/util/Inflate.cpp)
  target_include_directories(dino8_kernel_tests PRIVATE ${DINO8_APP_SRC})
  target_compile_definitions(dino8_kernel_tests PRIVATE DINO8_TEST_HAS_IMAGEIO=1)
endif()
