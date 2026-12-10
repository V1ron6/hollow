cmake_minimum_required(VERSION 3.20)
project(hollow LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform-independent logic tests (build and run anywhere).
enable_testing()
add_executable(hollow_tests tests/test_cursor.cpp)
target_include_directories(hollow_tests PRIVATE src)
add_test(NAME cursor COMMAND hollow_tests)

add_executable(hollow_tests_gesture tests/test_gesture.cpp)
target_include_directories(hollow_tests_gesture PRIVATE src)
add_test(NAME gesture COMMAND hollow_tests_gesture)

# The app itself is Windows only.
if(WIN32)
  find_package(OpenCV REQUIRED COMPONENTS core imgproc videoio highgui dnn)

  add_executable(hollow
    src/main.cpp
    src/vision/hand_tracker.cpp
    src/input/mouse.cpp
    src/input/system.cpp
  )
  target_include_directories(hollow PRIVATE src ${OpenCV_INCLUDE_DIRS})
  target_link_libraries(hollow PRIVATE ${OpenCV_LIBS})

  # Ship models and config next to the exe.
  add_custom_command(TARGET hollow POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/models $<TARGET_FILE_DIR:hollow>/models
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:hollow>/config
  )
endif()

if(MSVC)
  target_compile_options(hollow_tests PRIVATE /W4)
  target_compile_options(hollow_tests_gesture PRIVATE /W4)
  if(TARGET hollow)
    target_compile_options(hollow PRIVATE /W4 /O2)
  endif()
endif()
