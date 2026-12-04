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
