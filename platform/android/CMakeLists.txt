add_executable(grp-shot offscreen_main.cpp)
target_link_libraries(grp-shot PRIVATE grp_ui)
target_compile_options(grp-shot PRIVATE -Wall -Wextra -Wno-unused-parameter)

add_executable(grp-recovery
    recovery_main.cpp
    drm_display.cpp
    evdev_input.cpp
)
target_link_libraries(grp-recovery PRIVATE grp_ui)
target_compile_options(grp-recovery PRIVATE -Wall -Wextra -Wno-unused-parameter)
