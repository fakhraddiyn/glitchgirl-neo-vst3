cmake_minimum_required(VERSION 3.22)

project(GlitchGirlNEO VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")
endif()

add_subdirectory(JUCE)

juce_add_plugin(GlitchGirlNEO
    COMPANY_NAME            "Darkware"
    PLUGIN_MANUFACTURER_CODE Dkwr
    PLUGIN_CODE             Ggn2
    FORMATS                 VST3 AU Standalone
    PRODUCT_NAME            "GlitchGirl NEO"
    DESCRIPTION             "Glitch / stutter / delay destruction unit"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         "Fx" "Distortion" "Delay"
    AU_MAIN_TYPE            kAudioUnitType_Effect
    BUNDLE_ID               net.jackdark.darkware.glitchgirlneo)

juce_generate_juce_header(GlitchGirlNEO)

target_sources(GlitchGirlNEO PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(GlitchGirlNEO PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

# ---------------------------------------------------------------------------
# Optional panel artwork.
# Drop a PNG at Resources/panel.png (432x532 recommended) and it is compiled in
# as the plugin background. With no file present the plugin draws its own panel.
# ---------------------------------------------------------------------------
# Original 2005 artwork and widget filmstrips, recovered from the .dat,
# plus the optional hand-animated torso breathing cycles.
set(GG_ART_SOURCES
    Resources/base.png           # panel artwork (bare)
    Resources/suit.png           # bodysuit overlay - hidden by the easter egg
    Resources/mouth.png          # audio-reactive mouth
    Resources/knob_big.png       # 46x50, 36 frames - the 0..100 bypass knob
    Resources/knob_green.png     # 40x40, 39 frames - green-pointer knobs
    Resources/knob_grey.png      # 34x32, 37 frames - glitch level knobs
    Resources/led_red.png        # 30x21 x2 - red LED buttons
    Resources/led_green.png      # 20x20 x2 - green indicator
    Resources/fader.png          # chrome rail + thumb
    Resources/lcd.png            # black LCD plate - preset readout
    Resources/arrow_l.png        # 22x22 x2 - preset step back
    Resources/arrow_r.png        # 22x22 x2 - preset step forward
    Resources/btn_green.png      # 20x20 x2 - green square toggle (SYNC)
    Resources/rocker.png)        # 18x20 x3 - rocker switch (FREEZE)

foreach(strip torso_strip torso_strip_bare)
    string(TOUPPER ${strip} STRIP_UC)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/${strip}.png")
        list(APPEND GG_ART_SOURCES Resources/${strip}.png)
        set(GG_HAS_${STRIP_UC} 1)
        message(STATUS "GlitchGirl: ${strip}.png found - breathing cycle enabled")
    else()
        set(GG_HAS_${STRIP_UC} 0)
    endif()
endforeach()

juce_add_binary_data(GlitchGirlArt SOURCES ${GG_ART_SOURCES})

target_compile_definitions(GlitchGirlNEO PUBLIC
    GG_HAS_TORSO_STRIP=${GG_HAS_TORSO_STRIP}
    GG_HAS_TORSO_STRIP_BARE=${GG_HAS_TORSO_STRIP_BARE})

target_link_libraries(GlitchGirlNEO PRIVATE GlitchGirlArt)

target_link_libraries(GlitchGirlNEO PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Headless validator: loads the built VST3 and hammers it with audio.
#   cmake --build build --target GGValidate
# ---------------------------------------------------------------------------
option(GG_BUILD_VALIDATOR "Build the headless VST3 validator" ON)

if(GG_BUILD_VALIDATOR)
    juce_add_console_app(GGValidate PRODUCT_NAME "GGValidate")

    target_sources(GGValidate PRIVATE Tools/Validate.cpp)

    juce_generate_juce_header(GGValidate)

    target_compile_definitions(GGValidate PUBLIC
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_AU=0
        JUCE_PLUGINHOST_LADSPA=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0)

    target_link_libraries(GGValidate PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    # Offline demo renderer
    juce_add_console_app(GGRender PRODUCT_NAME "GGRender")
    target_sources(GGRender PRIVATE Tools/Render.cpp)
    juce_generate_juce_header(GGRender)

    target_compile_definitions(GGRender PUBLIC
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_AU=0
        JUCE_PLUGINHOST_LADSPA=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0)

    target_link_libraries(GGRender PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    # GUI snapshot tool
    juce_add_console_app(GGShot PRODUCT_NAME "GGShot")
    target_sources(GGShot PRIVATE Tools/Shot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    juce_generate_juce_header(GGShot)

    target_compile_definitions(GGShot PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STANDALONE_APPLICATION=1
        GG_HAS_TORSO_STRIP=${GG_HAS_TORSO_STRIP}
        GG_HAS_TORSO_STRIP_BARE=${GG_HAS_TORSO_STRIP_BARE})

    # Demo film renderer
    juce_add_console_app(GGFilm PRODUCT_NAME "GGFilm")
    target_sources(GGFilm PRIVATE Tools/Film.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    juce_generate_juce_header(GGFilm)
    target_compile_definitions(GGFilm PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0 JUCE_STANDALONE_APPLICATION=1
        GG_HAS_TORSO_STRIP=${GG_HAS_TORSO_STRIP}
        GG_HAS_TORSO_STRIP_BARE=${GG_HAS_TORSO_STRIP_BARE})
    target_link_libraries(GGFilm PRIVATE
        juce::juce_audio_utils juce::juce_dsp GlitchGirlArt
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    target_link_libraries(GGShot PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        GlitchGirlArt
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
