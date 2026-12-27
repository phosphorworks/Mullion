# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Mullion application: the window's QML module (org.phosphor_works.mullion,
# a static library that the program and the tests both link), the program, and
# its desktop entry and AppStream metadata. Code that another program could use
# goes to a library in libs/ instead.

# AUTOMOC creates each target's <target>_autogen/include during the build.
# Resource object libraries from qt_add_qml_module compile before it exists, so
# disable -Wmissing-include-dirs in this directory.
set_property(DIRECTORY APPEND PROPERTY COMPILE_OPTIONS "-Wno-missing-include-dirs")

set(_mullion_qml_files
    qml/ConfirmDialog.qml
    qml/DividerLayer.qml
    qml/EditorGeometry.js
    qml/EditorPanels.qml
    qml/EditorShortcuts.qml
    qml/EditorWindow.qml
    qml/EditorZoneItem.qml
    qml/KeyboardNavigation.qml
    qml/PresetChipRow.qml
    qml/StripCanvas.qml
    qml/ZoneCanvas.qml
    qml/ZoneContextMenu.qml
    qml/ZoneInspector.qml
    qml/ZoneTools.qml
)

foreach(_qml IN LISTS _mullion_qml_files)
    get_filename_component(_basename "${_qml}" NAME)
    set_source_files_properties("${_qml}" PROPERTIES QT_RESOURCE_ALIAS "${_basename}")
endforeach()

qt_add_library(mullion_ui STATIC)
qt_add_qml_module(mullion_ui
    URI org.phosphor_works.mullion
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    IMPORT_PATH "${CMAKE_BINARY_DIR}/qml"
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/org/phosphor_works/mullion"
    QML_FILES ${_mullion_qml_files}
)
target_link_libraries(mullion_ui
    PUBLIC
        Qt6::Quick
        Qt6::QuickControls2
        MullionCore::MullionCore
        PhosphorDesign::PhosphorDesignQml
        PhosphorStyle::PhosphorStyleQml
)

qt_add_executable(mullion
    src/main.cpp
    src/ShotController.h
    src/ShotController.cpp
)
target_link_libraries(mullion
    PRIVATE
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        mullion_ui
        mullion_uiplugin
        PhosphorDesignQmlplugin
        PhosphorStyleQmlplugin
        MullionCore::MullionCore
        PhosphorPaths::PhosphorPaths
        PhosphorScreens::Core
)
install(TARGETS mullion RUNTIME DESTINATION ${KDE_INSTALL_BINDIR})

install(FILES data/org.phosphor_works.Mullion.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/org.phosphor_works.Mullion.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})

if(MULLION_TOP_LEVEL AND BUILD_TESTING)
    add_subdirectory(tests)
endif()
