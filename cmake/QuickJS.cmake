# QuickJS-ng, the JavaScript engine that runs YouTube's player code (see src/js). No platform packages it,
# so its release amalgamation (one C file) is built in as a static library on every platform.
#
# The release archive is downloaded at configure time, checked against its SHA-256. For an offline build,
# point QUICKJS_SOURCE_DIR at a folder holding the unpacked quickjs-amalgam.c and quickjs.h.

set(QUICKJS_VERSION 0.18.0)
set(QUICKJS_URL https://github.com/quickjs-ng/quickjs/releases/download/v${QUICKJS_VERSION}/quickjs-amalgam.zip)
set(QUICKJS_SHA256 6c05066a6b62b483e2ba0f83d7a16688c6958182b214bfd693529434cef84a9e)
set(QUICKJS_SOURCE_DIR "" CACHE PATH "Folder with QuickJS-ng's quickjs-amalgam.c and quickjs.h (downloaded when empty)")

if(NOT QUICKJS_SOURCE_DIR)
  include(FetchContent)
  FetchContent_Declare(quickjs URL ${QUICKJS_URL} URL_HASH SHA256=${QUICKJS_SHA256})
  FetchContent_GetProperties(quickjs)
  if(NOT quickjs_POPULATED)
    FetchContent_Populate(quickjs)
  endif()
  set(QUICKJS_SOURCE_DIR ${quickjs_SOURCE_DIR})
endif()

enable_language(C)
add_library(quickjs STATIC ${QUICKJS_SOURCE_DIR}/quickjs-amalgam.c)
target_include_directories(quickjs SYSTEM PUBLIC ${QUICKJS_SOURCE_DIR})
set_target_properties(quickjs PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS ON
  C_VISIBILITY_PRESET hidden
  POSITION_INDEPENDENT_CODE ON
)
# The definitions and flags quickjs-ng's own build uses.
target_compile_definitions(quickjs PRIVATE QUICKJS_NG_BUILD _GNU_SOURCE)
if(WIN32)
  target_compile_definitions(quickjs PRIVATE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0601)
endif()
if(MSVC)
  target_compile_options(quickjs PRIVATE /experimental:c11atomics /w)
else()
  target_compile_options(quickjs PRIVATE -funsigned-char -w)
  target_link_libraries(quickjs PUBLIC m)
endif()
find_package(Threads REQUIRED)
target_link_libraries(quickjs PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
