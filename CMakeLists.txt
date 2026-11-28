cmake_minimum_required(VERSION 3.21)
project(keel VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Svg Concurrent Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBUDEV REQUIRED IMPORTED_TARGET libudev)
pkg_check_modules(LIBSYSTEMD REQUIRED IMPORTED_TARGET libsystemd)

file(GLOB_RECURSE keel_sources CONFIGURE_DEPENDS
  src/*.cpp
  src/*.h
)
list(REMOVE_ITEM keel_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(keel_core STATIC ${keel_sources})
target_include_directories(keel_core PUBLIC src)
target_compile_definitions(keel_core PUBLIC KEEL_VERSION="${PROJECT_VERSION}")
target_link_libraries(keel_core PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Network
  Qt6::Qml
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::DBus
  Qt6::Svg
  Qt6::Concurrent
  PkgConfig::LIBUDEV
  PkgConfig::LIBSYSTEMD
)
target_compile_options(keel_core PUBLIC -Wall -Wextra -Wno-unused-parameter)

add_executable(keel src/main.cpp src/resources.qrc)
target_link_libraries(keel PRIVATE keel_core)

enable_testing()
add_executable(keel_tests tests/keel_tests.cpp src/resources.qrc)
target_link_libraries(keel_tests PRIVATE keel_core Qt6::Test)
add_test(NAME keel_tests COMMAND keel_tests)
set_tests_properties(keel_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1")

include(GNUInstallDirs)
option(KEEL_INSTALL_PLUGIN_ASSETS "Install Omarchy Shell bar plugin files under share/keel/plugin" ON)
install(TARGETS keel RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/keel.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/keel.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/keel)
if(KEEL_INSTALL_PLUGIN_ASSETS)
  install(DIRECTORY plugin/ DESTINATION ${CMAKE_INSTALL_DATADIR}/keel/plugin)
endif()
