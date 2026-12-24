cmake_minimum_required(VERSION 3.25)
project(snip VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_compile_options(/W4 /WX /permissive- /utf-8 /guard:cf)
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)

add_library(core STATIC src/core.cpp)
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC user32)

add_executable(snip WIN32
    src/main.cpp src/canvas.cpp src/selector.cpp src/output.cpp src/settings.cpp src/theme.cpp
    src/hotkey_dialog.cpp src/folder_picker.cpp src/worker.cpp src/capture.cpp src/preview.cpp res/snip.rc res/snip.manifest)
target_link_libraries(snip PRIVATE core gdi32 shell32 ole32 advapi32 comctl32 dwmapi uxtheme imm32 shcore shlwapi windowscodecs)

enable_testing()
add_executable(core_tests tests/core_tests.cpp)
target_link_libraries(core_tests PRIVATE core)
add_test(NAME core COMMAND core_tests)

add_executable(selector_tests tests/selector_tests.cpp src/canvas.cpp src/selector.cpp src/theme.cpp)
target_link_libraries(selector_tests PRIVATE core gdi32 advapi32 dwmapi shcore)
add_test(NAME selector COMMAND selector_tests)

add_executable(settings_tests tests/settings_tests.cpp src/settings.cpp)
target_link_libraries(settings_tests PRIVATE core shell32 ole32 advapi32)
add_test(NAME settings COMMAND settings_tests)
