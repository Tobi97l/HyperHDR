cmake_minimum_required(VERSION 3.25)
project(monitor_identity_tests LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Monitor identity tests require Windows")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(monitor_identity_tests
    MonitorIdentityTest.cpp
    ../../sources/grabber/windows/DX/MonitorIdentity.cpp)
target_include_directories(monitor_identity_tests PRIVATE ../../include)
target_compile_definitions(monitor_identity_tests PRIVATE NOMINMAX)
target_link_libraries(monitor_identity_tests PRIVATE windowsapp user32 dxgi)

enable_testing()
add_test(NAME monitor_identity COMMAND monitor_identity_tests)
find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
    add_test(NAME monitor_selection_ui COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/MonitorSelectionTest.js")
endif()
