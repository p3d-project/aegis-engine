add_executable(aegis_engine_test
    exampleTest.cpp
    migrationSmokeTest.cpp
    test_text_layout.cpp
    ../scene.cpp
)

target_link_libraries(aegis_engine_test PRIVATE
    aegis::engine
    gtest_main
)

include(GoogleTest)
gtest_discover_tests(aegis_engine_test)
