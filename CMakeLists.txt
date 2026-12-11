cmake_minimum_required(VERSION 3.24)
project(BodyBalance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BALANCE_BUILD_GUI "Build the GLFW/OpenGL experiment viewer" ON)
include(FetchContent)
include(CTest)

set(BOX2D_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_TESTBED OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_DOCS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(box2d
    URL https://codeload.github.com/erincatto/box2d/tar.gz/refs/tags/v2.4.1
    URL_HASH SHA256=d6b4650ff897ee1ead27cf77a5933ea197cbeef6705638dd181adc2e816b23c2
)
FetchContent_MakeAvailable(box2d)

add_library(balance_physics
    src/physics/world.cpp
    src/physics/snapshot.cpp
)
target_link_libraries(balance_physics PUBLIC box2d)
target_include_directories(balance_physics PUBLIC include include_external)

add_library(balance_experiments src/experiments/experiments.cpp)
target_link_libraries(balance_experiments PUBLIC balance_physics)

function(balance_enable_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()
balance_enable_warnings(balance_physics)
balance_enable_warnings(balance_experiments)

if(BUILD_TESTING)
    add_executable(balance_tests tests/physics_tests.cpp)
    target_link_libraries(balance_tests PRIVATE balance_experiments)
    balance_enable_warnings(balance_tests)
    foreach(test_name IN ITEMS world bodies contacts joints scenes replay)
        add_test(NAME ${test_name} COMMAND balance_tests ${test_name})
    endforeach()
endif()

if(BALANCE_BUILD_GUI)
    find_package(OpenGL REQUIRED)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw
        URL https://codeload.github.com/glfw/glfw/tar.gz/refs/tags/3.4
        URL_HASH SHA256=c038d34200234d071fae9345bc455e4a8f2f544ab60150765d7704e08f3dac01
    )
    FetchContent_Declare(imgui
        URL https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.91.9b
        URL_HASH SHA256=8e1bbc76c71d74fef2fb85db7e7ca8eba13d6a86623c54992b60162db554ffdb
    )
    FetchContent_MakeAvailable(glfw imgui)

    add_library(balance_imgui
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(balance_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
    target_link_libraries(balance_imgui PUBLIC glfw OpenGL::GL)

    add_executable(body_balance
        src/app/main.cpp
        src/app/controls.cpp
        src/graphics/debug_renderer.cpp
    )
    target_link_libraries(body_balance PRIVATE balance_experiments balance_imgui)
    target_compile_definitions(body_balance PRIVATE GLFW_INCLUDE_NONE GL_SILENCE_DEPRECATION)
    balance_enable_warnings(body_balance)
endif()
