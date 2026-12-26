# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Mullion application: the window's QML module (Mullion, a static
# library that the program and the tests both link), the program, and its
# desktop entry and AppStream metadata. Code that another program could use
# goes to a library in libs/ instead.

qt_add_library(mullion_ui STATIC)
qt_add_qml_module(mullion_ui
    URI Mullion
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)
target_link_libraries(mullion_ui PUBLIC Qt6::Quick MullionCore::MullionCore)

qt_add_executable(mullion src/main.cpp)
target_link_libraries(mullion PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick mullion_uiplugin MullionCore::MullionCore)
install(TARGETS mullion RUNTIME DESTINATION ${KDE_INSTALL_BINDIR})

install(FILES data/org.phosphor_works.Mullion.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/org.phosphor_works.Mullion.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
