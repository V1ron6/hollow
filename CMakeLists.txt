cmake_minimum_required(VERSION 3.20)
project(hollow LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform-independent logic: config parsing (the gesture code is header-only).
add_library(hollow_logic STATIC src/settings/settings.cpp)
target_include_directories(hollow_logic PUBLIC src)
target_include_directories(hollow_logic SYSTEM PUBLIC third_party)

# Tests build and run on any OS.
enable_testing()
foreach(t cursor gesture engine settings roi desktop guard)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE hollow_logic)
  add_test(NAME ${t} COMMAND test_${t})
  if(MSVC)
    target_compile_options(test_${t} PRIVATE /W4)
  endif()
endforeach()
target_compile_definitions(test_settings PRIVATE HOLLOW_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# The app itself is Windows only.
if(WIN32)
  enable_language(RC)
  find_package(OpenCV REQUIRED COMPONENTS core imgproc videoio highgui dnn)

  add_executable(hollow
    src/main.cpp
    src/vision/hand_tracker.cpp
    src/input/mouse.cpp
    src/input/keyboard.cpp
    src/input/system.cpp
    src/input/launch.cpp
    src/ui/tray.cpp
    src/ui/settings_window.cpp
    src/app.rc
  )
  target_include_directories(hollow PRIVATE ${OpenCV_INCLUDE_DIRS})
  target_compile_definitions(hollow PRIVATE NOMINMAX)  # windows.h must not define min/max macros
  target_link_libraries(hollow PRIVATE hollow_logic ${OpenCV_LIBS} shell32 user32 comctl32 comdlg32)

  # Ship models and config next to the exe.
  add_custom_command(TARGET hollow POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/models $<TARGET_FILE_DIR:hollow>/models
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:hollow>/config
  )
  if(MSVC)
    target_compile_options(hollow PRIVATE /W4 /O2)
  endif()
endif()
