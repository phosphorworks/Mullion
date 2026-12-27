# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: GPL-3.0-or-later
#
# What Mullion builds from that is not in this repository, each pinned to one
# archive by version, URL and SHA-256: phosphor-libs, phosphor-engine-libs, and
# phosphor-components. The phosphor-libs tree pins its own third-party sources
# (Luau, jsoncons) in its cmake/PhosphorDependencies.cmake, at the commit
# pinned here.
#
# An app or superbuild that adds this tree as a subproject has added these
# libraries already, from its own pins, and the mullion_add_* macros then use
# those targets and fetch nothing.
#
# How each dependency is obtained otherwise, in order:
#
#   1. PHOSPHOR_DEPS_ARCHIVES names a directory holding the archives under their
#      FILE names: these and the library tree's. Each is checked against its
#      SHA-256 and extracted into the build tree. Nothing is downloaded and CPM
#      is never loaded.
#   2. PHOSPHOR_LIBS_GIT_REF names a branch, tag or commit for phosphor-libs.
#      CPM clones phosphor-libs at that ref instead of the pinned archive
#      (-DPHOSPHOR_LIBS_GIT_REF=main).
#   3. Otherwise CPM.cmake (pinned by hash) downloads the pinned archive once
#      into CPM_SOURCE_CACHE, .cache/cpm at this repository's root unless the
#      cache variable or the environment variable says otherwise.
#
# CPM's own override applies to 2 and 3: -DCPM_<library>_SOURCE=<dir> builds a
# local checkout, such as ../phosphor-libs or ../phosphor-engine-libs, in place
# of the pinned archive.
#
# Script mode, for packagers and CI:
#
#   cmake -DPHOSPHOR_DEPS_FETCH=<dir> -P cmake/MullionDependencies.cmake
#
# downloads every archive pinned here and every archive phosphor-libs pins into
# <dir>, so <dir> can be handed to PHOSPHOR_DEPS_ARCHIVES. Add
# -DPHOSPHOR_DEPS_FETCH_TESTS=ON for the archives only its test suite reads.
#
# Bumping a pin: change its VERSION, URL, FILE and SHA256 together, with the
# hash taken from a download you checked.

include_guard(GLOBAL)

# The address that serves the phosphor-works repositories. Each pin of one of
# them names its archive under this address. With -DPHOSPHOR_FORGE=<url>, a
# build fetches from another address that serves the same archives, such as
# the organization under a new name. The pin files of the pinned libraries
# read the same variable. workspace/tools/sync writes the default.
if(NOT PHOSPHOR_FORGE)
    set(PHOSPHOR_FORGE "https://github.com/phosphorworks")
endif()

# ─── Pins ────────────────────────────────────────────────────────────────────
set(MULLION_DEPS phosphor-libs phosphor-engine-libs phosphor-components)

# The phosphor-libs commit (LGPL-2.1-or-later, phosphorworks/phosphor-libs)
# Mullion builds against. A commit, not a release, so VERSION is
# the commit hash.
set(MULLION_DEP_phosphor-libs_VERSION "cab1347cb3586a0190e4a838a86df76fbe6bc2d2")
set(MULLION_DEP_phosphor-libs_URL "${PHOSPHOR_FORGE}/phosphor-libs/archive/cab1347cb3586a0190e4a838a86df76fbe6bc2d2.tar.gz")
set(MULLION_DEP_phosphor-libs_FILE "phosphor-libs-cab1347cb3586a0190e4a838a86df76fbe6bc2d2.tar.gz")
set(MULLION_DEP_phosphor-libs_SHA256 "0074f90ae476cdb56bbef8a4e9665592ea6daaf6a807b59e0e1eb87a3cae70d0")

