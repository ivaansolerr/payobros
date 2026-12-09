cmake_minimum_required(VERSION 3.16)
project(MayoBros VERSION 1.0.0 LANGUAGES CXX)

# Estándar C++17 obligatorio
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Exportar compile_commands.json (útil para VSCode / clangd)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# ==============================================================================
# 1. Dependencias: Raylib y Box2D (v2.4.1)
# ==============================================================================
find_package(raylib QUIET)
if(NOT raylib_FOUND)
    message(STATUS "Raylib no encontrada en el sistema. Descargando con FetchContent...")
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
    message(STATUS "Box2D no encontrada en el sistema. Descargando v2.4.1 con FetchContent...")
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
# 2. Archivos fuente y cabeceras del juego
# ==============================================================================
set(SOURCES
    src/main.cpp
    src/core/GameProgress.cpp
    src/core/StateMachine.cpp
    src/entities/Enemy.cpp
    src/entities/Player.cpp
    src/levels/Level.cpp
    src/objects/Projectile.cpp
    src/objects/weapons/MeleeWeapon.cpp
    src/objects/weapons/Weapon.cpp
    src/states/GameOverState.cpp
    src/states/MenuState.cpp
    src/states/PauseState.cpp
    src/states/PlayState.cpp
    src/states/SkinSelectState.cpp
    src/states/VictoryState.cpp
    src/ui/UiTheme.cpp
)

add_executable(${PROJECT_NAME} ${SOURCES})

# Mantener compatibilidad con los #include actuales (src y subcarpetas)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/entities
    ${CMAKE_CURRENT_SOURCE_DIR}/src/levels
    ${CMAKE_CURRENT_SOURCE_DIR}/src/objects
    ${CMAKE_CURRENT_SOURCE_DIR}/src/objects/weapons
    ${CMAKE_CURRENT_SOURCE_DIR}/src/states
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
)

# Flags de compilación multiplataforma
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
endif()

# ==============================================================================
# 3. Enlazado de librerías según el Sistema Operativo
# ==============================================================================
target_link_libraries(${PROJECT_NAME} PRIVATE raylib box2d)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE opengl32 gdi32 winmm)
    # En MinGW, enlazar estáticamente runtime C/C++ para evitar errores de DLLs faltantes
    if(MINGW)
        target_link_options(${PROJECT_NAME} PRIVATE -static-libgcc -static-libstdc++)
    endif()
elseif(UNIX AND NOT APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE GL m pthread dl rt X11)
endif()

# ==============================================================================
# 4. Copia automática de assets junto al ejecutable
# ==============================================================================
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/src/assets"
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>/src/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/src/assets"
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets"
    COMMENT "Copiando recursos (assets) al directorio de salida..."
)
