cmake_minimum_required(VERSION 3.30...4.5)
project(LastStand VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(BUILD_TESTING "Build unit tests" OFF)
option(LASTSTAND_WERROR "Treat warnings in our own code as errors" OFF)

# Warnings for our own targets, so the dependencies keep theirs.
add_library(laststand_warnings INTERFACE)
target_compile_options(laststand_warnings INTERFACE
    -Wall -Wextra -Wpedantic $<$<BOOL:${LASTSTAND_WERROR}>:-Werror>
)

include(cmake/CPM.cmake)

if(EMSCRIPTEN)
    set(PLATFORM Web CACHE STRING "" FORCE)
endif()

CPMAddPackage(
    NAME raylib
    GITHUB_REPOSITORY raysan5/raylib
    GIT_TAG 6.2
    SYSTEM YES
    OPTIONS "BUILD_EXAMPLES OFF" "BUILD_GAMES OFF"
)

CPMAddPackage(
    NAME nlohmann_json
    GITHUB_REPOSITORY nlohmann/json
    VERSION 3.12.0
    SYSTEM YES
)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_executable(${PROJECT_NAME} ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE src)

target_link_libraries(${PROJECT_NAME} PRIVATE
    raylib
    nlohmann_json::nlohmann_json
    laststand_warnings
)

if(EMSCRIPTEN)
    # Only what the game loads ships to the browser; the packs hold far more than that.
    set(WEB_ASSETS
        assets/fonts/LilitaOne-Regular.ttf
        "assets/packs/kenney-tower-defense-top-down/PNG/Default size/towerDefense_tile130.png"
        "assets/packs/kenney-tower-defense-top-down/PNG/Default size/towerDefense_tile131.png"
        "assets/packs/kenney-tower-defense-top-down/PNG/Default size/towerDefense_tile271.png"
        "assets/packs/kenney-tower-defense-top-down/PNG/Default size/towerDefense_tile294.png"
        "assets/packs/kenney-particle-pack/PNG (Transparent)/smoke_04.png"
        "assets/packs/kenney-particle-pack/PNG (Transparent)/star_06.png"
        "assets/packs/kenney-particle-pack/PNG (Transparent)/scorch_02.png"
    )
    # Music is most of the download, so the page opens without it and fetches it while the menu is up.
    set(WEB_MUSIC
        assets/packs/ninja-adventure/audio/music/theme_dream.ogg
        assets/packs/ninja-adventure/audio/music/theme_plain.ogg
        assets/packs/ninja-adventure/audio/music/theme_swamp.ogg
        assets/packs/ninja-adventure/audio/music/theme_lost_village.ogg
    )
    list(TRANSFORM WEB_MUSIC PREPEND "${CMAKE_SOURCE_DIR}/")
    set(WEB_PRELOADS "")
    foreach(asset ${WEB_ASSETS})
        list(APPEND WEB_PRELOADS "SHELL:--preload-file \"${CMAKE_SOURCE_DIR}/${asset}@${asset}\"")
    endforeach()
    target_compile_options(${PROJECT_NAME} PRIVATE
        -fexperimental-library
        $<$<CONFIG:Release>:-O3>
    )
    set_target_properties(${PROJECT_NAME} PROPERTIES
        SUFFIX ".html"
        LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html
    )
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_SOURCE_DIR}/web/manifest.webmanifest
            ${CMAKE_SOURCE_DIR}/web/icon-192.png
            ${CMAKE_SOURCE_DIR}/web/icon-512.png
            $<TARGET_FILE_DIR:${PROJECT_NAME}>
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/music
        COMMAND ${CMAKE_COMMAND} -E copy ${WEB_MUSIC} $<TARGET_FILE_DIR:${PROJECT_NAME}>/music
    )
    # Opening the audio device is the only thing that sleeps. Left to itself Asyncify assumes any
    # indirect call might, and instruments the whole game for it.
    set(WEB_SLEEPERS main ma_device_init ma_device_init__webaudio)
    list(JOIN WEB_SLEEPERS "','" WEB_SLEEPERS)
    target_link_options(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:-O3>
        "SHELL:-s USE_GLFW=3"
        "SHELL:-s WASM=1"
        "SHELL:-s INITIAL_MEMORY=67108864"
        "SHELL:-s ALLOW_MEMORY_GROWTH=1"
        "SHELL:-s ASYNCIFY"
        "SHELL:-s ASYNCIFY_IGNORE_INDIRECT=1"
        "SHELL:-s ASYNCIFY_ADD=\"['${WEB_SLEEPERS}']\""
        ${WEB_PRELOADS}
        "SHELL:--shell-file ${CMAKE_SOURCE_DIR}/web/shell.html"
    )
else()
    if(UNIX AND NOT APPLE)
        target_link_libraries(${PROJECT_NAME} PRIVATE m pthread dl)
    endif()
    # Copy assets to build directory
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
    )
endif()

if(BUILD_TESTING AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(tests)
endif()
