cmake_minimum_required(VERSION 3.16)

project(obs-scene-groups-manager VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(OSGM_BUILD_TESTS "Build standalone unit test suite" ON)
option(OSGM_BUILD_TESTS_ONLY "Build only pure C++ unit tests without OBS/Qt" OFF)

# Core pure-C++ sources (shared between plugin DLL and automated tests)
set(OSGM_CORE_SOURCES
    src/utils/simple-json.cpp
    src/multiview-controller.cpp
    src/scene-groups-manager.cpp
    src/scene-tracker.cpp
    src/persistence.cpp
)

set(OSGM_CORE_HEADERS
    src/models/scene-group.hpp
    src/models/scene-state.hpp
    src/models/plugin-settings.hpp
    src/utils/uuid-generator.hpp
    src/utils/simple-json.hpp
    src/multiview-controller.hpp
    src/scene-groups-manager.hpp
    src/scene-tracker.hpp
    src/persistence.hpp
)

if(NOT OSGM_BUILD_TESTS_ONLY)
    # ------------------------------------------------------------------
    # OBS Studio 27.2.4 + Qt 5.15.2 native plugin target (Windows/MSVC)
    # ------------------------------------------------------------------
    # Expected CMake variables when building out-of-tree on Windows:
    #   -DLIBOBS_INCLUDE_DIR="C:/obs-studio/libobs"
    #   -DLIBOBS_LIB="C:/obs-studio/build/libobs/Release/obs.lib"
    #   -DOBS_FRONTEND_INCLUDE_DIR="C:/obs-studio/UI/obs-frontend-api"
    #   -DOBS_FRONTEND_LIB="C:/obs-studio/build/UI/obs-frontend-api/Release/obs-frontend-api.lib"
    #   -DCMAKE_PREFIX_PATH="C:/Qt/5.15.2/msvc2019_64"
    # ------------------------------------------------------------------

    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC OFF)
    set(CMAKE_AUTORCC OFF)

    find_package(Qt5 5.15 REQUIRED COMPONENTS Core Widgets)

    if(NOT LIBOBS_INCLUDE_DIR)
        find_path(LIBOBS_INCLUDE_DIR obs.h
            HINTS
                "${OBS_SOURCE_DIR}/libobs"
                "${CMAKE_SOURCE_DIR}/../obs-studio/libobs"
        )
    endif()

    if(NOT OBS_FRONTEND_INCLUDE_DIR)
        find_path(OBS_FRONTEND_INCLUDE_DIR obs-frontend-api.h
            HINTS
                "${OBS_SOURCE_DIR}/UI/obs-frontend-api"
                "${CMAKE_SOURCE_DIR}/../obs-studio/UI/obs-frontend-api"
        )
    endif()

    if(NOT LIBOBS_LIB)
        find_library(LIBOBS_LIB NAMES obs libobs
            HINTS
                "${OBS_BUILD_DIR}/libobs/Release"
                "${OBS_BUILD_DIR}/libobs/Debug"
                "${OBS_BUILD_DIR}/libobs"
        )
    endif()

    if(NOT OBS_FRONTEND_LIB)
        find_library(OBS_FRONTEND_LIB NAMES obs-frontend-api libobs-frontend-api
            HINTS
                "${OBS_BUILD_DIR}/UI/obs-frontend-api/Release"
                "${OBS_BUILD_DIR}/UI/obs-frontend-api/Debug"
                "${OBS_BUILD_DIR}/UI/obs-frontend-api"
        )
    endif()

    if(NOT LIBOBS_INCLUDE_DIR OR NOT OBS_FRONTEND_INCLUDE_DIR OR
       NOT LIBOBS_LIB OR NOT OBS_FRONTEND_LIB)
        message(FATAL_ERROR
            "OBS Studio 27.2.4 headers/libs not found.\n"
            "Provide LIBOBS_INCLUDE_DIR, OBS_FRONTEND_INCLUDE_DIR, "
            "LIBOBS_LIB, and OBS_FRONTEND_LIB, or pass "
            "-DOSGM_BUILD_TESTS_ONLY=ON to build unit tests only.")
    endif()

    set(OSGM_PLUGIN_SOURCES
        ${OSGM_CORE_SOURCES}
        src/collection-manager.cpp
        src/scene-groups-dock.cpp
        src/plugin-main.cpp
    )

    set(OSGM_PLUGIN_HEADERS
        ${OSGM_CORE_HEADERS}
        src/collection-manager.hpp
        src/scene-groups-dock.hpp
        src/plugin-main.hpp
    )

    if(WIN32)
        list(APPEND OSGM_PLUGIN_SOURCES src/obs-scene-groups-manager.rc)
    endif()

    add_library(obs-scene-groups-manager MODULE
        ${OSGM_PLUGIN_SOURCES}
        ${OSGM_PLUGIN_HEADERS}
    )

    target_compile_definitions(obs-scene-groups-manager PRIVATE
        OSGM_WITH_OBS=1
        UNICODE
        _UNICODE
    )

    target_include_directories(obs-scene-groups-manager PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${LIBOBS_INCLUDE_DIR}"
        "${OBS_FRONTEND_INCLUDE_DIR}"
    )

    target_link_libraries(obs-scene-groups-manager PRIVATE
        "${LIBOBS_LIB}"
        "${OBS_FRONTEND_LIB}"
        Qt5::Core
        Qt5::Widgets
    )

    if(MSVC)
        target_compile_options(obs-scene-groups-manager PRIVATE /W4 /utf-8 /EHsc)
    else()
        target_compile_options(obs-scene-groups-manager PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    set_target_properties(obs-scene-groups-manager PROPERTIES
        PREFIX ""
        OUTPUT_NAME "obs-scene-groups-manager"
    )

    # Install layout matching OBS Studio 27.2.4 on Windows
    if(WIN32)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(OBS_PLUGIN_ARCH "64bit")
        else()
            set(OBS_PLUGIN_ARCH "32bit")
        endif()
        install(TARGETS obs-scene-groups-manager
            RUNTIME DESTINATION "obs-plugins/${OBS_PLUGIN_ARCH}"
            LIBRARY DESTINATION "obs-plugins/${OBS_PLUGIN_ARCH}"
        )
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/locale"
            DESTINATION "data/obs-plugins/obs-scene-groups-manager"
        )
    endif()
endif()

if(OSGM_BUILD_TESTS OR OSGM_BUILD_TESTS_ONLY)
    enable_testing()

    add_executable(osgm_tests
        ${OSGM_CORE_SOURCES}
        tests/scene-groups-tests.cpp
        tests/scene-tracker-tests.cpp
        tests/multiview-tests.cpp
        tests/persistence-tests.cpp
        tests/test-main.cpp
    )

    target_include_directories(osgm_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests"
    )

    if(MSVC)
        target_compile_options(osgm_tests PRIVATE /W4 /utf-8 /EHsc)
    else()
        target_compile_options(osgm_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME osgm_unit_tests COMMAND osgm_tests)
endif()
