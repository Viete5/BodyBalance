add_executable(bodybalance_tests physics_tests.cpp)
target_link_libraries(bodybalance_tests PRIVATE bodybalance_core engine_core)
enable_project_warnings(bodybalance_tests)

foreach(test_name IN ITEMS world bodies contacts joints platform replay independence skeleton human passive human_replay
                           analysis motor actions prediction simulation effects recovery double_push
                           platform_tilt expanded_actions search_depth camera)
    add_test(NAME ${test_name} COMMAND bodybalance_tests ${test_name})
endforeach()

if(BALANCE_BUILD_GUI)
    # Проверяем чтение, компиляцию и линковку на разных входных данных.
    file(GENERATE OUTPUT "empty.frag" CONTENT "")
    file(GENERATE OUTPUT "invalid.frag" CONTENT "#version 330 core\ninvalid shader")
    file(GENERATE OUTPUT "mismatch.frag" CONTENT [=[#version 330 core
in vec3 vertexColor;
out vec4 pixel;
void main() { pixel = vec4(vertexColor, 1.0); }
]=])
    add_executable(bodybalance_graphics_tests graphics_tests.cpp)
    target_link_libraries(bodybalance_graphics_tests PRIVATE bodybalance_ui)
    target_compile_definitions(bodybalance_graphics_tests PRIVATE
        BODYBALANCE_ENGINE_ASSETS_DIR="${ENGINE_ASSETS_DIR}"
        TEST_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    enable_project_warnings(bodybalance_graphics_tests)
    add_test(NAME graphics COMMAND bodybalance_graphics_tests)
    set_tests_properties(graphics PROPERTIES LABELS graphics TIMEOUT 20)
endif()

add_executable(bodybalance_adt_tests adt_tests.cpp)
target_include_directories(bodybalance_adt_tests PRIVATE ../include_external)
enable_project_warnings(bodybalance_adt_tests)
add_test(NAME adt COMMAND bodybalance_adt_tests)
