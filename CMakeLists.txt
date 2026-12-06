cmake_minimum_required(VERSION 3.21)
project(bigdoors LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB bigdoors_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM bigdoors_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(bigdoors_core STATIC ${bigdoors_sources})
target_include_directories(bigdoors_core PUBLIC src)
target_link_libraries(bigdoors_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2)
target_compile_options(bigdoors_core PUBLIC -Wall -Wextra)

add_executable(bigdoors src/main.cpp src/resources.qrc)
target_link_libraries(bigdoors PRIVATE bigdoors_core)

# The Windows build (bin/windows) is a windowed app, with no console behind
# it, and carries its icon, rendered from the SVG, as a resource.
if(WIN32)
  set_target_properties(bigdoors PROPERTIES WIN32_EXECUTABLE ON)
  if(BIGDOORS_ICON)
    file(WRITE ${CMAKE_BINARY_DIR}/bigdoors.rc "IDI_ICON1 ICON \"${BIGDOORS_ICON}\"\n")
    target_sources(bigdoors PRIVATE ${CMAKE_BINARY_DIR}/bigdoors.rc)
  endif()
endif()

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(bigdoors_tests tests/bigdoors_tests.cpp src/resources.qrc)
target_link_libraries(bigdoors_tests PRIVATE bigdoors_core Qt6::Test)
add_test(NAME bigdoors_tests COMMAND bigdoors_tests)
set_tests_properties(bigdoors_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS bigdoors RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/bigdoors.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/bigdoors.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/bigdoors)
