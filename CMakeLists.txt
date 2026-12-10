cmake_minimum_required(VERSION 3.10)
project(inputstream.sabr CXX)

# Kodi's AddonHelpers (through find_package(Kodi)) builds and packages the add-on. Kodi_DIR is the folder holding
# KodiConfig.cmake: /usr/lib/kodi/cmake on a Kodi install, or the one Kodi's cmake/addons build passes in.
find_package(Kodi REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# KODI_INCLUDE_DIR ends in .../kodi; the sources include <kodi/...>.
include_directories(${KODI_INCLUDE_DIR}/..)

set(SABR_SOURCES
  src/kodi/Addon.cpp
  src/kodi/InputStream.cpp
)

set(SABR_HEADERS
  src/kodi/InputStream.h
)

build_addon(inputstream.sabr SABR DEPLIBS)
