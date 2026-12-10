cmake_minimum_required(VERSION 3.31)

if (APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64")
endif()

project(PokeFinder VERSION 4.4.2)

# PokeFinderPlus: release version = PokéFinder base version + "-plus.N" (N = PokeFinderPlus release on that base).
# Shown in the title and About box; the update check compares it with the latest release tag, and CI requires
# the release tag to be "v" + this. Bump N for each release.
set(POKEFINDERPLUS_VERSION "${PROJECT_VERSION}-plus.3")

option(TEST "Run Tests" OFF)
option(ENABLE_SIMD "Enable SIMD" ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/Zc:preprocessor)
endif ()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/CMake")

find_package(Python3 3.14 COMPONENTS Interpreter REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
find_package(Threads REQUIRED)

qt_standard_project_setup()

add_library(PokeFinderIncludes INTERFACE)
target_include_directories(PokeFinderIncludes INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# PokeFinderPlus: the Poke*Plus look (palette, frame, components), git submodule pinned per app
add_subdirectory(External/PokePlusUi)
add_subdirectory(Core)
if (TEST)
    add_compile_definitions(TEST)
    enable_testing()
    add_subdirectory(Test)
endif ()
add_subdirectory(Model)
add_subdirectory(Form)

qt_add_executable(PokeFinder WIN32 MACOSX_BUNDLE MANUAL_FINALIZATION main.cpp)

target_sources(PokeFinder PRIVATE
    "$<$<PLATFORM_ID:Windows>:appicon.rc>"
    "$<$<PLATFORM_ID:Darwin>:${CMAKE_CURRENT_SOURCE_DIR}/pokefinder.icns>"
)

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/pokefinder.icns PROPERTIES 
    MACOSX_PACKAGE_LOCATION "Resources"
)

set_target_properties(PokeFinder PROPERTIES 
    MACOSX_BUNDLE_ICON_FILE pokefinder.icns
    MACOSX_BUNDLE_BUNDLE_NAME PokeFinderPlus # PokeFinderPlus: name in the macOS menu bar (settings keep the PokeFinder name)
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.vict0rious7.pokefinderplus # PokeFinderPlus: settings stay under "PokeFinder Team"
)

# PokeFinderPlus: the Dock and Finder show the bundle's file name, so build PokeFinderPlus.app on macOS
if (APPLE)
    set_target_properties(PokeFinder PROPERTIES OUTPUT_NAME PokeFinderPlus)
endif()

target_link_libraries(PokeFinder PRIVATE PokeFinderCore PokeFinderForm PokePlusUi Qt6::Core Qt6::Widgets Threads::Threads) # PokeFinderPlus: PokePlusUi

# PokeFinderPlus: the Gen 2 Celebi tables (a folder with one <lang>/manifest.json pack per language, ~48 MB each; not in the
# repo) copied next to the app: Contents/Resources/celebi on macOS, celebi/ beside the executable elsewhere
set(POKEFINDERPLUS_CELEBI_TABLES "" CACHE PATH "Folder of the Gen 2 Celebi tables to ship with the app (empty: none)")
if (POKEFINDERPLUS_CELEBI_TABLES)
    if (APPLE)
        set(CELEBI_DEST "$<TARGET_BUNDLE_CONTENT_DIR:PokeFinder>/Resources/celebi")
    else()
        set(CELEBI_DEST "$<TARGET_FILE_DIR:PokeFinder>/celebi")
    endif()
    add_custom_command(TARGET PokeFinder POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${POKEFINDERPLUS_CELEBI_TABLES}" "${CELEBI_DEST}")
endif()

qt_finalize_target(PokeFinder)
