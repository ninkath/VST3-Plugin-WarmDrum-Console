set(WD_DSP ../Source/DSP/DrumEngine.cpp ../Source/DSP/BusCompressor.cpp)

juce_add_console_app(WarmDrum_EngineTest PRODUCT_NAME "WarmDrum_EngineTest")
target_sources(WarmDrum_EngineTest PRIVATE EngineTest.cpp ${WD_DSP})
target_compile_definitions(WarmDrum_EngineTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(WarmDrum_EngineTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)

juce_add_console_app(WarmDrum_Snapshot PRODUCT_NAME "WarmDrum_Snapshot")
target_sources(WarmDrum_Snapshot PRIVATE Snapshot.cpp ${WD_DSP}
    ../Source/PluginProcessor.cpp ../Source/PluginEditor.cpp
    ../Source/GUI/VintageLookAndFeel.cpp ../Source/GUI/Components.cpp)
target_include_directories(WarmDrum_Snapshot PRIVATE ../Source)
target_compile_definitions(WarmDrum_Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(WarmDrum_Snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
