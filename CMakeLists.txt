cmake_minimum_required(VERSION 3.22)

# ------------------------------------------------------------------------------
# Zapada: un DAW simple para tocar enseguida.
#
# En macOS apuntamos a Catalina (10.15) y solo Intel (x86_64): es lo que corre
# en el hackintosh. Hay que fijarlo ANTES de project().
# ------------------------------------------------------------------------------
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "macOS mÃ­nimo" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64" CACHE STRING "Arquitecturas de macOS" FORCE)
    endif()
endif()

project(Zapada VERSION 0.4.0 LANGUAGES C CXX)

# Runtime estÃ¡tico de MSVC en todas las dependencias (igual que los demos de Tracktion).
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
    src/engine/GmCatalog.h
    src/engine/TrackKinds.h
    src/engine/Effects.cpp
    src/engine/Effects.h
    src/engine/MidiCapture.cpp
    src/engine/MidiCapture.h
    src/engine/AudioLoopRecorder.cpp
    src/engine/AudioLoopRecorder.h
    src/engine/LoopController.cpp
    src/engine/LoopController.h
    src/engine/ZapadaEngine.h
    src/engine/Session.cpp
    src/engine/Session.h
    src/plugins/LiveSynthPlugin.cpp
    src/plugins/LiveSynthPlugin.h
    src/plugins/SfizzPlugin.cpp
    src/plugins/SfizzPlugin.h
    src/plugins/Sf2Plugin.cpp
    src/plugins/Sf2Plugin.h
    src/plugins/Dx7Engine.cpp
    src/plugins/Dx7Engine.h
    src/plugins/Dx7Plugin.cpp
    src/plugins/Dx7Plugin.h
    src/plugins/LimiterPlugin.cpp
    src/plugins/CustomEffects.cpp
    src/plugins/CustomEffects.h
    src/plugins/LimiterPlugin.h
    src/ui/ArrangeView.cpp
    src/ui/AutomationLane.cpp
    src/ui/EffectsView.cpp
    src/ui/EffectsView.h
    src/ui/ArrangeView.h
    src/ui/KeyboardCard.cpp
    src/ui/KeyboardCard.h
    src/ui/InstrumentPicker.cpp
    src/ui/InstrumentPicker.h
    src/ui/LoopView.cpp
    src/ui/LoopView.h
    src/ui/MainComponent.cpp
    src/ui/MainComponent.h
    src/ui/MixerView.cpp
    src/ui/MixerView.h
    src/ui/PianoRoll.cpp
    src/ui/PianoRoll.h
    src/ui/ProView.cpp
    src/ui/ProView.h
    src/ui/SettingsDialog.cpp
    src/ui/SettingsDialog.h
    src/ui/TransportBar.cpp
    src/ui/TransportBar.h
    src/ui/Widgets.h
    src/ui/ZapadaLookAndFeel.h)

