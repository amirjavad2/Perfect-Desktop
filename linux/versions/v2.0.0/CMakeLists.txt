cmake_minimum_required(VERSION 3.20)
project(live_wallpaper_widgets VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGLWidgets Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)

add_executable(live_wallpaper_widgets
    src/main.cpp
    src/WallpaperWindow.cpp
    src/WallpaperWindow.hpp
    src/TerminalWidget.cpp
    src/TerminalWidget.hpp
    src/WidgetOverlay.cpp
    src/WidgetOverlay.hpp
    src/EffectRenderer.cpp
    src/EffectRenderer.hpp
    core/src/Config.cpp
    core/src/MediaScanner.cpp
    core/src/PtyProcess.cpp
    core/include/PtyProcess.hpp
    platform/linux_x11/X11Adapter.cpp
    platform/linux_evdev/EvdevInputMonitor.cpp
    platform/linux_evdev/EvdevInputMonitor.hpp
)

target_include_directories(live_wallpaper_widgets PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/core/include
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux_x11
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux_evdev
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(live_wallpaper_widgets PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::Network
    PkgConfig::MPV
    PkgConfig::X11
)
