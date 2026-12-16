cmake_minimum_required(VERSION 3.20)
project(quasar-video VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Quick
    QuickControls2
    OpenGL
    Concurrent
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

add_executable(quasar-video
    src/main.cpp
    src/MpvItem.h
    src/MpvItem.cpp
    src/LibraryManager.h
    src/LibraryManager.cpp
    src/ThemeManager.h
    src/ThemeManager.cpp
    src/AppHelper.h
    src/AppHelper.cpp
    src/ThumbnailProvider.h
    src/ThumbnailProvider.cpp
    qml.qrc
)

target_link_libraries(quasar-video PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::OpenGL
    Qt6::Concurrent
    PkgConfig::MPV
)

include(GNUInstallDirs)
install(TARGETS quasar-video RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/icons/org.quasar.Video.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES resources/org.quasar.Video.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
