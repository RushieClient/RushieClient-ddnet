if(NOT CMAKE_CROSSCOMPILING)
  find_package(PkgConfig QUIET)
  pkg_check_modules(PC_CURL libcurl)
endif()

set(CURL_LIBRARY_NAMES curl)
if(CLIENT AND LIVEKIT AND TARGET_OS STREQUAL "linux")
  # The bundled Linux libcurl is a stub with unversioned symbols.
  set(CURL_LIBRARY_NAMES libcurl.so)
  foreach(VARIABLE CURL_LIBRARY CURL_INCLUDEDIR)
    is_bundled(CURL_CACHED_BUNDLED "${${VARIABLE}}")
    if(CURL_CACHED_BUNDLED)
      unset(${VARIABLE} CACHE)
      unset(${VARIABLE})
    endif()
  endforeach()
else()
  set_extra_dirs_lib(CURL curl)
endif()

find_library(CURL_LIBRARY
  NAMES ${CURL_LIBRARY_NAMES}
  HINTS ${HINTS_CURL_LIBDIR} ${PC_CURL_LIBDIR} ${PC_CURL_LIBRARY_DIRS}
  PATHS ${PATHS_CURL_LIBDIR}
  ${CROSSCOMPILING_NO_CMAKE_SYSTEM_PATH}
)
set_extra_dirs_include(CURL curl "${CURL_LIBRARY}")
find_path(CURL_INCLUDEDIR curl/curl.h
  HINTS ${HINTS_CURL_INCLUDEDIR} ${PC_CURL_INCLUDE_DIRS}
  PATHS ${PATHS_CURL_INCLUDEDIR}
  ${CROSSCOMPILING_NO_CMAKE_SYSTEM_PATH}
)

if(CLIENT AND LIVEKIT AND TARGET_OS STREQUAL "linux")
  if(NOT CURL_LIBRARY OR NOT CURL_INCLUDEDIR)
    message(FATAL_ERROR "Linux builds with LiveKit require libcurl with the OpenSSL ABI. Install libcurl4-openssl-dev on Debian/Ubuntu or configure with -DLIVEKIT=OFF.")
  endif()

  find_program(CMAKE_READELF NAMES readelf llvm-readelf)
  if(NOT CMAKE_READELF)
    message(FATAL_ERROR "readelf is required to check the libcurl ABI for LiveKit.")
  endif()
  execute_process(
    COMMAND "${CMAKE_READELF}" --dyn-syms --wide "${CURL_LIBRARY}"
    RESULT_VARIABLE CURL_READELF_RESULT
    OUTPUT_VARIABLE CURL_SYMBOLS
  )
  if(NOT CURL_READELF_RESULT STREQUAL "0" OR NOT CURL_SYMBOLS MATCHES "curl_easy_init@@CURL_OPENSSL_4([ \t\r\n]|$)")
    message(FATAL_ERROR "LiveKit requires CURL_OPENSSL_4, but it was not found in ${CURL_LIBRARY}. Install libcurl4-openssl-dev on Debian/Ubuntu and point CURL_LIBRARY and CURL_INCLUDEDIR at it, or configure with -DLIVEKIT=OFF.")
  endif()
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Curl DEFAULT_MSG CURL_LIBRARY CURL_INCLUDEDIR)

mark_as_advanced(CURL_LIBRARY CURL_INCLUDEDIR)

if(CURL_FOUND)
  is_bundled(CURL_BUNDLED "${CURL_LIBRARY}")
  set(CURL_LIBRARIES ${CURL_LIBRARY})
  set(CURL_INCLUDE_DIRS ${CURL_INCLUDEDIR})
  if (CURL_BUNDLED AND TARGET_OS STREQUAL "windows" AND TARGET_CPU_ARCHITECTURE STREQUAL "arm64")
    set(CURL_COPY_FILES
      "${EXTRA_CURL_LIBDIR}/libcurl-4.dll"
    )
  elseif(CURL_BUNDLED AND TARGET_OS STREQUAL "windows")
    set(CURL_COPY_FILES
      "${EXTRA_CURL_LIBDIR}/libcurl.dll"
      "${EXTRA_CURL_LIBDIR}/zlib1.dll"
    )
  else()
    set(CURL_COPY_FILES)
  endif()
endif()
