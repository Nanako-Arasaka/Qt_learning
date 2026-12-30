cmake_minimum_required(VERSION 3.19)
project(VenueCreditSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql Test)
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

set(CORE_SOURCES
    src/core/Resource.h
    src/core/Reservation.h
    src/core/CreditLedger.h
    src/core/IntervalTree.h
    src/core/IntervalTree.cpp
    src/core/TimeoutQueue.h
    src/core/TimeoutQueue.cpp
    src/core/PenaltyStrategy.h
    src/core/ValidationChain.h
)

add_library(venue_core STATIC ${CORE_SOURCES})
target_include_directories(venue_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(venue_core PUBLIC Qt6::Core Qt6::Sql)

set(UI_SOURCES
    src/ui/UiMotion.hpp
    src/ui/RollingNumberWidget.hpp
    src/ui/SeatTileButton.hpp
    src/ui/SlotTileButton.hpp
    src/ui/MainWindow.hpp
    src/ui/MainWindow.cpp
    src/ui/SeatMapWidget.hpp
    src/ui/SeatMapWidget.cpp
    src/ui/CreditPanel.hpp
    src/ui/CreditPanel.cpp
)

qt_add_executable(VenueCreditApp
    WIN32 MACOSX_BUNDLE
    src/main.cpp
    ${UI_SOURCES}
    resources/resources.qrc
)
target_link_libraries(VenueCreditApp PRIVATE venue_core Qt6::Widgets)

enable_testing()
qt_add_executable(test_all
    tests/test_all.cpp
    ${UI_SOURCES}
    resources/resources.qrc
)
target_link_libraries(test_all PRIVATE venue_core Qt6::Widgets Qt6::Test)
add_test(NAME AllTests COMMAND test_all)
