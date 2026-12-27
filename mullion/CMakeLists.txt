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
if(MULLION_TOP_LEVEL)
    if(IS_ABSOLUTE "${MULLION_PRIVATE_LIBDIR}")
        set(_mullion_private_libdir_full "${MULLION_PRIVATE_LIBDIR}")
    else()
        set(_mullion_private_libdir_full "${CMAKE_INSTALL_PREFIX}/${MULLION_PRIVATE_LIBDIR}")
    endif()
    file(RELATIVE_PATH _mullion_rpath "${KDE_INSTALL_FULL_BINDIR}" "${_mullion_private_libdir_full}")
    set_target_properties(mullion PROPERTIES
        INSTALL_RPATH "$ORIGIN/${_mullion_rpath}"
    )
    phosphor_install_embedded(FOR mullion)

    # License texts of what is installed: the application (GPL), MullionCore
    # and the embedded libraries (LGPL), and the desktop and AppStream files
    # (CC0). The icon's CC-BY-SA-4.0 text comes from branding below, and the
    # font licenses come from phosphor-design via phosphor_install_embedded().
    set(_mullion_license_texts GPL-3.0-or-later LGPL-2.1-or-later CC0-1.0)
    list(TRANSFORM _mullion_license_texts PREPEND "${PROJECT_SOURCE_DIR}/LICENSES/")
    list(TRANSFORM _mullion_license_texts APPEND ".txt")
    install(FILES ${_mullion_license_texts} DESTINATION ${MULLION_LICENSEDIR})
endif()
install(TARGETS mullion RUNTIME DESTINATION ${KDE_INSTALL_BINDIR})

install(FILES data/org.phosphor_works.Mullion.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/org.phosphor_works.Mullion.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})

if(MULLION_TOP_LEVEL)
    mullion_fetch_dependency(branding)
    include("${branding_SOURCE_DIR}/cmake/PhosphorBranding.cmake")
    phosphor_install_brand_icons(org.phosphor_works.Mullion mullion)
    if(NOT EXISTS "${branding_SOURCE_DIR}/LICENSE")
        message(FATAL_ERROR
            "branding at ${branding_SOURCE_DIR} is missing LICENSE required for CC-BY-SA-4.0.txt.")
    endif()
    install(FILES "${branding_SOURCE_DIR}/LICENSE"
        DESTINATION ${MULLION_LICENSEDIR}
        RENAME CC-BY-SA-4.0.txt
    )
endif()

if(MULLION_TOP_LEVEL AND BUILD_TESTING)
    add_subdirectory(tests)
endif()
