juce_add_gui_app(PortoPedalboard
    PRODUCT_NAME "Retro Board"
    BUNDLE_ID "br.dev.porto.pedalboard"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "A pedaleira precisa capturar o instrumento pela interface de áudio.")

target_sources(PortoPedalboard PRIVATE Main.cpp MainComponent.cpp PerformanceTools.cpp AmpCabControls.cpp MainComponent.h PedalLookAndFeel.h SignalModuleButton.h InterfaceTheme.h)
target_compile_definitions(PortoPedalboard PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(PortoPedalboard PRIVATE
    porto_models juce::juce_audio_utils juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# Makefiles/Ninja need the completed bundle signed after resources are copied.
# This local ad hoc signature does not replace Developer ID signing/notarization.
if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
    add_custom_command(TARGET PortoPedalboard POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:PortoPedalboard>"
        COMMENT "Signing the macOS app bundle for local development"
        VERBATIM)
endif()
