add_executable(hamarc main.cpp)
target_link_libraries(hamarc PRIVATE argparser)
target_include_directories(hamarc PUBLIC ${PROJECT_SOURCE_DIR}/lib/headers)
target_compile_features(hamarc PRIVATE cxx_std_20)

add_executable(my_tests my_tests.cpp)
target_link_libraries(my_tests PRIVATE argparser)
target_include_directories(my_tests PUBLIC ${PROJECT_SOURCE_DIR}/lib/headers)
target_compile_features(my_tests PRIVATE cxx_std_20)