# The phosphor-engine-libs commit (LGPL-2.1-or-later,
# phosphorworks/phosphor-engine-libs): PhosphorPlacementIpc, PhosphorZones and
# PhosphorEngine. Added as a subproject after phosphor-libs so it builds on
# this tree's phosphor-libs.
set(MULLION_DEP_phosphor-engine-libs_VERSION "9e5b979ee1e2ffe3e583f75296de19ff8f6153c4")
set(MULLION_DEP_phosphor-engine-libs_URL "${PHOSPHOR_FORGE}/phosphor-engine-libs/archive/9e5b979ee1e2ffe3e583f75296de19ff8f6153c4.tar.gz")
set(MULLION_DEP_phosphor-engine-libs_FILE "phosphor-engine-libs-9e5b979ee1e2ffe3e583f75296de19ff8f6153c4.tar.gz")
set(MULLION_DEP_phosphor-engine-libs_SHA256 "85029ed9f2cb020e4afdaeb5f4c026e14c87d88efa59cd132bbebaf354bae1a1")

# The phosphor-components commit (LGPL-2.1-or-later,
# phosphorworks/phosphor-components): Phosphor.Design and Phosphor.Components
# QML modules. Added as a subproject after phosphor-libs so it builds on this
# tree's phosphor-libs.
set(MULLION_DEP_phosphor-components_VERSION "d9687c6f85e7aec3e6bc0254d6d31390c8ae5455")
set(MULLION_DEP_phosphor-components_URL "${PHOSPHOR_FORGE}/phosphor-components/archive/d9687c6f85e7aec3e6bc0254d6d31390c8ae5455.tar.gz")
set(MULLION_DEP_phosphor-components_FILE "phosphor-components-d9687c6f85e7aec3e6bc0254d6d31390c8ae5455.tar.gz")
set(MULLION_DEP_phosphor-components_SHA256 "00a0a6db58808a002a3fdc6994889963397dbcb6a400c1d3a27ed968c6f843d8")

# CPM.cmake itself, the same release phosphor-libs pins, so that tree uses
# this copy.
set(PHOSPHOR_CPM_VERSION "0.43.2")
set(PHOSPHOR_CPM_SHA256 "49a3bef91ceb65bb66d57255e12d1ffd22abc2f6408fa9fe4534c544a2f232aa")

get_filename_component(_MULLION_DEPS_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

# _mullion_extract(<archive> <dest> <stamp>): <archive> unpacked into
# <dest> with its single top-level directory removed. The stamp is written after
# the extraction finishes, so one cut short is redone next time.
function(_mullion_extract archive dest stamp)
    if(EXISTS "${stamp}" AND IS_DIRECTORY "${dest}")
        return()
    endif()
    file(REMOVE_RECURSE "${dest}" "${dest}.tmp")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${dest}.tmp")
    file(GLOB _top LIST_DIRECTORIES true "${dest}.tmp/*")
    list(LENGTH _top _count)
    if(_count EQUAL 1 AND IS_DIRECTORY "${_top}")
        file(RENAME "${_top}" "${dest}")
        file(REMOVE_RECURSE "${dest}.tmp")
    else()
        file(RENAME "${dest}.tmp" "${dest}")
    endif()
    file(TOUCH "${stamp}")
endfunction()

# _mullion_download_file(<url> <file> <sha256> <hint> <limit>...): <url> as <file>.
# To a .part file, renamed only once its hash checks, so a broken download
# never sits under the real name. Three tries, because a network fault is often
# short. A wrong hash or an HTTP error such as 404 gets no second one. <hint>
# ends the message of a failed download, and <limit> is the time limit that
# file(DOWNLOAD) gets.
function(_mullion_download_file url file sha256 hint)
    foreach(try RANGE 1 3)
        file(DOWNLOAD "${url}" "${file}.part" ${ARGN} STATUS status LOG log)
        list(GET status 0 code)
        if(code EQUAL 0 OR try EQUAL 3
           OR (code EQUAL 22 AND NOT log MATCHES "returned error: (408|429|5[0-9][0-9])"))
            break()
        endif()
        message(STATUS "Could not download ${url} (${status}). Trying again in 5 seconds")
        execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 5)
    endforeach()
    if(NOT code EQUAL 0)
        file(REMOVE "${file}.part")
        list(GET status 1 why)
        message(FATAL_ERROR "Could not download ${url}: ${why}. ${hint}")
    endif()
    file(SHA256 "${file}.part" have)
    if(NOT have STREQUAL sha256)
        file(REMOVE "${file}.part")
        message(FATAL_ERROR "${url} does not match its pin:\n  expected ${sha256}\n  got      ${have}")
    endif()
    file(RENAME "${file}.part" "${file}")
