add_library(Catch2WithMain STATIC src/catch_main.cpp)
add_library(Catch2::Catch2WithMain ALIAS Catch2WithMain)
target_include_directories(Catch2WithMain PUBLIC include)
target_compile_features(Catch2WithMain PUBLIC cxx_std_20)

