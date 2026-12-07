cmake_minimum_required(VERSION 3.20)
project(hollow LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT WIN32)
  message(FATAL_ERROR "Hollow targets Windows only.")
endif()

find_package(OpenCV REQUIRED)
find_package(onnxruntime CONFIG QUIET)  # needed from stage 0 inference onward

add_executable(hollow
  src/main.cpp
  src/input/mouse.cpp
)

target_include_directories(hollow PRIVATE src ${OpenCV_INCLUDE_DIRS})
target_link_libraries(hollow PRIVATE ${OpenCV_LIBS})
if(onnxruntime_FOUND)
  target_link_libraries(hollow PRIVATE onnxruntime::onnxruntime)
endif()

if(MSVC)
  target_compile_options(hollow PRIVATE /W4 /O2)
endif()
