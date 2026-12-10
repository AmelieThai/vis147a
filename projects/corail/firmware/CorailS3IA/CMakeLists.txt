cmake_minimum_required(VERSION 3.16)
option(CORAIL_FRAME_DIAGNOSTIC "Dump camera BE/LE thumbnails once at boot" OFF)

# Sources et modèles officiels ESP-DL v3.3.14 conservés dans ce projet.
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/third_party/esp-dl/esp-dl")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(CorailS3IA VERSION 3.0.2)
