add_executable(BokehWashTests
    ChainTests.cpp
    DspStabilityTests.cpp
    HelperTests.cpp)

target_link_libraries(BokehWashTests PRIVATE BokehWashDsp Catch2::Catch2WithMain)
target_compile_options(BokehWashTests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>)

include(Catch)
catch_discover_tests(BokehWashTests)
