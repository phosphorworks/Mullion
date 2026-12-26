# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# MullionCore: the first library of Mullion. It configures alone from this
# directory too, with its own project().

cmake_minimum_required(VERSION 3.20)

set(MULLIONCORE_VERSION "0.1.0")

# The Qt floor this library requires and advertises in its Config file: the
# tree's QT_MIN_VERSION in-tree, its own value standalone.
if(DEFINED QT_MIN_VERSION)
    set(MULLIONCORE_QT_MIN ${QT_MIN_VERSION})
else()
    set(MULLIONCORE_QT_MIN "6.10.0")
endif()

if(NOT PROJECT_VERSION)
    project(MullionCore VERSION ${MULLIONCORE_VERSION} LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

include(GenerateExportHeader)

find_package(Qt6 ${MULLIONCORE_QT_MIN} REQUIRED COMPONENTS Core)

add_library(MullionCore SHARED
    src/Version.cpp
)
add_library(MullionCore::MullionCore ALIAS MullionCore)

generate_export_header(MullionCore
    EXPORT_FILE_NAME mullioncore_export.h
    EXPORT_MACRO_NAME MULLIONCORE_EXPORT
)

if(NOT DEFINED KDE_INSTALL_INCLUDEDIR)
    include(GNUInstallDirs)
    set(KDE_INSTALL_INCLUDEDIR ${CMAKE_INSTALL_INCLUDEDIR})
endif()

target_include_directories(MullionCore
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
        $<INSTALL_INTERFACE:${KDE_INSTALL_INCLUDEDIR}>
)

target_compile_features(MullionCore PUBLIC cxx_std_23)
target_compile_definitions(MullionCore PRIVATE MULLIONCORE_VERSION_STRING="${MULLIONCORE_VERSION}")

target_link_libraries(MullionCore
    PUBLIC
        Qt6::Core
)

# Install

if(NOT DEFINED KDE_INSTALL_LIBDIR)
    include(GNUInstallDirs)
    set(KDE_INSTALL_LIBDIR ${CMAKE_INSTALL_LIBDIR})
endif()
if(NOT DEFINED KDE_INSTALL_BINDIR)
    include(GNUInstallDirs)
    set(KDE_INSTALL_BINDIR ${CMAKE_INSTALL_BINDIR})
endif()

set_target_properties(MullionCore PROPERTIES
    VERSION ${MULLIONCORE_VERSION}
    SOVERSION 0
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

install(TARGETS MullionCore
    EXPORT MullionCoreTargets
    LIBRARY DESTINATION ${KDE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${KDE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${KDE_INSTALL_BINDIR}
)
install(DIRECTORY include/MullionCore
    DESTINATION ${KDE_INSTALL_INCLUDEDIR}
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/mullioncore_export.h"
    DESTINATION ${KDE_INSTALL_INCLUDEDIR}/MullionCore
)
install(EXPORT MullionCoreTargets
    FILE MullionCoreTargets.cmake
    NAMESPACE MullionCore::
    DESTINATION ${KDE_INSTALL_LIBDIR}/cmake/MullionCore
)

include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/MullionCoreConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/MullionCoreConfig.cmake"
    INSTALL_DESTINATION ${KDE_INSTALL_LIBDIR}/cmake/MullionCore
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/MullionCoreConfigVersion.cmake"
    VERSION ${MULLIONCORE_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/MullionCoreConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/MullionCoreConfigVersion.cmake"
    DESTINATION ${KDE_INSTALL_LIBDIR}/cmake/MullionCore
)

# Tests

if(CMAKE_PROJECT_NAME STREQUAL "MullionCore" OR BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