endfunction()

# _mullion_download(<name> <dir>): the archive pinned as <name> into <dir>
# under its FILE name, kept when one with the right hash is already there.
function(_mullion_download name dir)
    set(_file "${dir}/${MULLION_DEP_${name}_FILE}")
    set(_have "")
    if(EXISTS "${_file}")
        file(SHA256 "${_file}" _have)
    endif()
    if(NOT _have STREQUAL MULLION_DEP_${name}_SHA256)
        message(STATUS "Downloading ${MULLION_DEP_${name}_URL}")
        _mullion_download_file("${MULLION_DEP_${name}_URL}" "${_file}"
            "${MULLION_DEP_${name}_SHA256}"
            "Run the script again: it keeps the archives that it has." INACTIVITY_TIMEOUT 60)
    endif()
    message(STATUS "${MULLION_DEP_${name}_FILE}: ok")
endfunction()

# ─── Script mode: download every archive ─────────────────────────────────────
if(CMAKE_SCRIPT_MODE_FILE)
    if(NOT PHOSPHOR_DEPS_FETCH)
        message(FATAL_ERROR "usage: cmake -DPHOSPHOR_DEPS_FETCH=<dir> -P ${CMAKE_CURRENT_LIST_FILE}")
    endif()
    get_filename_component(_dir "${PHOSPHOR_DEPS_FETCH}" ABSOLUTE)
    file(MAKE_DIRECTORY "${_dir}")
    foreach(_name IN LISTS MULLION_DEPS)
        _mullion_download(${_name} "${_dir}")
    endforeach()
    # The library tree's own pins, read from the pinned tree itself.
    set(_libs_tmp "${_dir}/.phosphor-libs-${MULLION_DEP_phosphor-libs_VERSION}")
    _mullion_extract("${_dir}/${MULLION_DEP_phosphor-libs_FILE}" "${_libs_tmp}" "${_libs_tmp}.stamp")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" "-DPHOSPHOR_DEPS_FETCH=${_dir}"
                "-DPHOSPHOR_FORGE=${PHOSPHOR_FORGE}"
                "-DPHOSPHOR_DEPS_FETCH_TESTS=${PHOSPHOR_DEPS_FETCH_TESTS}"
                -P "${_libs_tmp}/cmake/PhosphorDependencies.cmake"
        RESULT_VARIABLE _rc)
    file(REMOVE_RECURSE "${_libs_tmp}" "${_libs_tmp}.stamp")
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "Fetching the archives phosphor-libs ${MULLION_DEP_phosphor-libs_VERSION} pins failed")
    endif()
    return()
endif()

# ─── Configure mode ──────────────────────────────────────────────────────────

macro(_mullion_ensure_cpm)
    if(NOT COMMAND CPMAddPackage)
        if(NOT DEFINED CPM_SOURCE_CACHE AND NOT DEFINED ENV{CPM_SOURCE_CACHE})
            set(CPM_SOURCE_CACHE "${_MULLION_DEPS_ROOT}/.cache/cpm" CACHE PATH
                "Where CPM.cmake keeps downloaded packages, shared by every build directory")
        endif()
        if(DEFINED CPM_SOURCE_CACHE)
            set(_m_cpm "${CPM_SOURCE_CACHE}/cpm/CPM_${PHOSPHOR_CPM_VERSION}.cmake")
        else()
            set(_m_cpm "$ENV{CPM_SOURCE_CACHE}/cpm/CPM_${PHOSPHOR_CPM_VERSION}.cmake")
        endif()
        set(_m_cpm_have "")
        if(EXISTS "${_m_cpm}")
            file(SHA256 "${_m_cpm}" _m_cpm_have)
        endif()
        if(NOT _m_cpm_have STREQUAL PHOSPHOR_CPM_SHA256)
            _mullion_download_file(
                "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${PHOSPHOR_CPM_VERSION}/CPM.cmake"
                "${_m_cpm}" "${PHOSPHOR_CPM_SHA256}"
                "Configure with network access once, or pass -DPHOSPHOR_DEPS_ARCHIVES=<dir>."
                TIMEOUT 60)
        endif()
        include("${_m_cpm}")
    endif()
