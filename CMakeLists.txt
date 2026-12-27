# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Mullion: Layout editor for PlasmaZones and Phosphor. It builds on phosphor-libs,
# phosphor-engine-libs, and phosphor-components, at the commits
# cmake/MullionDependencies.cmake pins.
#
# Standalone (`cmake --workflow --preset dev`) this tree adds phosphor-libs,
# phosphor-engine-libs, phosphor-components, and then its own code. An app or
# the workspace superbuild that adds it as a subproject has added those trees
# already, and its pins are the ones in use.

# 3.24: phosphor-engine-libs and phosphor-components ask for it. The presets
# (CMakePresets.json) need 3.25.
cmake_minimum_required(VERSION 3.24)

project(Mullion VERSION 0.1.0 LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(MULLION_TOP_LEVEL ON)
else()
    set(MULLION_TOP_LEVEL OFF)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOMOC_PARALLEL_ENABLED ON)

if(MULLION_TOP_LEVEL)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
        set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    endif()
endif()

if(NOT DEFINED QT_MIN_VERSION)
    set(QT_MIN_VERSION "6.11.0")
endif()
if(NOT DEFINED KF_MIN_VERSION)
    set(KF_MIN_VERSION "6.26.0")
endif()

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

# Before KDECMakeSettings, which includes CTest and locks BUILD_TESTING
# into the cache as ON.
option(BUILD_TESTING "Build the test suite" OFF)

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

# The Qt6 string-literal rule as a compile error: no implicit const char*
# to QString.
add_compile_definitions(QT_NO_CAST_FROM_ASCII)

if(MULLION_TOP_LEVEL)
    include(KDEClangFormat)
    file(GLOB_RECURSE MULLION_CLANG_FORMAT_FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/libs/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/libs/*.h
        ${CMAKE_CURRENT_SOURCE_DIR}/mullion/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/mullion/*.h
    )
    kde_clang_format(${MULLION_CLANG_FORMAT_FILES})
endif()

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

if(QT_KNOWN_POLICY_QTP0001)
    qt_policy(SET QTP0001 NEW)
endif()
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

if(MULLION_TOP_LEVEL)
    set(PHOSPHOR_EMBED_APP "mullion")
    set(PHOSPHOR_ENGINE_LIBS_CLIENT_ONLY ON CACHE BOOL "" FORCE)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/MullionDependencies.cmake")
mullion_add_phosphor_libs()
# The suite folder's name (PHOSPHOR_SUITE_DIRECTORY_NAME), the embedded install
# helpers, and the shared test helpers (PhosphorTestIsolation, PhosphorTestPch)
# come from phosphor-libs. Included before subproject libraries that call
# phosphor_install_* directly.
include("${PHOSPHOR_LIBS_CMAKE_DIR}/PhosphorSuite.cmake")
list(APPEND CMAKE_MODULE_PATH "${PHOSPHOR_LIBS_CMAKE_DIR}")
mullion_add_phosphor_engine_libs()
mullion_add_phosphor_components()
if(MULLION_TOP_LEVEL)
    phosphor_embedded_dirs(LIBDIR MULLION_PRIVATE_LIBDIR LICENSEDIR MULLION_LICENSEDIR)
endif()

# The application's own libraries, then the application.
add_subdirectory(libs/mullion-core)
add_subdirectory(mullion)

if(MULLION_TOP_LEVEL)
    if(BUILD_TESTING)
        include(PhosphorTestIsolation)
        phosphor_check_test_isolation(SOCKET_VARIABLES MULLION_SOCKET)
    endif()
    feature_summary(WHAT REQUIRED_PACKAGES_FOUND REQUIRED_PACKAGES_NOT_FOUND
                         OPTIONAL_PACKAGES_FOUND OPTIONAL_PACKAGES_NOT_FOUND
                    FATAL_ON_MISSING_REQUIRED_PACKAGES)
endif()
