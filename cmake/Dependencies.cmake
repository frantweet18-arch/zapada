# Dependencias fijadas por commit y verificadas por SHA-256.
include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

# JUCE 9.0.5 (el commit exacto que usa Tracktion Engine 3.5)
FetchContent_Declare(juce
    URL https://github.com/juce-framework/JUCE/archive/7ff644f65d7daa1428c34b9738ebb5c449dc9172.tar.gz
    URL_HASH SHA256=019212d788fcf7cd0a89721face344f5f0cd43e62e6bccd7bbf6096a4c12c73c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR __no_auto_add__)

# Tracktion Engine 3.5.0
FetchContent_Declare(tracktion
    URL https://github.com/Tracktion/tracktion_engine/archive/691df2a80294ac331a3e09c0a4b6db1d53ef8d72.tar.gz
    URL_HASH SHA256=44d5af77b7a1f432d7e8997b3d47399ccd8a3b6cbd2c2ba669d3671093cfe2d0
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR __no_auto_add__)

# sfizz 1.2.3 (BSD-2). El tarball de release ya trae sus dependencias.
FetchContent_Declare(sfizz
    URL https://github.com/sfztools/sfizz/releases/download/1.2.3/sfizz-1.2.3.tar.gz
    URL_HASH SHA256=a9339eac7620d7f0f6b44bdfe860680fab73e66efad4b5f15b21198dd9436822
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR __no_auto_add__)

FetchContent_MakeAvailable(juce tracktion sfizz)

# --- JUCE ---------------------------------------------------------------------
add_subdirectory(${juce_SOURCE_DIR} ${juce_BINARY_DIR} EXCLUDE_FROM_ALL)

# --- Tracktion Engine (solo los módulos, sin ejemplos) --------------------------
add_subdirectory(${tracktion_SOURCE_DIR}/modules ${tracktion_BINARY_DIR}/modules)

# --- sfizz (solo la librería estática) -----------------------------------------
set(SFIZZ_JACK OFF CACHE BOOL "" FORCE)
set(SFIZZ_RENDER OFF CACHE BOOL "" FORCE)
set(SFIZZ_SHARED OFF CACHE BOOL "" FORCE)
set(SFIZZ_TESTS OFF CACHE BOOL "" FORCE)
set(SFIZZ_DEMOS OFF CACHE BOOL "" FORCE)
set(SFIZZ_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(SFIZZ_DEVTOOLS OFF CACHE BOOL "" FORCE)
set(SFIZZ_USE_SNDFILE OFF CACHE BOOL "" FORCE)
set(SFIZZ_GIT_SUBMODULE_CHECK OFF CACHE BOOL "" FORCE)
set(ENABLE_LTO OFF CACHE BOOL "" FORCE)
set(CMAKE_CXX_STANDARD 17 CACHE STRING "" FORCE)
# Parche para clang moderno (Xcode 16): atomic_queue.h de sfizz 1.2.3 usa
# "Base::template f(...)" sin lista de argumentos de plantilla, y clang 17+ lo rechaza.
set(_aq "${sfizz_SOURCE_DIR}/external/atomic_queue/include/atomic_queue/atomic_queue.h")
if(EXISTS "${_aq}")
    file(READ "${_aq}" _aq_text)
    string(REPLACE "Base::template do_pop_any(" "Base::do_pop_any(" _aq_text "${_aq_text}")
    string(REPLACE "Base::template do_push_any(" "Base::do_push_any(" _aq_text "${_aq_text}")
    file(WRITE "${_aq}" "${_aq_text}")
endif()

add_subdirectory(${sfizz_SOURCE_DIR} ${sfizz_BINARY_DIR} EXCLUDE_FROM_ALL)
# Zapada y sus dependencias van en C++20; sfizz se compila en 17.
unset(CMAKE_CXX_STANDARD CACHE)
