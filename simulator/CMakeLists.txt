cmake_minimum_required(VERSION 3.16)

project(controller2_ui_render C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The simulator intentionally builds against the same LVGL that PlatformIO
# installs for the firmware. That keeps rendering (colors, fonts, widgets)
# close to the device without maintaining a second LVGL tree.
set(LVGL_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../.pio/libdeps/esp32s3box/lvgl"
    CACHE PATH "Path to the LVGL source tree")

if(NOT EXISTS "${LVGL_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "LVGL not found at ${LVGL_DIR}. Run 'pio run' once to install "
        "library dependencies, or pass -DLVGL_DIR=/path/to/lvgl.")
endif()

set(LV_BUILD_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
set(LV_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

add_subdirectory("${LVGL_DIR}" lvgl)

add_executable(render_ui
    render_ui.cpp
    ../src/ui/ui.c
    ../src/ui/screens.c
    ../src/ui/styles.c
    ../src/ui/images.c
    ../src/ui/ui_font_roboto_16.c
    ../src/ui/ui_font_roboto_20.c
    ../src/ui/ui_font_roboto_medium_20.c
    ../src/ui/ui_font_roboto_bold_24.c
    ../src/ui/ui_font_roboto_bold_40.c
    ../src/ui/ui_font_roboto_bold_72.c
    ../src/ui/ui_image_back.c
    ../src/ui/ui_image_revers.c
    ../src/ui/ui_image_warning.c
    ../src/ui/zones.cpp
    ../src/instruction.cpp
)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(INSTRUCTION_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/../include/instruction_text.h")
add_custom_command(
    OUTPUT "${INSTRUCTION_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/embed_instruction.py"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../src/инструкция.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/embed_instruction.py"
    COMMENT "Embedding src/инструкция.txt"
)
add_custom_target(instruction_text DEPENDS "${INSTRUCTION_HEADER}")
add_dependencies(render_ui instruction_text)

target_include_directories(render_ui PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
)

target_link_libraries(render_ui PRIVATE lvgl m)
