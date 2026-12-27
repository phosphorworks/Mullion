# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# MullionCore: pure-IPC layout and scrolling-template editor core library.

cmake_minimum_required(VERSION 3.24)

set(MULLIONCORE_VERSION "0.1.0")

if(DEFINED QT_MIN_VERSION)
    set(MULLIONCORE_QT_MIN ${QT_MIN_VERSION})
else()
    set(MULLIONCORE_QT_MIN "6.11.0")
endif()

if(NOT PROJECT_VERSION)
    project(MullionCore VERSION ${MULLIONCORE_VERSION} LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_AUTOMOC ON)
endif()

include(GenerateExportHeader)

find_package(Qt6 ${MULLIONCORE_QT_MIN} REQUIRED COMPONENTS Core Gui)

if(NOT TARGET PhosphorIpc::PhosphorIpcCore)
    find_package(PhosphorIpc REQUIRED COMPONENTS Core)
endif()
if(NOT TARGET PhosphorScreens::Core)
    find_package(PhosphorScreens REQUIRED)
endif()
if(NOT TARGET PhosphorIdentity::PhosphorIdentity)
    find_package(PhosphorIdentity REQUIRED)
endif()
if(NOT TARGET PhosphorLayoutApi::PhosphorLayoutApi)
    find_package(PhosphorLayoutApi REQUIRED)
endif()
if(NOT TARGET PhosphorProtocol::Types)
    find_package(PhosphorProtocol REQUIRED)
endif()
if(NOT TARGET PhosphorPlacementIpc::PhosphorPlacementIpc)
    find_package(PhosphorPlacementIpc REQUIRED)
endif()
if(NOT TARGET PhosphorZones::PhosphorZones)
    find_package(PhosphorZones REQUIRED)
endif()
if(NOT TARGET PhosphorEngine::PhosphorEngine)
    find_package(PhosphorEngine REQUIRED)
endif()

set(MULLIONCORE_PUBLIC_HEADERS
    include/MullionCore/BatchOperationScope.h
    include/MullionCore/EditorCommandLine.h
    include/MullionCore/EditorConstants.h
    include/MullionCore/EditorController.h
    include/MullionCore/EditorGapsModel.h
    include/MullionCore/EditorIpcClient.h
    include/MullionCore/EditorLaunchController.h
    include/MullionCore/EditorTemplateModel.h
    include/MullionCore/ILayoutService.h
    include/MullionCore/IpcLayoutService.h
    include/MullionCore/SnappingService.h
    include/MullionCore/TemplateService.h
    include/MullionCore/TemplateStrategy.h
    include/MullionCore/UndoController.h
    include/MullionCore/Version.h
    include/MullionCore/ZoneAutoFiller.h
    include/MullionCore/ZoneManager.h
    include/MullionCore/ZoneSerialization.h
    include/MullionCore/undo/commands/AddZoneCommand.h
    include/MullionCore/undo/commands/ApplyTemplateCommand.h
    include/MullionCore/undo/commands/BaseZoneCommand.h
    include/MullionCore/undo/commands/BatchUpdateAppearanceCommand.h
    include/MullionCore/undo/commands/ChangeSelectionCommand.h
    include/MullionCore/undo/commands/ChangeZOrderCommand.h
    include/MullionCore/undo/commands/ClearAllZonesCommand.h
    include/MullionCore/undo/commands/CommandId.h
    include/MullionCore/undo/commands/DeleteZoneCommand.h
    include/MullionCore/undo/commands/DeleteZoneWithFillCommand.h
    include/MullionCore/undo/commands/DividerResizeCommand.h
    include/MullionCore/undo/commands/DuplicateZoneCommand.h
    include/MullionCore/undo/commands/FillZoneCommand.h
    include/MullionCore/undo/commands/PasteZonesCommand.h
    include/MullionCore/undo/commands/SplitZoneCommand.h
    include/MullionCore/undo/commands/ToggleGeometryModeCommand.h
    include/MullionCore/undo/commands/UpdateFixedGeometryCommand.h
    include/MullionCore/undo/commands/UpdateFixedGeometryUnitCommand.h
    include/MullionCore/undo/commands/UpdateFullScreenGeometryCommand.h
    include/MullionCore/undo/commands/UpdateGapOverrideCommand.h
    include/MullionCore/undo/commands/UpdateLayoutNameCommand.h
    include/MullionCore/undo/commands/UpdateTemplateCommand.h
    include/MullionCore/undo/commands/UpdateVisibilityCommand.h
    include/MullionCore/undo/commands/UpdateZoneAppearanceCommand.h
    include/MullionCore/undo/commands/UpdateZoneGeometryCommand.h
    include/MullionCore/undo/commands/UpdateZoneNameCommand.h
    include/MullionCore/undo/commands/UpdateZoneNumberCommand.h
)