target_include_directories(zapada_core PUBLIC src third_party)
target_compile_features(zapada_core PUBLIC cxx_std_20)
# los textos del cÃ³digo van en UTF-8 (tildes, Ã±, Â¿...)
target_compile_options(zapada_core PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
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

# Motor del DX7: el de Dexed (msfa de Google, Apache 2.0; "Mark I" de Pascal Gauthier, GPLv3)
add_library(zapada_dexed STATIC
    third_party/dexed/EngineMkI.cpp
    third_party/dexed/msfa/dx7note.cc
    third_party/dexed/msfa/env.cc
    third_party/dexed/msfa/exp2.cc
    third_party/dexed/msfa/fm_core.cc
    third_party/dexed/msfa/fm_op_kernel.cc
    third_party/dexed/msfa/freqlut.cc
    third_party/dexed/msfa/lfo.cc
    third_party/dexed/msfa/pitchenv.cc
    third_party/dexed/msfa/sin.cc)
target_include_directories(zapada_dexed PUBLIC third_party/dexed)
target_compile_definitions(zapada_dexed PRIVATE _USE_MATH_DEFINES)
set_target_properties(zapada_dexed PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(zapada_dexed PRIVATE /W0 /wd4244 /wd4267)
else()
    target_compile_options(zapada_dexed PRIVATE -w)
endif()

# Tipografía propia (Inter, licencia OFL): la interfaz se ve igual en Mac y en Windows
juce_add_binary_data(zapada_fonts
    NAMESPACE ZapadaFonts
    SOURCES resources/fonts/Inter-Regular.ttf resources/fonts/Inter-Bold.ttf)
set_target_properties(zapada_fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(zapada_core
    PUBLIC
        zapada_fonts
        zapada_dexed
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
# Banco de instrumentos General MIDI (GeneralUser GS, licencia libre; ver
# resources/GeneralUser-GS-LICENSE.txt). Se baja una vez, verificado por SHA-256.
# ------------------------------------------------------------------------------
set(ZAPADA_SF2 "${CMAKE_BINARY_DIR}/GeneralUser-GS.sf2")
if(NOT EXISTS "${ZAPADA_SF2}")
    if(EXISTS "${CMAKE_SOURCE_DIR}/resources/dl/GeneralUser-GS.sf2")
        file(COPY "${CMAKE_SOURCE_DIR}/resources/dl/GeneralUser-GS.sf2" DESTINATION "${CMAKE_BINARY_DIR}")
    else()
        file(DOWNLOAD
            "https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d5e5efaef08d02be50dcda8d552478fa60/GeneralUser-GS.sf2"
            "${ZAPADA_SF2}"
            EXPECTED_HASH SHA256=9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe
            SHOW_PROGRESS TLS_VERIFY ON)
    endif()
endif()
set(ZAPADA_SF2_LICENSE "${CMAKE_SOURCE_DIR}/resources/GeneralUser-GS-LICENSE.txt")
target_compile_definitions(zapada_core PUBLIC ZAPADA_SF2_PATH="${ZAPADA_SF2}")

# ------------------------------------------------------------------------------
# Paquete de sonidos: pianos sampleados (Salamander Grand = Yamaha C5, CC-BY 3.0;
# Upright KW, CC0) y los cartuchos de fÃ¡brica del DX7. EstÃ¡ en los Releases del
# repo (tag "sonidos-1"); ver resources/LICENCIAS-sonidos.txt.
# Todo lo que va dentro de la app se junta en ${ZAPADA_CONTENT}.
# ------------------------------------------------------------------------------
set(ZAPADA_CONTENT "${CMAKE_BINARY_DIR}/content")
set(ZAPADA_SOUNDS_ZIP "${CMAKE_BINARY_DIR}/zapada-sonidos-1.zip")
set(ZAPADA_SOUNDS_SHA256 "fa377f442463649d480b2f1721208a07cd90ff867f79133e3322421b700d1a24")

if(NOT EXISTS "${ZAPADA_CONTENT}/dx7/rom1a.syx")
    if(EXISTS "${CMAKE_SOURCE_DIR}/resources/dl/zapada-sonidos-1.zip")
        file(COPY "${CMAKE_SOURCE_DIR}/resources/dl/zapada-sonidos-1.zip" DESTINATION "${CMAKE_BINARY_DIR}")
    elseif(NOT EXISTS "${ZAPADA_SOUNDS_ZIP}")
        file(DOWNLOAD
            "https://github.com/frantweet18-arch/zapada/releases/download/sonidos-1/zapada-sonidos-1.zip"
            "${ZAPADA_SOUNDS_ZIP}"
            EXPECTED_HASH SHA256=${ZAPADA_SOUNDS_SHA256}
            SHOW_PROGRESS TLS_VERIFY ON)
    endif()
    file(SHA256 "${ZAPADA_SOUNDS_ZIP}" _sounds_hash)
    if(NOT _sounds_hash STREQUAL ZAPADA_SOUNDS_SHA256)
        message(FATAL_ERROR "El paquete de sonidos no coincide (SHA-256 ${_sounds_hash})")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${ZAPADA_SOUNDS_ZIP}" DESTINATION "${ZAPADA_CONTENT}")
endif()

file(COPY "${ZAPADA_SF2}" "${ZAPADA_SF2_LICENSE}" DESTINATION "${ZAPADA_CONTENT}")
file(WRITE "${ZAPADA_CONTENT}/zapada-content.txt" "Sonidos de Zapada ${PROJECT_VERSION}\n")
target_compile_definitions(zapada_core PUBLIC ZAPADA_RESOURCES_DIR="${ZAPADA_CONTENT}")

# ------------------------------------------------------------------------------
# La app
# ------------------------------------------------------------------------------
juce_add_gui_app(Zapada
    PRODUCT_NAME "Zapada"
    COMPANY_NAME "Zapada"
    BUNDLE_ID "ar.zapada.app"
    VERSION ${PROJECT_VERSION}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Zapada usa la entrada de audio para grabar micrÃ³fono y guitarra."
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE
    PLUGINHOST_AU TRUE
    HARDENED_RUNTIME_ENABLED FALSE)

target_sources(Zapada PRIVATE
    src/Main.cpp)

# Los sonidos van dentro de la app: Contents/Resources en macOS, carpeta "resources" al lado del exe en Windows.
if(APPLE)
    add_custom_command(TARGET Zapada POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${ZAPADA_CONTENT}" "$<TARGET_BUNDLE_CONTENT_DIR:Zapada>/Resources")
else()
    add_custom_command(TARGET Zapada POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${ZAPADA_CONTENT}" "$<TARGET_FILE_DIR:Zapada>/resources")
endif()

target_compile_features(Zapada PRIVATE cxx_std_20)
set_target_properties(Zapada PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

target_link_libraries(Zapada PRIVATE
    zapada_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

# ------------------------------------------------------------------------------
# Capturas de pantalla de la interfaz con datos de ejemplo (para revisar el diseÃ±o)
# ------------------------------------------------------------------------------
juce_add_console_app(ZapadaUiShots PRODUCT_NAME "ZapadaUiShots")
target_sources(ZapadaUiShots PRIVATE tests/UiShots.cpp)
target_compile_features(ZapadaUiShots PRIVATE cxx_std_20)
set_target_properties(ZapadaUiShots PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON EXCLUDE_FROM_ALL ON)
target_link_libraries(ZapadaUiShots PRIVATE zapada_core juce::juce_recommended_config_flags)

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
