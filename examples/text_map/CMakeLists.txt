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
set(text_map_VERTEX_SPV ${text_map_SHADER_OUTPUT_DIR}/text_map.vert.spv)
set(text_map_FRAGMENT_SPV ${text_map_SHADER_OUTPUT_DIR}/text_map.frag.spv)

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

get_target_property(text_map_RUNTIME_DIR text_map RUNTIME_OUTPUT_DIRECTORY)
if(NOT text_map_RUNTIME_DIR)
    set(text_map_RUNTIME_DIR "${CMAKE_CURRENT_BINARY_DIR}")
endif()
if(CMAKE_CONFIGURATION_TYPES AND NOT text_map_RUNTIME_DIR MATCHES "\\$<")
    string(APPEND text_map_RUNTIME_DIR "/$<CONFIG>")
endif()
set(text_map_DATA_DIRS "${CMAKE_CURRENT_BINARY_DIR}/data" "${text_map_RUNTIME_DIR}/data")
list(REMOVE_DUPLICATES text_map_DATA_DIRS)

set(text_map_RUNTIME_DATA_COMMANDS)
foreach(text_map_DATA_DIR IN LISTS text_map_DATA_DIRS)
    list(APPEND text_map_RUNTIME_DATA_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E make_directory "${text_map_DATA_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data/font.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/data/intro.png"
            "${text_map_VERTEX_SPV}"
            "${text_map_FRAGMENT_SPV}"
            "${text_map_DATA_DIR}"
    )
endforeach()

add_custom_target(text_map_runtime_data
    ${text_map_RUNTIME_DATA_COMMANDS}
    DEPENDS
        ${text_map_VERTEX_SPV}
        ${text_map_FRAGMENT_SPV}
    COMMENT "Copying text_map assets to runtime output directory"
    VERBATIM
)

add_dependencies(text_map text_map_runtime_data)
target_compile_definitions(text_map PRIVATE
    text_map_ASSET_DIR="$<TARGET_FILE_DIR:text_map>"
)
