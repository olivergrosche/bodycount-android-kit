# bodycount - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(bodycount LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.16.1 REQUIRED CONFIG)
endif ()
rexglue_project(bodycount OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(BODYCOUNT_HOST_SOURCES src/bodycount_hooks.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(bodycount_common OBJECT ${BODYCOUNT_HOST_SOURCES})
rexglue_setup_host_library(bodycount_common)

if (ANDROID)
  add_library(bodycount SHARED src/main.cpp
    src/timing/audio_commands.cpp src/timing/frame_rate.cpp src/timing/landing_step.cpp
    src/timing/particle_step.cpp src/timing/step_fixes.cpp)
  target_link_libraries(bodycount PRIVATE log)
elseif (WIN32)
  add_executable(bodycount WIN32 src/main.cpp)
else ()
  add_executable(bodycount src/main.cpp)
endif ()

rexglue_setup_target(bodycount)
target_link_libraries(bodycount PRIVATE bodycount_common)

if (ANDROID)
  file(GLOB_RECURSE REXGLUE_ANDROID_JAVA CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/java/*.java")
  set(REXGLUE_ANDROID_ACTIVITY io.super7.touchpad.TouchPadActivity)
  set(REXGLUE_ANDROID_RES "${CMAKE_CURRENT_SOURCE_DIR}/android/res")
  set(REXGLUE_ANDROID_ICON "@mipmap/icon")
  # Raise both for every new version.
  set(REXGLUE_ANDROID_VERSION_CODE 1)
  set(REXGLUE_ANDROID_VERSION_NAME 1.0.0)
  rexglue_add_android_apk(
    bodycount_android
    TARGET bodycount
    PACKAGE io.super7.bodycount
    LABEL "Bodycount"
  )
endif ()
