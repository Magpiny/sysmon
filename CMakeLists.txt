cmake_minimum_required(VERSION 3.28)
project(sysmon VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SYSMON_BUILD_TESTS "Build SysMon unit, filesystem, network, and regression tests" ON)

# ==============================================================================
# ChartPlus (libwxchartplus) dependency
# Uses local sibling checkout if present, otherwise fetches v0.2 from GitHub
# ==============================================================================
set(CHARTPLUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CHARTPLUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CHARTPLUS_BUILD_FFI OFF CACHE BOOL "" FORCE)
set(CHARTPLUS_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(CHARTPLUS_BUILD_WX ON CACHE BOOL "" FORCE)

set(SYSMON_CHARTPLUS_DIR "" CACHE PATH "Optional local path to chartplus source tree")
if(SYSMON_CHARTPLUS_DIR AND EXISTS "${SYSMON_CHARTPLUS_DIR}/CMakeLists.txt")
    message(STATUS "Using local ChartPlus from SYSMON_CHARTPLUS_DIR: ${SYSMON_CHARTPLUS_DIR}")
    add_subdirectory("${SYSMON_CHARTPLUS_DIR}" "${CMAKE_BINARY_DIR}/_deps/chartplus-build" EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../chartrplus/CMakeLists.txt")
    message(STATUS "Using local sibling ChartPlus: ${CMAKE_CURRENT_SOURCE_DIR}/../chartrplus")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../chartrplus" "${CMAKE_BINARY_DIR}/_deps/chartplus-build" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(
        chartplus
        GIT_REPOSITORY https://github.com/Magpiny/chartplus.git
        GIT_TAG v0.2
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(chartplus)
endif()

# Guard against GCC 14 -O3 false-positive -Wstringop-overflow inside libstdc++ std::vector::insert
# when ChartPlus builds with -Werror (e.g. AlmaLinux/RHEL 9 gcc-toolset-14).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    if(TARGET chartplus_core)
        target_compile_options(chartplus_core PRIVATE -Wno-stringop-overflow)
    endif()
    if(TARGET wxChartPlus)
        target_compile_options(wxChartPlus PRIVATE -Wno-stringop-overflow)
    endif()
endif()

# ==============================================================================
# System Dependencies
# ==============================================================================
find_package(wxWidgets REQUIRED COMPONENTS core base xrc xml)
include(${wxWidgets_USE_FILE})

find_package(Threads REQUIRED)
find_package(CURL REQUIRED)
find_package(ALSA REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(DRM REQUIRED IMPORTED_TARGET libdrm)
pkg_check_modules(GTK3 IMPORTED_TARGET gtk+-3.0)

# ==============================================================================
# SysMon Core Telemetry Library (shared by app + test suite)
# ==============================================================================
add_library(sysmon_core STATIC
    src/utils.cpp
    src/telemetry.cpp
)

target_include_directories(sysmon_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(sysmon_core PUBLIC
    ${wxWidgets_LIBRARIES}
    Threads::Threads
    CURL::libcurl
    ALSA::ALSA
    PkgConfig::DRM
)

target_compile_options(sysmon_core PRIVATE -Wall -Wextra)

# ==============================================================================
# SysMon Executable
# ==============================================================================
add_executable(sysmon
    src/main.cpp
    src/panels/system_info_panel.cpp
    src/panels/processes_panel.cpp
    src/panels/disk_usage_panel.cpp
    src/panels/misc_panel.cpp
    src/panels/apps_panel.cpp
)

target_link_libraries(sysmon PRIVATE
    sysmon_core
    chartplus::wx
)
if(TARGET PkgConfig::GTK3)
    target_link_libraries(sysmon PRIVATE PkgConfig::GTK3)
    target_compile_definitions(sysmon PRIVATE SYSMON_HAVE_GTK3=1)
endif()

target_compile_options(sysmon PRIVATE -Wall -Wextra)

# ==============================================================================
# Test Suite (Unit, Filesystem/Disk Usage, Network/Telemetry, Regression/Edge)
# ==============================================================================
if(SYSMON_BUILD_TESTS)
    enable_testing()

    function(sysmon_add_test target_name source_file)
        add_executable(${target_name} ${source_file})
        target_link_libraries(${target_name} PRIVATE sysmon_core chartplus::wx)
        target_compile_options(${target_name} PRIVATE -Wall -Wextra)
        add_test(NAME ${target_name} COMMAND ${target_name})
    endfunction()

    sysmon_add_test(sysmon_test_unit tests/test_unit.cpp)
    sysmon_add_test(sysmon_test_filesystem tests/test_filesystem.cpp)
    sysmon_add_test(sysmon_test_network tests/test_network.cpp)
    sysmon_add_test(sysmon_test_regression tests/test_regression.cpp)
endif()

# ==============================================================================
# Installation Rules
# ==============================================================================
include(GNUInstallDirs)

install(TARGETS sysmon
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES assets/sysmon.desktop
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
)

install(FILES assets/sysmon.png
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/256x256/apps
    RENAME sysmon.png
)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/sysmon.svg")
    install(FILES assets/sysmon.svg
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
        RENAME sysmon.svg
    )
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/docs/sysmon.1")
    install(FILES docs/sysmon.1
        DESTINATION ${CMAKE_INSTALL_MANDIR}/man1
    )
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    install(FILES LICENSE
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/sysmon
    )
endif()
