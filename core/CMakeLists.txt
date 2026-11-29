add_library(grp_core STATIC src/sysinfo.cpp)
target_include_directories(grp_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(grp_core PUBLIC cxx_std_20)
target_compile_options(grp_core PRIVATE -Wall -Wextra -Wno-unused-parameter)