set(MULLIONCORE_SOURCES
    src/EditorCommandLine.cpp
    src/EditorController.cpp
    src/EditorGapsModel.cpp
    src/EditorLaunchController.cpp
    src/EditorTemplateModel.cpp
    src/Logging.cpp
    src/Logging.h
    src/Version.cpp
    src/controller/clipboard.cpp
    src/controller/gaps.cpp
    src/controller/layout.cpp
    src/controller/multiselect.cpp
    src/controller/scrollingtemplate.cpp
    src/controller/selection.cpp
    src/controller/settings.cpp
    src/controller/visibility.cpp
    src/controller/zoneops.cpp
    src/controller/zones.cpp
    src/helpers/VariantParsing.h
    src/helpers/ZoneSerialization.cpp
    src/services/EditorIpcClient.cpp
    src/services/IpcLayoutService.cpp
    src/services/SnappingService.cpp
    src/services/TemplateService.cpp
    src/services/ZoneAutoFiller.cpp
    src/services/ZoneManager.cpp
    src/services/zonemanager/divider.cpp
    src/services/zonemanager/serialization.cpp
    src/services/zonemanager/zorder.cpp
    src/undo/UndoController.cpp
    src/undo/commands/AddZoneCommand.cpp
    src/undo/commands/ApplyTemplateCommand.cpp
    src/undo/commands/BaseZoneCommand.cpp
    src/undo/commands/BatchUpdateAppearanceCommand.cpp
    src/undo/commands/ChangeSelectionCommand.cpp
    src/undo/commands/ChangeZOrderCommand.cpp
    src/undo/commands/ClearAllZonesCommand.cpp
    src/undo/commands/DeleteZoneCommand.cpp
    src/undo/commands/DeleteZoneWithFillCommand.cpp
    src/undo/commands/DividerResizeCommand.cpp
    src/undo/commands/DuplicateZoneCommand.cpp
    src/undo/commands/FillZoneCommand.cpp
    src/undo/commands/PasteZonesCommand.cpp
    src/undo/commands/SplitZoneCommand.cpp
    src/undo/commands/ToggleGeometryModeCommand.cpp
    src/undo/commands/UpdateFixedGeometryCommand.cpp
    src/undo/commands/UpdateFixedGeometryUnitCommand.cpp
    src/undo/commands/UpdateFullScreenGeometryCommand.cpp
    src/undo/commands/UpdateGapOverrideCommand.cpp
    src/undo/commands/UpdateLayoutNameCommand.cpp
    src/undo/commands/UpdateTemplateCommand.cpp
    src/undo/commands/UpdateVisibilityCommand.cpp
    src/undo/commands/UpdateZoneAppearanceCommand.cpp
    src/undo/commands/UpdateZoneGeometryCommand.cpp
    src/undo/commands/UpdateZoneNameCommand.cpp
    src/undo/commands/UpdateZoneNumberCommand.cpp
)

add_library(MullionCore SHARED
    ${MULLIONCORE_PUBLIC_HEADERS}
    ${MULLIONCORE_SOURCES}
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
        $<INSTALL_INTERFACE:${KDE_INSTALL_INCLUDEDIR}/MullionCore>
)

target_compile_features(MullionCore PUBLIC cxx_std_23)
target_compile_definitions(MullionCore
    PRIVATE
        MULLIONCORE_VERSION_STRING="${MULLIONCORE_VERSION}"
        QT_NO_CAST_FROM_ASCII
)

target_link_libraries(MullionCore
    PUBLIC
        Qt6::Core
        Qt6::Gui
        PhosphorIpc::PhosphorIpcCore
    PRIVATE
        PhosphorPlacementIpc::PhosphorPlacementIpc
        PhosphorScreens::Core
        PhosphorIdentity::PhosphorIdentity
        PhosphorLayoutApi::PhosphorLayoutApi
        PhosphorProtocol::Types
        PhosphorZones::PhosphorZones
        PhosphorEngine::PhosphorEngine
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
    AUTOMOC ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

if(PHOSPHOR_EMBED_APP)
    if(NOT DEFINED MULLION_PRIVATE_LIBDIR)
        if(NOT COMMAND phosphor_embedded_dirs)
            find_package(PhosphorPaths CONFIG REQUIRED)
        endif()
        phosphor_embedded_dirs(LIBDIR MULLION_PRIVATE_LIBDIR)
    endif()
    set_target_properties(MullionCore PROPERTIES INSTALL_RPATH "$ORIGIN")
    install(TARGETS MullionCore
        LIBRARY DESTINATION ${MULLION_PRIVATE_LIBDIR}
        NAMELINK_SKIP
    )
else()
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
endif()

# Tests

if(CMAKE_PROJECT_NAME STREQUAL "MullionCore" OR BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
