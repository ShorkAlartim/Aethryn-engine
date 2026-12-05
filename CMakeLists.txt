cmake_minimum_required(VERSION 3.20)
project(Aethryn VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(OpenGL REQUIRED)

# SDL2: prefer a CMake package (vcpkg / official SDL2), fall back to pkg-config.
# AETHRYN is a console CLI, so don't let SDL2 add -mwindows on MinGW.
set(SDL2_NO_MWINDOWS ON)
find_package(SDL2 CONFIG QUIET)
if(TARGET SDL2::SDL2)
    set(AETHRYN_SDL2 SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    set(AETHRYN_SDL2 SDL2::SDL2-static)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    set(AETHRYN_SDL2 PkgConfig::SDL2)
endif()

add_library(aethryn_core STATIC
    engine/src/common.cpp
    engine/src/value.cpp
    engine/src/lexer.cpp
    engine/src/parser.cpp
    engine/src/world.cpp
    engine/src/input.cpp
    engine/src/interpreter.cpp
    engine/src/physics.cpp
    engine/src/assets.cpp
    engine/src/save.cpp
    engine/src/nav.cpp
    engine/src/net.cpp
    engine/src/stb_impl.cpp
    engine/src/renderer.cpp
    engine/src/sokol_impl.cpp
    engine/src/runtime.cpp
)

target_include_directories(aethryn_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_link_libraries(aethryn_core
    PUBLIC
        ${AETHRYN_SDL2}
        OpenGL::GL
)

if(WIN32)
    target_link_libraries(aethryn_core PUBLIC ws2_32)
endif()

target_compile_definitions(aethryn_core PRIVATE SDL_MAIN_HANDLED)

add_executable(aethryn cli/main.cpp)
target_link_libraries(aethryn PRIVATE aethryn_core)
target_compile_definitions(aethryn PRIVATE SDL_MAIN_HANDLED)

if(MSVC)
    target_compile_options(aethryn_core PRIVATE /W4 /permissive-)
    target_compile_options(aethryn PRIVATE /W4 /permissive-)
else()
    target_compile_options(aethryn_core PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
    target_compile_options(aethryn PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME aethryn_smoke
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.ae --headless --frames 150
    )
    set_tests_properties(aethryn_smoke PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_check_examples
        COMMAND aethryn check ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello_world.ae
    )
    set_tests_properties(aethryn_check_examples PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_fps_check
        COMMAND aethryn check ${CMAKE_CURRENT_SOURCE_DIR}/games/fps/game.ae
    )
    set_tests_properties(aethryn_fps_check PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_assets_check
        COMMAND aethryn check ${CMAKE_CURRENT_SOURCE_DIR}/examples/assets_demo.ae
    )
    set_tests_properties(aethryn_assets_check PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_save
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/save.ae --headless --frames 1
    )
    set_tests_properties(aethryn_save PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_friction
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/friction.ae --headless --frames 90
    )
    set_tests_properties(aethryn_friction PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_nav
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/nav.ae --headless --frames 1
    )
    set_tests_properties(aethryn_nav PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_slope
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/slope.ae --headless --frames 150
    )
    set_tests_properties(aethryn_slope PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_net
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/net.ae --headless --frames 1
    )
    set_tests_properties(aethryn_net PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME aethryn_menu
        COMMAND aethryn run ${CMAKE_CURRENT_SOURCE_DIR}/tests/menu.ae --headless --frames 1
    )
    set_tests_properties(aethryn_menu PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif()

install(TARGETS aethryn RUNTIME DESTINATION bin)
