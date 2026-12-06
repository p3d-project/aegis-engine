add_executable(aegis_engine_test
    exampleTest.cpp
    migrationSmokeTest.cpp
    test_text_layout.cpp
    test_data_schemas.cpp
    test_ui_screen.cpp
    test_ui_widgets.cpp
    test_scene_runtime.cpp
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
