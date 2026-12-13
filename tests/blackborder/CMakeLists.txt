cmake_minimum_required(VERSION 3.25)
project(letterbox_tests LANGUAGES CXX)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core)
add_executable(letterbox_tests
    LetterboxTest.cpp
    ../../sources/blackborder/BlackBorderDetector.cpp
    ../../sources/image/Image.cpp
    ../../sources/image/ImageData.cpp
    ../../sources/image/MemoryBuffer.cpp
    ../../sources/image/VideoMemoryManager.cpp)
target_compile_features(letterbox_tests PRIVATE cxx_std_20)
target_include_directories(letterbox_tests PRIVATE ../../include)
target_link_libraries(letterbox_tests PRIVATE Qt${QT_VERSION_MAJOR}::Core)

enable_testing()
add_test(NAME letterbox COMMAND letterbox_tests)
