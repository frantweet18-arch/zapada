cmake_minimum_required(VERSION 3.22)

# ------------------------------------------------------------------------------
# Zapada: un DAW simple para tocar enseguida.
#
# En macOS apuntamos a Catalina (10.15) y solo Intel (x86_64): es lo que corre
# en el hackintosh. Hay que fijarlo ANTES de project().
# ------------------------------------------------------------------------------
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "macOS mínimo" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64" CACHE STRING "Arquitecturas de macOS" FORCE)
    endif()
endif()

project(Zapada VERSION 0.1.0 LANGUAGES C CXX)

# Runtime estático de MSVC en todas las dependencias (igual que los demos de Tracktion).
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set_property(GLOBAL PROPERTY USE_FOLDERS YES)

option(ZAPADA_BUILD_TESTS "Compilar los tests" ON)

include(cmake/Dependencies.cmake)

# ------------------------------------------------------------------------------
# Biblioteca interna con todo lo que no es la ventana (se comparte con los tests)
# ------------------------------------------------------------------------------
add_library(zapada_core STATIC)

target_sources(zapada_core PRIVATE
    src/engine/AudioSetup.cpp
    src/engine/AudioSetup.h
    src/engine/KeyboardRegistry.cpp
    src/engine/KeyboardRegistry.h
    src/engine/KeyboardManager.cpp
    src/engine/KeyboardManager.h
    src/engine/BuiltInInstruments.cpp
    src/engine/BuiltInInstruments.h
    src/engine/Diagnostics.cpp
    src/engine/Diagnostics.h
    src/plugins/SfizzPlugin.cpp
    src/plugins/SfizzPlugin.h)

target_include_directories(zapada_core PUBLIC src)
target_compile_features(zapada_core PUBLIC cxx_std_20)
set_target_properties(zapada_core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

target_compile_definitions(zapada_core PUBLIC
    JUCE_PLUGINHOST_AU=1
    JUCE_PLUGINHOST_VST3=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    ZAPADA_VERSION="${PROJECT_VERSION}")

target_link_libraries(zapada_core
    PUBLIC
        tracktion::tracktion_core
        tracktion::tracktion_engine
        tracktion::tracktion_graph
        juce::juce_audio_devices
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_gui_extra
        sfizz::sfizz
    PRIVATE
        juce::juce_recommended_config_flags)

# ------------------------------------------------------------------------------
# La app
# ------------------------------------------------------------------------------
juce_add_gui_app(Zapada
    PRODUCT_NAME "Zapada"
    COMPANY_NAME "Zapada"
    BUNDLE_ID "ar.zapada.app"
    VERSION ${PROJECT_VERSION}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Zapada usa la entrada de audio para grabar micrófono y guitarra."
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE
    PLUGINHOST_AU TRUE
    HARDENED_RUNTIME_ENABLED FALSE)

target_sources(Zapada PRIVATE
    src/Main.cpp
    src/ui/ZapadaLookAndFeel.h
    src/ui/MainComponent.cpp
    src/ui/MainComponent.h
    src/ui/KeyboardCard.cpp
    src/ui/KeyboardCard.h)

target_compile_features(Zapada PRIVATE cxx_std_20)
set_target_properties(Zapada PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

target_link_libraries(Zapada PRIVATE
    zapada_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

# ------------------------------------------------------------------------------
# Tests (consola, sin ventana)
# ------------------------------------------------------------------------------
if(ZAPADA_BUILD_TESTS)
    juce_add_console_app(ZapadaTests PRODUCT_NAME "ZapadaTests")
    target_sources(ZapadaTests PRIVATE tests/TestsMain.cpp)
    target_compile_features(ZapadaTests PRIVATE cxx_std_20)
    set_target_properties(ZapadaTests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
    target_link_libraries(ZapadaTests PRIVATE zapada_core juce::juce_recommended_config_flags)
    enable_testing()
    add_test(NAME ZapadaTests COMMAND ZapadaTests)
endif()
