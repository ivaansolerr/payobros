cmake_minimum_required(VERSION 3.16)
project(mayobros VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Evitar colisión con la carpeta 'build/' del Makefile
if("${CMAKE_BINARY_DIR}" STREQUAL "${CMAKE_SOURCE_DIR}/build")
    message(FATAL_ERROR "Usa una carpeta distinta para CMake, por ejemplo: cmake -S . -B build-cmake")
endif()

# Colocar el ejecutable 'mayobros' (o 'mayobros.exe') en la raíz del proyecto
# tanto en generadores de una configuración (Make/Ninja) como multiconfiguración (Visual Studio)
# (En la build web, Emscripten deja los archivos en el directorio de build)
if(NOT EMSCRIPTEN)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    foreach(CONFIG_TYPE DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_TYPE} "${CMAKE_CURRENT_SOURCE_DIR}")
    endforeach()
endif()

include(FetchContent)

# ==============================================================================
# 1. Raylib (sistema o descarga automática multiplataforma)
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

# ==============================================================================
# 2. Box2D y EnTT (cabeceras unificadas desde vendor/include)
# ==============================================================================
set(VENDOR_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/include")
set(VENDOR_BOX2D_LIB   "${CMAKE_CURRENT_SOURCE_DIR}/vendor/lib/libbox2d.a")

# (Emscripten también define UNIX, pero ese .a es x86: la build web compila Box2D)
if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN AND EXISTS "${VENDOR_BOX2D_LIB}")
    # En Linux usamos el libbox2d.a precompilado en vendor/lib
    add_library(vendor_box2d STATIC IMPORTED)
    set_target_properties(vendor_box2d PROPERTIES
        IMPORTED_LOCATION "${VENDOR_BOX2D_LIB}"
        INTERFACE_INCLUDE_DIRECTORIES "${VENDOR_INCLUDE_DIR}"
    )
    set(BOX2D_TARGET vendor_box2d)
else()
    # En Windows (MinGW/MSVC) o macOS el .a de Linux no es compatible:
    # usamos Box2D del sistema o compilamos exactamente la misma versión v2.4.1
    find_package(box2d QUIET)
    if(box2d_FOUND)
        set(BOX2D_TARGET box2d)
    else()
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
        set(BOX2D_TARGET box2d)
    endif()
endif()

# ==============================================================================
# 3. Fuentes e includes
# ==============================================================================
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(mayobros ${SOURCES})

# vendor/include va primero para garantizar la versión exacta de EnTT y Box2D
target_include_directories(mayobros PRIVATE
    "${VENDOR_INCLUDE_DIR}"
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
target_compile_definitions(mayobros PRIVATE
    MAYOBROS_ASSET_DIR=\"${CMAKE_INSTALL_PREFIX}/share/mayobros/assets\"
)

# Flags de compilación según compilador (MSVC vs GCC/Clang)
if(MSVC)
    target_compile_options(mayobros PRIVATE /W4 /utf-8)
else()
    target_compile_options(mayobros PRIVATE -Wall -Wextra -O2)
endif()

# ==============================================================================
# 4. Enlazado multiplataforma
# ==============================================================================
target_link_libraries(mayobros PRIVATE raylib ${BOX2D_TARGET})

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
        # Evita errores de DLLs faltantes (libstdc++-6.dll, libgcc_s_seh-1.dll) en Windows
        target_link_options(mayobros PRIVATE -static-libgcc -static-libstdc++)
    endif()
elseif(APPLE)
    target_link_libraries(mayobros PRIVATE
        "-framework IOKit"
        "-framework Cocoa"
        "-framework OpenGL"
    )
elseif(UNIX)
    target_link_libraries(mayobros PRIVATE GL m pthread dl rt X11)
endif()

# ==============================================================================
# 5. Instalación (equivalente a make install)
# ==============================================================================
install(TARGETS mayobros RUNTIME DESTINATION bin)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/assets" DESTINATION share/mayobros)
