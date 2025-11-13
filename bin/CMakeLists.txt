add_executable(
    hamarc
    main.cpp
)

target_link_libraries(hamarc PRIVATE argparser)
target_include_directories(hamarc PUBLIC ${PROJECT_SOURCE_DIR}/lib/headers)
target_compile_features(hamarc PRIVATE cxx_std_20)
