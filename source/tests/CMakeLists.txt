add_executable(aegis_engine_test
    TextLayoutTest.cpp
    DataSchemasTest.cpp
    UIScreenTest.cpp
    UIWidgetsTest.cpp
    SceneRuntimeTest.cpp
    HalAndIoTest.cpp
    MemoryAndResourcesTest.cpp
    PureEcsSystemsTest.cpp
)

target_compile_definitions(aegis_engine_test PRIVATE
    AE_SCENES_BIN_PATH="${FB_DATA_DIR}/scenes.bin"
)

target_link_libraries(aegis_engine_test PRIVATE
    aegis::engine
    gtest_main
)

include(GoogleTest)
gtest_discover_tests(aegis_engine_test)
