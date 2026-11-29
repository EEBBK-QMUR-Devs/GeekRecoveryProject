add_library(grp_ui STATIC
    src/canvas.cpp
    src/theme.cpp
    src/brand.cpp
    src/font_ascii.cpp
    src/i18n.cpp
    src/shell.cpp
)
target_include_directories(grp_ui
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(grp_ui PUBLIC grp_core)
target_compile_options(grp_ui PRIVATE -Wall -Wextra -Wno-unused-parameter)
