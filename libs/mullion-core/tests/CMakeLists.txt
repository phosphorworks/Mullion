# SPDX-FileCopyrightText: 2026 Phosphor Works Team
# SPDX-License-Identifier: LGPL-2.1-or-later

find_package(Qt6 REQUIRED COMPONENTS Gui Test)

if(PHOSPHOR_LIBS_CMAKE_DIR AND EXISTS "${PHOSPHOR_LIBS_CMAKE_DIR}/PhosphorTestIsolation.cmake")
    include(${PHOSPHOR_LIBS_CMAKE_DIR}/PhosphorTestIsolation.cmake)
else()
    function(phosphor_apply_test_isolation _target)
    endfunction()
    function(phosphor_append_test_environment _test_name)
        set_property(TEST ${_test_name} APPEND PROPERTY ENVIRONMENT ${ARGN})
    endfunction()
endif()

function(mullioncore_add_public_test _name)
    add_executable(${_name} ${ARGN})
    set_target_properties(${_name} PROPERTIES AUTOMOC ON)
    target_compile_features(${_name} PRIVATE cxx_std_23)
    target_compile_definitions(${_name} PRIVATE QT_NO_CAST_FROM_ASCII)
    target_link_libraries(${_name} PRIVATE
        Qt6::Test
        Qt6::Core
        Qt6::Gui
        MullionCore::MullionCore
    )
    add_test(NAME ${_name} COMMAND ${_name})
    phosphor_apply_test_isolation(${_name} SOCKET_VARIABLES MULLION_SOCKET)
    phosphor_append_test_environment(${_name} "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(${_name} PROPERTIES LABELS "mullioncore")
endfunction()

function(mullioncore_add_test _name)
    mullioncore_add_public_test(${_name} ${ARGN})
    target_link_libraries(${_name} PRIVATE
        PhosphorPlacementIpc::PhosphorPlacementIpc
        PhosphorZones::PhosphorZones
        PhosphorEngine::PhosphorEngine
    )
endfunction()

mullioncore_add_public_test(test_mullion_core_version test_version.cpp)
mullioncore_add_test(test_editor_command_line test_editor_command_line.cpp)
mullioncore_add_test(test_editor_launch_controller test_editor_launch_controller.cpp)
mullioncore_add_test(test_zone_manager_zorder test_zone_manager_zorder.cpp)
mullioncore_add_test(test_undo_texts test_undo_texts.cpp PluralForms.h)
mullioncore_add_test(test_editor_template_model test_editor_template_model.cpp)
mullioncore_add_test(test_editor_visibility_renumber test_editor_visibility_renumber.cpp)
mullioncore_add_test(test_ipc_layout_service test_ipc_layout_service.cpp FakePlacementServer.h)
mullioncore_add_test(test_editor_controller_ipc test_editor_controller_ipc.cpp FakePlacementServer.h)
