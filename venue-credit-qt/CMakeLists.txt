cmake_minimum_required(VERSION 3.19)
project(VenueCreditSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql Test)
qt_standard_project_setup()

add_library(venue_core INTERFACE)
target_include_directories(venue_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(venue_core INTERFACE Qt6::Core Qt6::Sql)

qt_add_executable(VenueCreditApp
    WIN32 MACOSX_BUNDLE
    src/main.cpp
    resources/resources.qrc
)
target_link_libraries(VenueCreditApp PRIVATE venue_core Qt6::Widgets)

enable_testing()
qt_add_executable(test_all tests/test_all.cpp)
target_link_libraries(test_all PRIVATE venue_core Qt6::Test)
add_test(NAME AllTests COMMAND test_all)
