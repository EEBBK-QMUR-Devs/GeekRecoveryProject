find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

add_executable(grp-host main.cpp)
target_link_libraries(grp-host PRIVATE grp_ui ${SDL2_LIBRARIES})
target_include_directories(grp-host PRIVATE ${SDL2_INCLUDE_DIRS})
target_compile_options(grp-host PRIVATE -Wall -Wextra -Wno-unused-parameter)
