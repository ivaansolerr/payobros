cmake_minimum_required(VERSION 3.16)
project(game VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generar el ejecutable 'game' (o 'game.exe') en la raíz del proyecto
# (En la build web, Emscripten deja los archivos en el directorio de build)
if(NOT EMSCRIPTEN)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    foreach(CONFIG_TYPE DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_TYPE} "${CMAKE_CURRENT_SOURCE_DIR}")
    endforeach()
endif()

include(FetchContent)

# ==============================================================================
# 1. Dependencias: Raylib y Box2D v2.4.1 (EnTT ya está en vendor/include)
# ==============================================================================
find_package(raylib QUIET)
if(NOT raylib_FOUND)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG        5.5
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(raylib)
endif()

find_package(box2d QUIET)
if(NOT box2d_FOUND)
    set(BOX2D_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(BOX2D_BUILD_TESTBED OFF CACHE BOOL "" FORCE)
    set(BOX2D_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        box2d
        GIT_REPOSITORY https://github.com/erincatto/box2d.git
        GIT_TAG        v2.4.1
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(box2d)
endif()

# ==============================================================================
# 2. Fuentes e includes
# ==============================================================================
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(game ${SOURCES})

target_include_directories(game PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ecs"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ecs/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ecs/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/entities"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/levels"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/objects"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/states"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui"
)

if(MSVC)
    target_compile_options(game PRIVATE /W4)
else()
    target_compile_options(game PRIVATE -Wall -Wextra -O2)
endif()

# ==============================================================================
# 3. Enlazado multiplataforma
# ==============================================================================
target_link_libraries(game PRIVATE raylib box2d)

if(EMSCRIPTEN)
    # Build web (HTML5/WebAssembly). Los assets se empaquetan en el .data
    # con la misma ruta relativa que usa el juego: src/assets/...
    set(CMAKE_EXECUTABLE_SUFFIX ".html")
    set_target_properties(game PROPERTIES OUTPUT_NAME "index")
    target_link_options(game PRIVATE
        -sUSE_GLFW=3
        -sASYNCIFY                  # permite mantener el while() de main.cpp
        -sASYNCIFY_STACK_SIZE=65536
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=134217728
        -sSTACK_SIZE=1048576
        -sFORCE_FILESYSTEM=1
        -lidbfs.js                   # guardado persistente (IndexedDB)
        -sEXIT_RUNTIME=0
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/src/assets@/src/assets"
        "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html")
elseif(WIN32)
    target_link_libraries(game PRIVATE opengl32 gdi32 winmm)
    if(MINGW)
        target_link_options(game PRIVATE -static-libgcc -static-libstdc++)
    endif()
elseif(UNIX AND NOT APPLE)
    target_link_libraries(game PRIVATE GL m pthread dl rt X11)
endif()

# ==============================================================================
# 4. Regla install (equivalente a make install / empaquetado Debian)
# ==============================================================================
install(TARGETS game RUNTIME DESTINATION bin RENAME payobros)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/assets" DESTINATION share/payobros)
