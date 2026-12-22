cmake_minimum_required(VERSION 3.16)
project(nwipe_grid_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# For the monitors database
find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql)

# Poppler-Qt6 (works on both Linux and Windows/vcpkg)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(POPPLER_QT6 IMPORTED_TARGET poppler-qt6)
endif()

if(NOT POPPLER_QT6_FOUND)
    # Fallback for Windows (vcpkg / CMake config)
    find_package(Poppler REQUIRED COMPONENTS Qt6)
endif()

add_executable(nwipe_grid_cpp
    main.cpp
    ServerModel.h
    ServerModel.cpp
    ConfigManager.h
    ConfigManager.cpp
    ServerPollWorker.h
    ServerPollWorker.cpp
    StatusTooltipPopup.h
    StatusTooltipPopup.cpp
    ServerCell.h
    ServerCell.cpp
    PreferencesDialog.h
    PreferencesDialog.cpp
    ManageServersDialog.h
    ManageServersDialog.cpp
    MonitorWindow.h
    MonitorWindow.cpp
    HelpDialog.h
    HelpDialog.cpp
    DatabaseManager.h
    DatabaseManager.cpp
    HistoryDialog.h
    HistoryDialog.cpp
    resources.qrc
)

target_link_libraries(nwipe_grid_cpp PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql)

if(TARGET PkgConfig::POPPLER_QT6)
    target_link_libraries(nwipe_grid_cpp PRIVATE PkgConfig::POPPLER_QT6)
else()
    target_link_libraries(nwipe_grid_cpp PRIVATE Poppler::Qt6)
endif()
