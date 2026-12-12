cmake_minimum_required(VERSION 3.24)
project(BodyBalance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BALANCE_BUILD_GUI "Build the graphical engine and BodyBalance application" ON)
include(FetchContent)
include(CTest)

function(enable_project_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

set(BOX2D_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_TESTBED OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_DOCS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(box2d
    URL https://codeload.github.com/erincatto/box2d/tar.gz/refs/tags/v2.4.1
    URL_HASH SHA256=d6b4650ff897ee1ead27cf77a5933ea197cbeef6705638dd181adc2e816b23c2
)
FetchContent_MakeAvailable(box2d)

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
    set(ENGINE_ASSETS_DIR "${CMAKE_CURRENT_BINARY_DIR}/assets/engine")
endif()

set(ENGINE_BUILD_GUI "${BALANCE_BUILD_GUI}")
add_subdirectory(engine)
add_subdirectory(application)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
