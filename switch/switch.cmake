# Nintendo Switch: included by CMakeLists.txt before any target, with devkitPro's toolchain (switch/build.sh).
#
# The build runs tools on the host as it goes (file_to_c, dxc): file_to_c is the one switch/build.sh built for the host
# (MP_FILE_TO_C), imported under the name lib/rt64 and RecompFrontend run it by, and dxc is the Windows one lib/rt64
# carries (its CMakeLists.txt picks it by the host).
if (NOT MP_FILE_TO_C OR NOT EXISTS "${MP_FILE_TO_C}")
    message(FATAL_ERROR "MP_FILE_TO_C: the host's file_to_c (switch/build.sh builds it)")
endif()
add_executable(file_to_c IMPORTED GLOBAL)
set_target_properties(file_to_c PROPERTIES IMPORTED_LOCATION "${MP_FILE_TO_C}")

# devkitPro's portlibs: SDL2 (input and audio only: RT64 draws on the NWindow through NVK) and FreeType for RmlUi.
list(APPEND CMAKE_PREFIX_PATH "${DEVKITPRO}/portlibs/switch")
set(SDL2_INCLUDE_DIRS "${DEVKITPRO}/portlibs/switch/include/SDL2")
set(SDL2_LIBRARIES SDL2)
set(FREETYPE_INCLUDE_DIRS "${DEVKITPRO}/portlibs/switch/include/freetype2")

add_compile_options(-fexceptions -Wno-unused-parameter -Wno-unused-variable -Wno-missing-field-initializers)

# newlib hides POSIX functions (posix_memalign, strnlen, fileno, fdopen, putc_unlocked) without a feature macro, and
# Horizon has neither <dlfcn.h> nor <sys/mman.h>: switch/shim stands in for them (each file's header says what for).
add_compile_definitions(_GNU_SOURCE)
include_directories(BEFORE SYSTEM "${CMAKE_CURRENT_LIST_DIR}/shim")
# librecomp's RSP vector unit includes sse2neon on ARM, which only ultramodern puts on its include path.
include_directories("${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty/sse2neon")
include_directories("${SDL2_INCLUDE_DIRS}" "${DEVKITPRO}/portlibs/switch/include")
set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)  # the PCH paths CMake writes under MSYS (/c/...) are ones the Windows compiler cannot open
# implot formats dates with timegm, which newlib lacks: the UI shows no dates, so local time does.
add_compile_definitions(timegm=mktime)
