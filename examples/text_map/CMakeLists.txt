add_executable(text_map
    main.cpp
)
target_link_libraries(text_map PRIVATE mxvk::mxvk)

find_program(GLSLC_EXECUTABLE glslc)
if(NOT GLSLC_EXECUTABLE)
    message(FATAL_ERROR "glslc not found. Please install Vulkan SDK shader tools.")
endif()

set(text_map_SHADER_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(text_map_SHADER_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)

set(text_map_VERTEX_SHADER ${text_map_SHADER_SOURCE_DIR}/vertex.vert)
set(text_map_FRAGMENT_SHADER ${text_map_SHADER_SOURCE_DIR}/fragment.frag)
set(text_map_VERTEX_SPV ${text_map_SHADER_OUTPUT_DIR}/sprite.vert.spv)
set(text_map_FRAGMENT_SPV ${text_map_SHADER_OUTPUT_DIR}/fragment.frag.spv)

add_custom_command(
    OUTPUT ${text_map_VERTEX_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${text_map_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${text_map_VERTEX_SHADER} -o ${text_map_VERTEX_SPV}
    DEPENDS ${text_map_VERTEX_SHADER}
    COMMENT "Compiling text_map vertex shader"
    VERBATIM
)

add_custom_command(
    OUTPUT ${text_map_FRAGMENT_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${text_map_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${text_map_FRAGMENT_SHADER} -o ${text_map_FRAGMENT_SPV}
    DEPENDS ${text_map_FRAGMENT_SHADER}
    COMMENT "Compiling text_map fragment shader"
    VERBATIM
)

add_custom_target(text_map_shaders
    DEPENDS
        ${text_map_VERTEX_SPV}
        ${text_map_FRAGMENT_SPV}
)

add_dependencies(text_map text_map_shaders)
target_compile_definitions(text_map PRIVATE
    text_map_SHADER_DIR="${text_map_SHADER_OUTPUT_DIR}"
    text_map_ASSET_DIR="$<TARGET_FILE_DIR:text_map>"
)

set(text_map_FONT_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/data/font.ttf)
set(text_map_IMAGE_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/data/intro.png)

add_custom_command(TARGET text_map POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:text_map>/data
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/data
        $<TARGET_FILE_DIR:text_map>/data
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${text_map_FONT_SOURCE}
        $<TARGET_FILE_DIR:text_map>/data/font.ttf
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${text_map_IMAGE_SOURCE}
        $<TARGET_FILE_DIR:text_map>/data/intro.png
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${text_map_VERTEX_SPV}
        $<TARGET_FILE_DIR:text_map>/data/sprite.vert.spv
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${text_map_VERTEX_SPV}
        $<TARGET_FILE_DIR:text_map>/data/sprite_vert.spv
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${text_map_FRAGMENT_SPV}
        $<TARGET_FILE_DIR:text_map>/data/fragment.frag.spv
    COMMENT "Copying text_map assets to runtime output directory"
)