endmacro()

# _mullion_extract_pinned(<name> <out_dir>): verifies and unpacks the archive
# pinned as <name> from PHOSPHOR_DEPS_ARCHIVES into the build tree.
function(_mullion_extract_pinned name out_dir)
    set(_archive "${PHOSPHOR_DEPS_ARCHIVES}/${MULLION_DEP_${name}_FILE}")
    if(NOT EXISTS "${_archive}")
        message(FATAL_ERROR
            "PHOSPHOR_DEPS_ARCHIVES is ${PHOSPHOR_DEPS_ARCHIVES}, which has no ${MULLION_DEP_${name}_FILE}. "
            "Fill it with cmake -DPHOSPHOR_DEPS_FETCH=<dir> -P cmake/MullionDependencies.cmake")
    endif()
    file(SHA256 "${_archive}" _have)
    if(NOT _have STREQUAL MULLION_DEP_${name}_SHA256)
        message(FATAL_ERROR "${_archive} does not match its pin:\n"
                            "  expected ${MULLION_DEP_${name}_SHA256}\n  got      ${_have}")
    endif()
    set(_root "${CMAKE_BINARY_DIR}/_phosphor_deps")
    set(_dest "${_root}/${name}-${MULLION_DEP_${name}_VERSION}")
    _mullion_extract("${_archive}" "${_dest}"
        "${_root}/.${name}-${MULLION_DEP_${name}_VERSION}-${_have}")
    set(${out_dir} "${_dest}" PARENT_SCOPE)
endfunction()

# mullion_add_phosphor_libs()
#
# Makes the phosphor-libs targets available, and leaves PHOSPHOR_LIBS_SOURCE_DIR
# naming the tree in use. A macro, so CPM loads and sets its variables in the
# caller's scope: call it from the top-level CMakeLists.
macro(mullion_add_phosphor_libs)
    # Asked of a target, not of PHOSPHOR_LIBS_CMAKE_DIR: that is a cache entry,
    # so it outlives the configure that set it, and a reconfigure would take a
    # stale one for a tree that is not added this time.
    if(TARGET PhosphorAnimation)
        # An app or superbuild added phosphor-libs before this tree.
    elseif(PHOSPHOR_DEPS_ARCHIVES)
        _mullion_extract_pinned(phosphor-libs _m_dest)
        add_subdirectory("${_m_dest}" "${CMAKE_BINARY_DIR}/_deps/phosphor-libs-build")
    else()
        _mullion_ensure_cpm()
        set(PHOSPHOR_LIBS_GIT_REF "" CACHE STRING
            "Build phosphor-libs from this git branch, tag or commit instead of the pinned archive. Empty: the pin")
        if(PHOSPHOR_LIBS_GIT_REF)
            CPMAddPackage(NAME phosphor-libs
                          GIT_REPOSITORY "${PHOSPHOR_FORGE}/phosphor-libs.git"
                          GIT_TAG "${PHOSPHOR_LIBS_GIT_REF}"
                          GIT_SHALLOW NO)
        else()
            CPMAddPackage(NAME phosphor-libs
                          URL "${MULLION_DEP_phosphor-libs_URL}"
                          URL_HASH SHA256=${MULLION_DEP_phosphor-libs_SHA256})
        endif()
    endif()
    if(NOT PHOSPHOR_LIBS_CMAKE_DIR)
        message(FATAL_ERROR "The phosphor-libs tree did not set PHOSPHOR_LIBS_CMAKE_DIR. It is older than the "
                            "commit cmake/MullionDependencies.cmake pins.")
    endif()
    get_filename_component(PHOSPHOR_LIBS_SOURCE_DIR "${PHOSPHOR_LIBS_CMAKE_DIR}/.." ABSOLUTE)
