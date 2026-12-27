cmake_minimum_required(VERSION 3.21)
project(Winterfall VERSION 0.9.0 LANGUAGES CXX RC)

if(NOT WIN32)
    message(FATAL_ERROR "Winterfall is a native Windows application.")
endif()

add_executable(Winterfall WIN32
    src/main.cpp
    src/overlay.cpp
    src/snow_engine.cpp
    src/screen_capture.cpp
    src/hud_detector.cpp
    src/surface_tracker.cpp
    src/tray_icon.cpp
    src/diagnostics.cpp
    resources/winterfall.rc
)

target_compile_features(Winterfall PRIVATE cxx_std_17)
target_compile_definitions(Winterfall PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
)

target_include_directories(Winterfall PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(Winterfall PRIVATE
    d2d1
    d3d11
    dxgi
    dcomp
    dwmapi
    user32
    gdi32
    ole32
    shell32
    winmm
)

if(MSVC)
    target_compile_options(Winterfall PRIVATE /W4 /permissive- /utf-8 /EHsc)
    target_link_options(Winterfall PRIVATE /MANIFEST:NO /OPT:REF /OPT:ICF)
else()
    target_compile_options(Winterfall PRIVATE -Wall -Wextra -Wpedantic)
    target_link_options(Winterfall PRIVATE -municode)
endif()

set_target_properties(Winterfall PROPERTIES
    OUTPUT_NAME "Winterfall"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_hud_detector tests/test_hud_detector.cpp src/hud_detector.cpp)
    target_compile_features(test_hud_detector PRIVATE cxx_std_17)
    target_include_directories(test_hud_detector PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

    add_executable(test_surface_tracker tests/test_surface_tracker.cpp src/surface_tracker.cpp)
    target_compile_features(test_surface_tracker PRIVATE cxx_std_17)
    target_include_directories(test_surface_tracker PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

    add_executable(test_device_recovery tests/test_device_recovery.cpp)
    target_compile_features(test_device_recovery PRIVATE cxx_std_17)
    target_include_directories(test_device_recovery PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

    add_test(NAME device_recovery COMMAND test_device_recovery)
    add_test(NAME hud_detector COMMAND test_hud_detector)
    add_test(NAME surface_tracker COMMAND test_surface_tracker)
endif()
