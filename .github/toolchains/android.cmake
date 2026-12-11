# Builds for Android with the NDK. Kodi's cmake/addons passes only the toolchain file on to the add-on's
# own build, so the ABI and API level come from the environment: ANDROID_NDK_HOME (or
# ANDROID_NDK_LATEST_HOME, as on GitHub's runners), ANDROID_ABI and ANDROID_PLATFORM.
if(DEFINED ENV{ANDROID_ABI})
  set(ANDROID_ABI $ENV{ANDROID_ABI})
  # Kodi names the platform from CPU: arm64-v8a, armeabi-v7a, x86_64, or i686 for the x86 ABI.
  if($ENV{ANDROID_ABI} STREQUAL x86)
    set(CPU i686)
  else()
    set(CPU $ENV{ANDROID_ABI})
  endif()
endif()
if(DEFINED ENV{ANDROID_PLATFORM})
  set(ANDROID_PLATFORM $ENV{ANDROID_PLATFORM})
endif()
set(ANDROID_STL c++_shared)

if(DEFINED ENV{ANDROID_NDK_HOME})
  set(_ndk $ENV{ANDROID_NDK_HOME})
else()
  set(_ndk $ENV{ANDROID_NDK_LATEST_HOME})
endif()
include(${_ndk}/build/cmake/android.toolchain.cmake)
# The NDK looks for packages only in its sysroot, and Kodi's dev kit (KodiConfig.cmake) is outside it:
# name its folder, which cmake/addons passes on as ADDON_DEPENDS_PATH.
if(ADDON_DEPENDS_PATH)
  set(Kodi_DIR ${ADDON_DEPENDS_PATH}/lib/kodi)
endif()
