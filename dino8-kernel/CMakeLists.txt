cmake_minimum_required(VERSION 3.20)
project(dino8_kernel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(DINO8_KERNEL_BUILD_TESTS "Build dino8-kernel tests" ON)
option(DINO8_KERNEL_BUILD_EXAMPLES "Build dino8-kernel example programs" ON)

include(FetchContent)

# Force BUILD_TESTING off before either dependency's CMakeLists.txt runs.
# Manifold's own CMakeLists calls include(CTest), which defines this as a
# cache variable defaulting ON; once it's ON, OpenNURBS' own CMakeLists
# appends opennurbs_plus_testheader.h to its precompiled-header list under
# `if (BUILD_TESTING)` (CMakeLists.txt:409-411/586-588) - a file that does
# not exist anywhere in the public OpenNURBS source tree (verified: not a
# clone problem, grepping the whole fetched tree finds zero files named
# that), so the PCH generation step fails with a hard "No such file or
# directory" the moment BUILD_TESTING is ON when opennurbs configures.
# Forcing it off here, before either FetchContent_MakeAvailable call,
# means neither dependency ever sees it ON, regardless of which one's
# CMakeLists happens to set it first on a given configure pass. Our own
# test target (dino8_kernel_tests, tests/CMakeLists.txt) is unaffected -
# it's gated by DINO8_KERNEL_BUILD_TESTS + enable_testing()/add_test(),
# never by this variable.
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

# Pin to a specific OpenNURBS tag rather than tracking a moving branch, so
# builds are reproducible. Bump this deliberately when the kernel needs a
# newer OpenNURBS feature.
#
# Two defects in that release are patched at configure time (cmake/patches/opennurbs-8.34.26223-thread-safety.patch):
# ON_Surface::IsSphere reads one double past its allocation (AddressSanitizer heap-buffer-overflow, reached from SAT export
# and from any caller that classifies a NURBS surface), and ON_NextContentSerialNumber is a non-atomic counter shared by all
# threads. PATCH_COMMAND runs cmake/ApplyPatch.cmake: idempotent (an already-patched tree is accepted) and a hard configure
# error when the patch no longer applies, so a version bump cannot silently drop the fixes. The check after
# FetchContent_MakeAvailable guards the one path PATCH_COMMAND does not cover (FETCHCONTENT_SOURCE_DIR_OPENNURBS pointing at
# an unpatched checkout).
FetchContent_Declare(
  opennurbs
  GIT_REPOSITORY https://github.com/mcneel/opennurbs.git
  GIT_TAG        23fc677ba06e49212296ca75fab7fb6c2851b4ce  # v8.34.26223.11001
  PATCH_COMMAND  ${CMAKE_COMMAND}
                   -DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/opennurbs-8.34.26223-thread-safety.patch
                   -DPATCH_NAME=opennurbs-thread-safety
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatch.cmake
)
FetchContent_MakeAvailable(opennurbs)

file(READ ${opennurbs_SOURCE_DIR}/opennurbs_revsurface.cpp _on_rev)
file(READ ${opennurbs_SOURCE_DIR}/opennurbs_statics.cpp _on_statics)
if(NOT _on_rev MATCHES "int j = 0; j < sc1; j\\+\\+" OR _on_rev MATCHES "int j = 0; j <= sc1; j\\+\\+"
   OR NOT _on_statics MATCHES "std::atomic<ON__UINT64> serial_number")
  message(FATAL_ERROR "openNURBS in ${opennurbs_SOURCE_DIR} does not carry cmake/patches/opennurbs-8.34.26223-thread-safety.patch "
                      "(IsSphere span loop bound / atomic content serial number). Remove FETCHCONTENT_SOURCE_DIR_OPENNURBS or apply the patch to it.")
endif()
unset(_on_rev)
unset(_on_statics)

# Manifold provides the real mesh-boolean algorithm OpenNURBS doesn't
# (see brep.h's comment for why). Scoped down to just the boolean engine:
# no 2D cross-sections (skips the Clipper2 dependency), no parallel
# backend (skips TBB), no test suite, no Python bindings, static linkage
# to match how we link everything else here.
set(MANIFOLD_CROSS_SECTION OFF CACHE BOOL "" FORCE)
set(MANIFOLD_PAR OFF CACHE BOOL "" FORCE)
set(MANIFOLD_TEST OFF CACHE BOOL "" FORCE)
set(MANIFOLD_PYBIND OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
  manifold
  GIT_REPOSITORY https://github.com/elalish/manifold.git
  GIT_TAG        11235e6b8ebea2dbed8aec4285685aafd3d95667  # v3.5.2
)
FetchContent_MakeAvailable(manifold)

# OpenNURBS' CMakeLists always builds a shared library/framework next to
# the static one we link; skip it to halve the dependency build.
if(TARGET OpenNURBS)
  set_target_properties(OpenNURBS PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

add_library(dino8_kernel STATIC
  src/curve.cpp
  src/curve_interpolate.cpp
  src/curve_classify.cpp
  src/iges.cpp
  src/acis_sat.cpp
  src/step_curve.cpp
  src/surface.cpp
  src/surface_edit.cpp
  src/surface_classify.cpp
  src/brep_seam.cpp
  src/surface_intersect.cpp
  src/brep.cpp
  src/mesh.cpp
  src/mesh_edit.cpp
  src/mesh_edit_sq13.cpp
  src/mesh_edit_sq13b.cpp
  src/mesh_sq15.cpp
  src/mesh_sq15b.cpp
  src/mesh_sq17.cpp
  src/mesh_sq21.cpp
  src/mesh_sq24.cpp
  src/mesh_sq26.cpp
  src/mesh_sq28.cpp
  src/modifiers_sq29.cpp
  src/colornodes_sq29.cpp
  src/cmpnodes_censusnineteen.cpp
  src/geonodes_sq29.cpp
  src/geonodes_more_sq29.cpp
  src/geonodes_census17.cpp
  src/cad2d_draft2d.cpp
  src/matrixnodes_sq30.cpp
  src/shadernodes_more_sq29.cpp
  src/mesh_sq29.cpp
  src/constraints_sq29.cpp
  src/animops_sq29.cpp
  src/renderanim2_sq30.cpp
  src/uisettings_sq44.cpp
  src/rigmath_sq31.cpp
  src/gh_censustwentyfour.cpp
  src/gh_censusfourteen.cpp
  src/gh_censusonehundredtwentynine.cpp
  src/calc_censusonehundredfiftythree.cpp
  src/gh_censusonehundredten.cpp
  src/rigsolve_fifteen.cpp
  src/objops_sq29.cpp
  src/meshobj_sq32.cpp
  src/select_sq17.cpp
  src/nodeeditor_census20.cpp
  src/vertex_weights.cpp
  src/threemf.cpp
  src/gltf.cpp
  src/mesh_unwrap.cpp
  src/deform.cpp
  src/delaunay.cpp
  src/boolean.cpp
  src/boolean_general.cpp
  src/boolean_diagnostics.cpp
  src/features.cpp
  src/rib.cpp
  src/boss.cpp
  src/fillet.cpp
  src/sweep.cpp
  src/file_io.cpp
  src/subd.cpp
  src/convex_hull.cpp
  src/point_cloud.cpp
  src/las.cpp
  src/dxf_doc.cpp
  src/radiance_hdr.cpp
  src/geo_marker.cpp
  src/dxf_purge.cpp
  src/zip_pkg.cpp
  src/bcf.cpp
  src/analysis_export.cpp
  src/csv_table.cpp
  src/checkout_ledger.cpp
  src/graph_text.cpp
  src/section_library.cpp
  src/geo_crs.cpp
  src/geo_features.cpp
  src/gcode_toolpath.cpp
  src/ifc_merge.cpp
  src/ifc_package.cpp
  src/edit_lock.cpp
  src/vector_export.cpp
  src/file_naming.cpp
  src/sheet_metal.cpp
  src/trimmed_offset.cpp
  src/offset_solid.cpp
  src/pattern.cpp
  src/follow_me.cpp
  src/split_by_curve.cpp
  src/planar_curve_boolean.cpp
  src/tessellation_refine.cpp
  src/arch_calc.cpp
  src/struct_calc.cpp
  src/sq24_bim_section.cpp
  src/sq24_bim_frame.cpp
  src/sq24_bim_climate.cpp
  src/sq24_bim_schedule.cpp
  src/sq24_bim_wind.cpp
  src/sq24_bim_arch.cpp
  src/sq26_bim_units.cpp
  src/sq26_bim_sunview.cpp
  src/sq26_bim_sched.cpp
  src/sq26_bim_illfile.cpp
  src/sq26_bim_osm.cpp
  src/sq26_bim_shade.cpp
  src/sq26_bim_mep.cpp
  src/sq26_bim_calc.cpp
  src/sq26_bim_climate.cpp
  src/sq13_bim.cpp
  src/sq15_bim_formula.cpp
  src/sq15_bim_layout.cpp
  src/sq15_bim_mep.cpp
  src/sq17_bim_mep.cpp
  src/sq17_bim_arch.cpp
  src/sq17_bim_site.cpp
  src/sq17_bim_marks.cpp
  src/sq17_bim_profile.cpp
  src/sq17_bim_stair.cpp
  src/sq17_bim_comfort.cpp
  src/sq17_bim_classify.cpp
  src/sq17_bim_area.cpp
  src/sq17_bim_section.cpp
  src/ifc_writer.cpp
  src/geom_ops.cpp
  src/units.cpp
  src/ux_select.cpp
  src/ux_settings.cpp
  src/interop_profile.cpp
  src/ux_snap.cpp
  src/ux_limits.cpp
  src/ux_text.cpp
  src/ux_camera.cpp
  src/ux_theme.cpp
  src/ux_history.cpp
  src/ux_dialog.cpp
  src/ux_perf.cpp
  src/ux_snap_index.cpp
  src/ux_keys.cpp
  src/ux_prefs.cpp
  src/ux_view.cpp
  src/ux_journal.cpp
  src/ux_panels.cpp
  src/ux_snap_settings.cpp
  src/ux_slider.cpp
  src/ux_command.cpp
  src/ux_layout.cpp
  src/ux_params.cpp
  src/ux_tools.cpp
  src/ux_search.cpp
  src/ux_sq16.cpp
  src/ux_sq19.cpp
  src/ux_sq23.cpp
  src/ux_overlay.cpp
  src/link_paths.cpp
  src/point_text.cpp
  src/dxf_handles.cpp
  src/dxf_objects.cpp
  src/dxf_xref.cpp
  src/property_sheet.cpp
  src/dxf_layers.cpp
  src/ifc_export_filter.cpp
  src/ifc_class_map.cpp
  src/ifc_update.cpp
  src/las14.cpp
)

# windows.h (pulled in by opennurbs.h) defines min/max macros that break
# std::min/std::max in every consumer; NOMINMAX is therefore PUBLIC.
target_compile_definitions(dino8_kernel PUBLIC
  $<$<PLATFORM_ID:Windows>:NOMINMAX>
  $<$<PLATFORM_ID:Windows>:_CRT_SECURE_NO_WARNINGS>
)
target_include_directories(dino8_kernel
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# OpenNURBS' own CMakeLists creates a link-order problem for static
# consumers: its zlib target needs zcalloc/zcfree, which are only defined
# inside opennurbsStatic itself (opennurbs_zlib_memory.cpp), but
# opennurbsStatic is linked *before* zlib in its own target_link_libraries
# call. A plain linker pass never revisits an earlier archive, so the
# symbols go unresolved. Wrapping both in a linker group lets ld rescan
# until everything resolves, without patching the vendored CMakeLists.
# --start-group is a GNU ld feature; Apple's ld64 and MSVC's link.exe
# already rescan archives, so they get the plain list.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT APPLE AND NOT MSVC AND NOT WIN32)
  target_link_libraries(dino8_kernel PUBLIC
    "-Wl,--start-group" opennurbsStatic zlib "-Wl,--end-group"
    manifold
  )
else()
  target_link_libraries(dino8_kernel PUBLIC opennurbsStatic zlib manifold)
endif()

if(DINO8_KERNEL_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(DINO8_KERNEL_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()
