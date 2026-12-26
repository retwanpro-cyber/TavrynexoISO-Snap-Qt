cmake_minimum_required(VERSION 3.16)
project(TavrynexoISO VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(APP_ID io.github.radwanalmsora.TavrynexoISO)

# portable ISO engine (no Qt dependency)
add_library(tvxcore STATIC src/iso_core.cpp)
target_include_directories(tvxcore PUBLIC src)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tvxcore PRIVATE -Wall -Wextra)
endif()

add_executable(tavrynexo-iso
  src/main.cpp
  src/mainwindow.cpp
  src/mainwindow.h
  res/resources.qrc)
target_link_libraries(tavrynexo-iso PRIVATE Qt6::Widgets tvxcore)
target_include_directories(tavrynexo-iso PRIVATE src)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tavrynexo-iso PRIVATE -Wall -Wextra)
endif()

# engine round-trip test:  ctest --test-dir build
option(TVX_BUILD_TESTS "Build the engine round-trip test" ON)
if(TVX_BUILD_TESTS)
  enable_testing()
  add_executable(core_test tests/test_core.cpp)
  target_link_libraries(core_test PRIVATE tvxcore)
  add_test(NAME core_roundtrip COMMAND core_test)
endif()

include(GNUInstallDirs)
install(TARGETS tavrynexo-iso RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/${APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
option(TVX_INSTALL_METAINFO "Install the AppStream metainfo file" ON)
if(TVX_INSTALL_METAINFO)
  install(FILES data/${APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
endif()
install(FILES man/tavrynexo-iso.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES data/icons/${APP_ID}.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/icons/${APP_ID}-128.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps RENAME ${APP_ID}.png)
install(FILES data/icons/${APP_ID}-256.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps RENAME ${APP_ID}.png)
