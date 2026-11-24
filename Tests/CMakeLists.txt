add_executable(BokehWashTests
    ChainTests.cpp
    DspStabilityTests.cpp
    GraphMathTests.cpp
    HelperTests.cpp
    PanelControllerTests.cpp
    ValueTextTests.cpp)

target_link_libraries(BokehWashTests PRIVATE BokehWashDsp BokehWashUiText Catch2::Catch2WithMain)
target_compile_options(BokehWashTests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>)

include(Catch)
catch_discover_tests(BokehWashTests)

# The state kept outside the APVTS tree (ProgramStore, UiState) needs JUCE, so it gets its own test app.
juce_add_console_app(BokehWashStateTests PRODUCT_NAME "BokehWashStateTests")
target_sources(BokehWashStateTests PRIVATE
    StateTests.cpp
    ${PROJECT_SOURCE_DIR}/Source/Parameters.cpp
    ${PROJECT_SOURCE_DIR}/Source/ProgramStore.cpp
    ${PROJECT_SOURCE_DIR}/Source/ui/UiState.cpp)
target_include_directories(BokehWashStateTests PRIVATE ${PROJECT_SOURCE_DIR}/Source)
target_compile_definitions(BokehWashStateTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_link_libraries(BokehWashStateTests PRIVATE
    juce::juce_audio_processors
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
    Catch2::Catch2WithMain)
catch_discover_tests(BokehWashStateTests)