endmacro()

# mullion_add_phosphor_engine_libs()
#
# Adds the phosphor-engine-libs tree as a subproject after phosphor-libs so it
# builds on this tree's phosphor-libs. Leaves phosphor-engine-libs_SOURCE_DIR
# and phosphor-engine-libs_BINARY_DIR set in the caller's scope when this tree
# adds phosphor-engine-libs.
macro(mullion_add_phosphor_engine_libs)
    if(NOT TARGET PhosphorIpc::PhosphorIpcCore)
        message(FATAL_ERROR "mullion_add_phosphor_engine_libs() needs phosphor-libs added first "
                            "(mullion_add_phosphor_libs)")
    endif()
    if(TARGET PhosphorPlacementIpc::PhosphorPlacementIpc)
        # An app or superbuild added phosphor-engine-libs before this tree.
    elseif(PHOSPHOR_DEPS_ARCHIVES)
        _mullion_extract_pinned(phosphor-engine-libs phosphor-engine-libs_SOURCE_DIR)
        set(phosphor-engine-libs_BINARY_DIR "${CMAKE_BINARY_DIR}/_deps/phosphor-engine-libs-build")
        add_subdirectory("${phosphor-engine-libs_SOURCE_DIR}" "${phosphor-engine-libs_BINARY_DIR}")
    else()
        _mullion_ensure_cpm()
        CPMAddPackage(NAME phosphor-engine-libs
                      URL "${MULLION_DEP_phosphor-engine-libs_URL}"
                      URL_HASH SHA256=${MULLION_DEP_phosphor-engine-libs_SHA256})
    endif()
    if(NOT TARGET PhosphorPlacementIpc::PhosphorPlacementIpc
       OR NOT TARGET PhosphorZones::PhosphorZones
       OR NOT TARGET PhosphorEngine::PhosphorEngine)
        message(FATAL_ERROR "phosphor-engine-libs at ${phosphor-engine-libs_SOURCE_DIR} defines no "
                            "PhosphorPlacementIpc::PhosphorPlacementIpc, PhosphorZones::PhosphorZones, "
                            "or PhosphorEngine::PhosphorEngine")
    endif()
endmacro()

# mullion_add_phosphor_components()
#
# Adds the phosphor-components tree as a subproject after phosphor-libs so it
# builds on this tree's phosphor-libs.
macro(mullion_add_phosphor_components)
    if(NOT TARGET PhosphorAnimation::PhosphorAnimation)
        message(FATAL_ERROR "mullion_add_phosphor_components() needs phosphor-libs added first "
                            "(mullion_add_phosphor_libs)")
    endif()
    if(TARGET PhosphorComponents::PhosphorComponentsQml)
        # An app or superbuild added phosphor-components before this tree.
    elseif(PHOSPHOR_DEPS_ARCHIVES)
        _mullion_extract_pinned(phosphor-components phosphor-components_SOURCE_DIR)
        add_subdirectory("${phosphor-components_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/phosphor-components-build")
    else()
        _mullion_ensure_cpm()
        CPMAddPackage(NAME phosphor-components
                      URL "${MULLION_DEP_phosphor-components_URL}"
                      URL_HASH SHA256=${MULLION_DEP_phosphor-components_SHA256})
    endif()
    if(NOT TARGET PhosphorComponents::PhosphorComponentsQml)
        message(FATAL_ERROR "phosphor-components at ${phosphor-components_SOURCE_DIR} defines no "
                            "PhosphorComponents::PhosphorComponentsQml")
    endif()
endmacro()
