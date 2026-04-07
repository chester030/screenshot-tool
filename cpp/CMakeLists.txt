cmake_minimum_required(VERSION 3.20)
project(screenshot_tool_cpp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ─────────────────────────────────────────────────────
# Bibliotheek selectie
# ─────────────────────────────────────────────────────

# Probeer Qt6 eerst (moderner), fallback naar GTK
find_package(Qt6 COMPONENTS Core Gui Widgets QUIET)
if(Qt6_FOUND)
    message(STATUS "Using Qt6")
    set(USE_QT6 ON)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GTKMM gtkmm-4.0)
    if(GTKMM_FOUND)
        message(STATUS "Using GTK-- 4.0")
    else()
        pkg_check_modules(GTKMM gtkmm-3.0)
        if(GTKMM_FOUND)
            message(STATUS "Using GTK-- 3.0")
        else()
            message(FATAL_ERROR "Need Qt6 or GTK-- development headers")
        endif()
    endif()
endif()

# ─────────────────────────────────────────────────────
# Source files
# ─────────────────────────────────────────────────────
set(SOURCES
    main.cpp
    capture.cpp
    gallery.cpp
    app.cpp
    theme.cpp
)

set(HEADERS
    capture.hpp
    gallery.hpp
    app.hpp
    theme.hpp
)

# ─────────────────────────────────────────────────────
# Executable
# ─────────────────────────────────────────────────────
add_executable(screenshot_tool ${SOURCES} ${HEADERS})

# ─────────────────────────────────────────────────────
# Linken
# ─────────────────────────────────────────────────────
if(USE_QT6)
    target_link_libraries(screenshot_tool
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
    )
else()
    target_include_directories(screenshot_tool PRIVATE ${GTKMM_INCLUDE_DIRS})
    target_link_directories(screenshot_tool PRIVATE ${GTKMM_LIBRARY_DIRS})
    target_link_libraries(screenshot_tool ${GTKMM_LIBRARIES})
endif()

# GLib event loop nodig voor async subprocesses
pkg_check_modules(GLIB REQUIRED glib-2.0 gio-2.0)
target_include_directories(screenshot_tool PRIVATE ${GLIB_INCLUDE_DIRS})
target_link_libraries(screenshot_tool ${GLIB_LIBRARIES})

# ─────────────────────────────────────────────────────
# Compiler flags
# ─────────────────────────────────────────────────────
target_compile_options(screenshot_tool PRIVATE
    -Wall -Wextra -Wpedantic
    -Wshadow -Wformat=2
    -O2
)
