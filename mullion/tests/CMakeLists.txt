# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(Qt6 REQUIRED COMPONENTS Test)

# Shared test isolation from phosphor-libs: a private D-Bus session and a
# per-test XDG sandbox.
include(PhosphorTestIsolation)

function(mullion_add_test _name)
    add_executable(${_name} ${ARGN})
    set_target_properties(${_name} PROPERTIES AUTOMOC ON)
    target_compile_features(${_name} PRIVATE cxx_std_23)
    target_compile_definitions(${_name} PRIVATE QT_NO_CAST_FROM_ASCII)
    target_link_libraries(${_name} PRIVATE
        Qt6::Test
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        mullion_ui
        mullion_uiplugin
        PhosphorDesignQmlplugin
        PhosphorStyleQmlplugin
        MullionCore::MullionCore
        PhosphorPaths::PhosphorPaths
    )
    add_test(NAME ${_name} COMMAND ${_name})
    phosphor_apply_test_isolation(${_name} SOCKET_VARIABLES MULLION_SOCKET)
    phosphor_append_test_environment(${_name} "QT_QPA_PLATFORM=offscreen")
endfunction()

mullion_add_test(test_main_window test_main_window.cpp)

mullion_add_test(test_editor_ui
    test_editor_ui.cpp
    "${PROJECT_SOURCE_DIR}/libs/mullion-core/tests/FakePlacementServer.h"
)
target_include_directories(test_editor_ui PRIVATE "${PROJECT_SOURCE_DIR}/libs/mullion-core/tests")
target_link_libraries(test_editor_ui PRIVATE
    PhosphorPlacementIpc::PhosphorPlacementIpc
    PhosphorZones::PhosphorZones
)
target_compile_definitions(test_editor_ui PRIVATE
    MULLION_BINARY_PATH="$<TARGET_FILE:mullion>"
)
add_dependencies(test_editor_ui mullion)
