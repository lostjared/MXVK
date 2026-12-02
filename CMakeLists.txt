cmake_minimum_required(VERSION 3.18)
project(libmxvk VERSION 0.36.0)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile commands for tooling" FORCE)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(UNIX AND NOT APPLE)
    set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
endif()
include(CheckIncludeFile)
include(CheckIncludeFileCXX)
include(CheckFunctionExists)
include(CheckLibraryExists)
include(CheckSymbolExists)
include(CheckCSourceCompiles)
include(CheckCXXSourceCompiles)
option(DEBUG_MODE "Debug mode" OFF)
option(VALIDATION "Enable Vulkan validation layers" OFF)
option(CV "Enable OpenCV video capture support (VK_Capture)" OFF)
set(WITH_CUDA "AUTO" CACHE STRING "Enable CUDA acceleration/interop (AUTO, ON, OFF)")
set_property(CACHE WITH_CUDA PROPERTY STRINGS AUTO ON OFF)
set(WITH_EIGEN "AUTO" CACHE STRING "Enable Eigen for 3dmath examples (AUTO, ON, OFF)")
set_property(CACHE WITH_EIGEN PROPERTY STRINGS AUTO ON OFF)
set(WITH_MXWRITE "AUTO" CACHE STRING "Enable MXWrite video writer (AUTO, ON, OFF)")
set_property(CACHE WITH_MXWRITE PROPERTY STRINGS AUTO ON OFF)
set(WITH_MIXER "AUTO" CACHE STRING "Enable SDL3_mixer audio support (AUTO, ON, OFF)")
set_property(CACHE WITH_MIXER PROPERTY STRINGS AUTO ON OFF)
option(JPEG "Enable JPEG image support" OFF)
option(EXAMPLES "Enable/Disable Examples" ON)
option(FRACTAL_ZOOM "Build the Boost.Multiprecision fractal_zoom example" OFF)
option(PYTHON_MODULE "Build the MXVK nanobind Python module" OFF)

if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(MINGW AND CMAKE_CROSSCOMPILING)
set(MXVK_MINGW_TRIPLET "")
if(DEFINED CMAKE_CXX_COMPILER_TARGET AND CMAKE_CXX_COMPILER_TARGET MATCHES "w64-mingw32")
set(MXVK_MINGW_TRIPLET "${CMAKE_CXX_COMPILER_TARGET}")
elseif(DEFINED CMAKE_C_COMPILER_TARGET AND CMAKE_C_COMPILER_TARGET MATCHES "w64-mingw32")
set(MXVK_MINGW_TRIPLET "${CMAKE_C_COMPILER_TARGET}")
else()
set(MXVK_MINGW_TRIPLET "x86_64-w64-mingw32")
endif()

set(MXVK_MINGW_PREFIX "/usr/${MXVK_MINGW_TRIPLET}")
if(EXISTS "${MXVK_MINGW_PREFIX}")
list(PREPEND CMAKE_PREFIX_PATH "${MXVK_MINGW_PREFIX}")
list(PREPEND CMAKE_FIND_ROOT_PATH "${MXVK_MINGW_PREFIX}")
set(CMAKE_FIND_PACKAGE_PREFER_CONFIG ON)

if(EXISTS "${MXVK_MINGW_PREFIX}/lib/cmake/SDL3")
set(SDL3_DIR "${MXVK_MINGW_PREFIX}/lib/cmake/SDL3" CACHE PATH "SDL3 config directory for MinGW cross builds" FORCE)
endif()
if(EXISTS "${MXVK_MINGW_PREFIX}/lib/cmake/SDL3_ttf")
set(SDL3_ttf_DIR "${MXVK_MINGW_PREFIX}/lib/cmake/SDL3_ttf" CACHE PATH "SDL3_ttf config directory for MinGW cross builds" FORCE)
endif()
if(EXISTS "${MXVK_MINGW_PREFIX}/lib/cmake/SDL3_mixer")
set(SDL3_mixer_DIR "${MXVK_MINGW_PREFIX}/lib/cmake/SDL3_mixer" CACHE PATH "SDL3_mixer config directory for MinGW cross builds" FORCE)
endif()

if(EXISTS "${MXVK_MINGW_PREFIX}/lib/cmake/Vulkan")
set(Vulkan_DIR "${MXVK_MINGW_PREFIX}/lib/cmake/Vulkan" CACHE PATH "Vulkan config directory for MinGW cross builds" FORCE)
endif()
if(EXISTS "${MXVK_MINGW_PREFIX}/include/vulkan/vulkan.h")
set(Vulkan_INCLUDE_DIR "${MXVK_MINGW_PREFIX}/include" CACHE PATH "Vulkan include directory for MinGW cross builds" FORCE)
endif()
find_library(MXVK_MINGW_VULKAN_LIBRARY
NAMES vulkan-1 vulkan
PATHS "${MXVK_MINGW_PREFIX}/lib"
NO_DEFAULT_PATH
)
if(MXVK_MINGW_VULKAN_LIBRARY)
set(Vulkan_LIBRARY "${MXVK_MINGW_VULKAN_LIBRARY}" CACHE FILEPATH "Vulkan library for MinGW cross builds" FORCE)
endif()

message(STATUS "MinGW cross-compile: preferring packages from ${MXVK_MINGW_PREFIX}")
else()
message(WARNING "MinGW cross-compile detected but prefix ${MXVK_MINGW_PREFIX} was not found; package discovery may fall back to host /usr paths")
endif()
endif()

if(VALIDATION)
add_compile_definitions(ENABLE_VALIDATION)
message(STATUS "Validation layers enabled")
else()
message(STATUS "Validation layers disabled")
endif()

if(DEBUG_MODE)
add_compile_definitions(DEBUG_MODE)
message(STATUS "Debug Enabled")
if(NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()
if(MSVC)
    add_compile_options(/Zi)
else()
    add_compile_options(-g)
endif()
else()
if(NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
    add_compile_options(/O2)
else()
    add_compile_options(-O3)
endif()
message(STATUS "Release mode enabled")
endif()
if(UNIX AND NOT APPLE)
add_compile_options(-fPIC)
endif()
if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus)
else()
    add_compile_options(-Wall -pedantic)
endif()
message(STATUS "")
message(STATUS "=== MXVK: Checking System Headers ===")
check_include_file_cxx(iostream HAVE_IOSTREAM)
check_include_file_cxx(string HAVE_STRING)
check_include_file_cxx(vector HAVE_VECTOR)
check_include_file_cxx(memory HAVE_MEMORY)
check_include_file_cxx(fstream HAVE_FSTREAM)
check_include_file_cxx(sstream HAVE_SSTREAM)
check_include_file_cxx(optional HAVE_OPTIONAL)
check_include_file_cxx(thread HAVE_THREAD)
check_include_file_cxx(mutex HAVE_MUTEX)
check_include_file_cxx(atomic HAVE_ATOMIC)
check_include_file_cxx(functional HAVE_FUNCTIONAL)
check_include_file_cxx(unordered_map HAVE_UNORDERED_MAP)
check_include_file_cxx(queue HAVE_QUEUE)
check_include_file_cxx(condition_variable HAVE_CONDITION_VARIABLE)
check_include_file_cxx(set HAVE_SET)
check_include_file_cxx(array HAVE_ARRAY)
check_include_file_cxx(algorithm HAVE_ALGORITHM)
check_include_file_cxx(stdexcept HAVE_STDEXCEPT)
set(MISSING_STD_HEADERS "")
if(NOT HAVE_IOSTREAM)
list(APPEND MISSING_STD_HEADERS "iostream")
endif()
if(NOT HAVE_STRING)
list(APPEND MISSING_STD_HEADERS "string")
endif()
if(NOT HAVE_VECTOR)
list(APPEND MISSING_STD_HEADERS "vector")
endif()
if(NOT HAVE_MEMORY)
list(APPEND MISSING_STD_HEADERS "memory")
endif()
if(NOT HAVE_FSTREAM)
list(APPEND MISSING_STD_HEADERS "fstream")
endif()
if(NOT HAVE_OPTIONAL)
list(APPEND MISSING_STD_HEADERS "optional (C++17 required)")
endif()
if(NOT HAVE_THREAD)
list(APPEND MISSING_STD_HEADERS "thread")
endif()
if(NOT HAVE_MUTEX)
list(APPEND MISSING_STD_HEADERS "mutex")
endif()
if(MISSING_STD_HEADERS)
message(FATAL_ERROR "Missing required C++ standard headers: ${MISSING_STD_HEADERS}. "
"Please ensure you have a C++20 compliant compiler installed.")
endif()
message(STATUS "All required C++ standard headers found.")
check_include_file(stdlib.h HAVE_STDLIB_H)
check_include_file(stdio.h HAVE_STDIO_H)
check_include_file(stdint.h HAVE_STDINT_H)
check_include_file(string.h HAVE_STRING_H)
if(NOT HAVE_STDLIB_H OR NOT HAVE_STDIO_H OR NOT HAVE_STDINT_H)
message(FATAL_ERROR "Missing required C standard headers (stdlib.h, stdio.h, stdint.h)")
endif()
message(STATUS "All required C standard headers found.")
message(STATUS "")
message(STATUS "=== MXVK: Checking C++20 Compatibility ===")
set(MXVK_REQUIRED_FLAGS_SAVE "${CMAKE_REQUIRED_FLAGS}")
if(MSVC)
    set(CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS} /std:c++20 /Zc:__cplusplus")
else()
    set(CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS} -std=c++20")
endif()
check_cxx_source_compiles("
#include <version>
#if __cplusplus < 202002L
#error C++20 required
#endif
int main() { return 0; }
" HAVE_CXX20)
set(CMAKE_REQUIRED_FLAGS "${MXVK_REQUIRED_FLAGS_SAVE}")
unset(MXVK_REQUIRED_FLAGS_SAVE)

if(NOT HAVE_CXX20)
message(WARNING "C++20 support may not be fully available. Some features might not compile correctly.")
else()
message(STATUS "C++20 support confirmed.")
endif()
message(STATUS "")
message(STATUS "=== MXVK: Checking External Dependencies ===")
find_package(SDL3 QUIET)
if(NOT SDL3_FOUND)
message(FATAL_ERROR "Missing dependency: SDL3. Install SDL3 development files and ensure CMake can find SDL3Config.cmake.")
endif()
if(DEFINED SDL3_VERSION)
message(STATUS "Found SDL3 ${SDL3_VERSION}")
elseif(DEFINED SDL3_VERSION_STRING)
message(STATUS "Found SDL3 ${SDL3_VERSION_STRING}")
else()
message(STATUS "Found SDL3")
endif()

find_package(Vulkan 1.4 QUIET)
if(NOT Vulkan_FOUND)
message(FATAL_ERROR "Missing dependency: Vulkan SDK 1.4 or newer. Install Vulkan loader/development files and ensure CMake can find VulkanConfig.cmake or vulkan headers/libs.")
endif()
if(DEFINED Vulkan_VERSION)
message(STATUS "Found Vulkan ${Vulkan_VERSION}")
else()
message(STATUS "Found Vulkan")
endif()

set(MXVK_USE_MOLTENVK OFF)
if(APPLE)
    option(MXVK_ENABLE_MOLTENVK "Enable MoltenVK portability support through the Vulkan loader" ON)
    if(MXVK_ENABLE_MOLTENVK)
        set(MXVK_USE_MOLTENVK ON)
        message(STATUS "MoltenVK portability support enabled through the Vulkan loader")
    else()
        message(STATUS "MoltenVK support disabled by MXVK_ENABLE_MOLTENVK=OFF")
    endif()
endif()
find_package(PNG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(SDL3_ttf REQUIRED)
find_package(glm REQUIRED)

string(TOUPPER "${WITH_EIGEN}" MXVK_WITH_EIGEN_REQUEST)
if(NOT MXVK_WITH_EIGEN_REQUEST MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "WITH_EIGEN must be AUTO, ON, or OFF")
endif()

set(MXVK_EIGEN_MATH_AVAILABLE OFF)
if(NOT MXVK_WITH_EIGEN_REQUEST STREQUAL "OFF")
    find_package(Eigen3 QUIET)
    if(Eigen3_FOUND AND TARGET Eigen3::Eigen)
        get_target_property(MXVK_EIGEN_INCLUDE_DIRS Eigen3::Eigen INTERFACE_INCLUDE_DIRECTORIES)
        set(CMAKE_REQUIRED_INCLUDES "${MXVK_EIGEN_INCLUDE_DIRS}")
        check_cxx_source_compiles("
#include <Eigen/Dense>

int main() {
    const Eigen::Matrix2f matrix = Eigen::Matrix2f::Identity();
    return matrix.isIdentity() ? 0 : 1;
}
" MXVK_EIGEN_COMPILES)
        unset(CMAKE_REQUIRED_INCLUDES)

        if(MXVK_EIGEN_COMPILES)
            set(MXVK_EIGEN_MATH_AVAILABLE ON)
            message(STATUS "Eigen support enabled for 3dmath examples")
        elseif(MXVK_WITH_EIGEN_REQUEST STREQUAL "ON")
            message(FATAL_ERROR "WITH_EIGEN=ON was requested, but Eigen failed the compile test")
        else()
            message(STATUS "Eigen was found but failed the compile test; 3dmath examples will use mxvk_math.h")
        endif()
    elseif(MXVK_WITH_EIGEN_REQUEST STREQUAL "ON")
        message(FATAL_ERROR "WITH_EIGEN=ON was requested, but Eigen was not found")
    else()
        message(STATUS "Eigen not found; 3dmath examples will use mxvk_math.h")
    endif()
else()
    message(STATUS "Eigen support disabled by WITH_EIGEN=OFF; 3dmath examples will use mxvk_math.h")
endif()

function(mxvk_configure_3dmath_backend target)
    if(MXVK_EIGEN_MATH_AVAILABLE)
        target_link_libraries(${target} PRIVATE Eigen3::Eigen)
        target_compile_definitions(${target} PRIVATE MXVK_USE_EIGEN_MATH)
    endif()
endfunction()

if(JPEG)
    find_package(JPEG REQUIRED)
    message(STATUS "JPEG support enabled")
else()
    message(STATUS "JPEG support disabled (pass -DJPEG=ON to enable)")
endif()
if(FRACTAL_ZOOM)
    find_package(Boost CONFIG QUIET)
    if(NOT Boost_FOUND)
        find_package(Boost REQUIRED)
    endif()
    if(DEFINED Boost_VERSION)
        message(STATUS "Boost support enabled (version ${Boost_VERSION})")
    elseif(DEFINED Boost_VERSION_STRING)
        message(STATUS "Boost support enabled (version ${Boost_VERSION_STRING})")
    else()
        message(STATUS "Boost support enabled")
    endif()
else()
    message(STATUS "Boost support disabled (pass -DFRACTAL_ZOOM=ON to build the fractal_zoom example)")
endif()
find_program(GLSLC_EXECUTABLE glslc)
if(NOT GLSLC_EXECUTABLE)
message(FATAL_ERROR "glslc not found. Please install Vulkan SDK shader tools.")
endif()
find_package(Threads REQUIRED)
string(TOUPPER "${WITH_MIXER}" MXVK_WITH_MIXER_REQUEST)
if(NOT MXVK_WITH_MIXER_REQUEST MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "WITH_MIXER must be AUTO, ON, or OFF")
endif()
string(TOUPPER "${WITH_CUDA}" MXVK_WITH_CUDA_REQUEST)
if(NOT MXVK_WITH_CUDA_REQUEST MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "WITH_CUDA must be AUTO, ON, or OFF")
endif()

set(MIXER OFF)
if(NOT MXVK_WITH_MIXER_REQUEST STREQUAL "OFF")
    find_package(SDL3_mixer QUIET)
    if(SDL3_mixer_FOUND)
        message(STATUS "SDL3_mixer support enabled")
        set(MIXER ON)
    else()
        if(MXVK_WITH_MIXER_REQUEST STREQUAL "ON")
            message(FATAL_ERROR "WITH_MIXER=ON was requested, but SDL3_mixer was not found")
        endif()
        message(STATUS "SDL3_mixer support not detected; building without audio support")
    endif()
else()
    message(STATUS "SDL3_mixer support disabled by WITH_MIXER=OFF")
endif()

set(MXVK_CUDA_ENABLED OFF)
set(MXVK_CUDA_USE_CUDAToolkit OFF)
if(NOT MXVK_WITH_CUDA_REQUEST STREQUAL "OFF")
    find_package(CUDAToolkit QUIET)
    if(CUDAToolkit_FOUND)
        message(STATUS "CUDA support enabled (CUDAToolkit ${CUDAToolkit_VERSION})")
        set(MXVK_CUDA_ENABLED ON)
        set(MXVK_CUDA_USE_CUDAToolkit ON)
    else()
        find_package(CUDA QUIET)
        if(CUDA_FOUND)
            message(STATUS "CUDA support enabled (version ${CUDA_VERSION_STRING})")
            set(MXVK_CUDA_ENABLED ON)
            set(MXVK_CUDA_USE_CUDAToolkit OFF)
        else()
            if(MXVK_WITH_CUDA_REQUEST STREQUAL "ON")
                message(FATAL_ERROR "WITH_CUDA=ON was requested, but no CUDA toolkit was found")
            endif()
            message(STATUS "CUDA support not detected; building without CUDA acceleration")
        endif()
    endif()
else()
    message(STATUS "CUDA support disabled by WITH_CUDA=OFF")
endif()

if(CV OR MXVK_CUDA_ENABLED)
    if(CV OR MXVK_WITH_CUDA_REQUEST STREQUAL "ON")
        find_package(OpenCV REQUIRED)
    else()
        find_package(OpenCV QUIET)
    endif()

    if(OpenCV_FOUND)
        # Some OpenCV packages export CUDA dependencies under CUDAToolkit::
        # instead of the CUDA:: namespace provided by FindCUDAToolkit.
        foreach(cuda_library IN ITEMS cudart cuda_driver)
            if(TARGET CUDA::${cuda_library} AND NOT TARGET CUDAToolkit::${cuda_library})
                add_library(CUDAToolkit::${cuda_library} ALIAS CUDA::${cuda_library})
            endif()
        endforeach()

        if(CV)
            message(STATUS "OpenCV support enabled (version ${OpenCV_VERSION})")
        else()
            message(STATUS "OpenCV found for CUDA GpuMat interop (version ${OpenCV_VERSION})")
        endif()
    elseif(MXVK_CUDA_ENABLED)
        message(STATUS "CUDA support disabled: OpenCV not found for cv::cuda::GpuMat interop")
        set(MXVK_CUDA_ENABLED OFF)
        set(MXVK_CUDA_USE_CUDAToolkit OFF)
    endif()
endif()

if(NOT CV)
    message(STATUS "OpenCV capture support disabled (pass -DCV=ON to enable VK_Capture)")
endif()
add_subdirectory(volk)
if(WIN32)
    # Volk must compile the Win32 external-memory function-pointer storage
    # as well as MXVK's callers.
    target_compile_definitions(volk PUBLIC VK_USE_PLATFORM_WIN32_KHR)
endif()
set(MXNETWORK_EXAMPLES OFF CACHE BOOL "MXNetwork examples ON/OFF" FORCE)
add_subdirectory(MXNetwork)
string(TOUPPER "${WITH_MXWRITE}" MXVK_WITH_MXWRITE_REQUEST)
if(NOT MXVK_WITH_MXWRITE_REQUEST MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "WITH_MXWRITE must be AUTO, ON, or OFF")
endif()

set(MXVK_MXWRITE_AVAILABLE OFF)
if(NOT MXVK_WITH_MXWRITE_REQUEST STREQUAL "OFF")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(MXVK_FFMPEG QUIET
            libavcodec>=58.0.0
            libavformat>=58.0.0
            libavutil>=56.0.0
            libswscale>=5.0.0
        )
    endif()

    if(MXVK_FFMPEG_FOUND)
        set(MXVK_MXWRITE_AVAILABLE ON)
    elseif(MXVK_WITH_MXWRITE_REQUEST STREQUAL "ON")
        message(FATAL_ERROR "WITH_MXWRITE=ON was requested, but FFmpeg development files were not found")
    else()
        message(STATUS "FFmpeg not found; building without MXWrite")
    endif()
else()
    message(STATUS "MXWrite disabled by WITH_MXWRITE=OFF")
endif()

if(MXVK_MXWRITE_AVAILABLE)
    add_subdirectory(MXWrite)
endif()

add_library(mxvk STATIC
    mxvk/src/mxvk.cpp
    mxvk/src/mxvk_console.cpp
    mxvk/src/mxvk_controller.cpp
    mxvk/src/mxvk_png.cpp
    mxvk/src/mxvk_resource.cpp
    mxvk/src/mxvk_shader_module.cpp
    mxvk/src/mxvk_stencil.cpp
    mxvk/src/mxvk_sprite.cpp
    mxvk/src/mxvk_sprite3d.cpp
    mxvk/src/mxvk_point_sprite_batch.cpp
    mxvk/src/mxvk_text.cpp
    mxvk/src/mxvk_model.cpp
    mxvk/src/mxvk_abstract_model.cpp
    mxvk/src/mxvk_cfg.cpp
    mxvk/src/mxvk_io_window.cpp
)
if(MIXER)
    target_sources(mxvk PRIVATE mxvk/src/mxvk_sound.cpp)
endif()
if(JPEG)
    target_sources(mxvk PRIVATE mxvk/src/mxvk_jpeg.cpp)
endif()

set(mxvk_VERSION_HEADER_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mxvk_version.hpp.in)
set(mxvk_VERSION_HEADER_OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/mxvk/include/mxvk/mxvk_version.hpp)
configure_file(${mxvk_VERSION_HEADER_SOURCE} ${mxvk_VERSION_HEADER_OUTPUT} @ONLY)

set(mxvk_SHADER_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/mxvk/shaders)
set(mxvk_SHADER_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/mxvk/shaders)
set(mxvk_VERTEX_SHADER ${mxvk_SHADER_SOURCE_DIR}/sprite.vert)
set(mxvk_FRAGMENT_SHADER ${mxvk_SHADER_SOURCE_DIR}/sprite.frag)
set(mxvk_VERTEX_SPV ${mxvk_SHADER_OUTPUT_DIR}/sprite.vert.spv)
set(mxvk_FRAGMENT_SPV ${mxvk_SHADER_OUTPUT_DIR}/sprite.frag.spv)
set(mxvk_TEXT_VERTEX_SHADER ${mxvk_SHADER_SOURCE_DIR}/text.vert)
set(mxvk_TEXT_FRAGMENT_SHADER ${mxvk_SHADER_SOURCE_DIR}/text.frag)
set(mxvk_TEXT_VERTEX_SPV ${mxvk_SHADER_OUTPUT_DIR}/text.vert.spv)
set(mxvk_TEXT_FRAGMENT_SPV ${mxvk_SHADER_OUTPUT_DIR}/text.frag.spv)
set(mxvk_SPRITE3D_VERTEX_SHADER ${mxvk_SHADER_SOURCE_DIR}/sprite3d.vert)
set(mxvk_SPRITE3D_FRAGMENT_SHADER ${mxvk_SHADER_SOURCE_DIR}/sprite3d.frag)
set(mxvk_SPRITE3D_VERTEX_SPV ${mxvk_SHADER_OUTPUT_DIR}/sprite3d.vert.spv)
set(mxvk_SPRITE3D_FRAGMENT_SPV ${mxvk_SHADER_OUTPUT_DIR}/sprite3d.frag.spv)
set(mxvk_DEFAULT_FONT ${CMAKE_CURRENT_SOURCE_DIR}/mxvk/data/default.ttf)

add_custom_command(
    OUTPUT ${mxvk_VERTEX_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${mxvk_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${mxvk_VERTEX_SHADER} -o ${mxvk_VERTEX_SPV}
    DEPENDS ${mxvk_VERTEX_SHADER}
    COMMENT "Compiling MXVK sprite vertex shader"
    VERBATIM
)

add_custom_command(
    OUTPUT ${mxvk_FRAGMENT_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${mxvk_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${mxvk_FRAGMENT_SHADER} -o ${mxvk_FRAGMENT_SPV}
    DEPENDS ${mxvk_FRAGMENT_SHADER}
    COMMENT "Compiling MXVK sprite fragment shader"
    VERBATIM
)

add_custom_command(
    OUTPUT ${mxvk_TEXT_VERTEX_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${mxvk_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${mxvk_TEXT_VERTEX_SHADER} -o ${mxvk_TEXT_VERTEX_SPV}
    DEPENDS ${mxvk_TEXT_VERTEX_SHADER}
    COMMENT "Compiling MXVK text vertex shader"
    VERBATIM
)

add_custom_command(
    OUTPUT ${mxvk_TEXT_FRAGMENT_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${mxvk_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${mxvk_TEXT_FRAGMENT_SHADER} -o ${mxvk_TEXT_FRAGMENT_SPV}
    DEPENDS ${mxvk_TEXT_FRAGMENT_SHADER}
    COMMENT "Compiling MXVK text fragment shader"
    VERBATIM
)

add_custom_command(
    OUTPUT ${mxvk_SPRITE3D_VERTEX_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${mxvk_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${mxvk_SPRITE3D_VERTEX_SHADER} -o ${mxvk_SPRITE3D_VERTEX_SPV}
    DEPENDS ${mxvk_SPRITE3D_VERTEX_SHADER}
    COMMENT "Compiling MXVK 3D sprite vertex shader"
    VERBATIM
)

add_custom_command(
    OUTPUT ${mxvk_SPRITE3D_FRAGMENT_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${mxvk_SHADER_OUTPUT_DIR}
    COMMAND ${GLSLC_EXECUTABLE} ${mxvk_SPRITE3D_FRAGMENT_SHADER} -o ${mxvk_SPRITE3D_FRAGMENT_SPV}
    DEPENDS ${mxvk_SPRITE3D_FRAGMENT_SHADER}
    COMMENT "Compiling MXVK 3D sprite fragment shader"
    VERBATIM
)

add_custom_target(mxvk_shaders
    DEPENDS
        ${mxvk_VERTEX_SPV}
        ${mxvk_FRAGMENT_SPV}
    ${mxvk_TEXT_VERTEX_SPV}
    ${mxvk_TEXT_FRAGMENT_SPV}
    ${mxvk_SPRITE3D_VERTEX_SPV}
    ${mxvk_SPRITE3D_FRAGMENT_SPV}
)
if(CV)
    target_sources(mxvk PRIVATE mxvk/src/mxvk_cv.cpp)
endif()
if(TARGET mxwrite)
    target_sources(mxvk PRIVATE mxvk/src/mxvk_ff_capture.cpp)
    target_link_libraries(mxvk PUBLIC mxwrite)
    target_compile_definitions(mxvk PUBLIC MXVK_WITH_FFMPEG_CAPTURE)
endif()
add_library(mxvk::mxvk ALIAS mxvk)
target_include_directories(mxvk PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/mxvk/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/mxvk/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

function(mxvk_configure_windows_target target_name)
    if(NOT WIN32 OR NOT TARGET ${target_name})
        return()
    endif()

    set(is_gnu_like_mingw FALSE)
    if(MINGW AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        set(is_gnu_like_mingw TRUE)
        target_compile_options(${target_name} PRIVATE -Wa,-mbig-obj)
    endif()

    get_target_property(target_type ${target_name} TYPE)
    if(MINGW AND target_type STREQUAL "EXECUTABLE")
        set_target_properties(${target_name} PROPERTIES WIN32_EXECUTABLE TRUE)

        if(is_gnu_like_mingw)
            target_link_options(${target_name} PRIVATE -mwindows)
        endif()
    endif()
endfunction()

# Kept for existing example declarations; it now also configures native MSVC
# builds, not only MinGW builds.
function(mxvk_configure_mingw_target target_name)
    mxvk_configure_windows_target(${target_name})
endfunction()

mxvk_configure_windows_target(mxvk)

if(WIN32)
    # Expose the VK_KHR_external_memory_win32 declarations through volk so
    # CUDA interop can export opaque Win32 HANDLEs on Windows.
    target_compile_definitions(mxvk PUBLIC VK_USE_PLATFORM_WIN32_KHR)
endif()

if(DEFINED GLM_INCLUDE_DIRS AND NOT TARGET glm::glm)
    if(MINGW AND CMAKE_CROSSCOMPILING)
        if(DEFINED MXVK_MINGW_PREFIX)
            foreach(glm_include_dir IN LISTS GLM_INCLUDE_DIRS)
                if(glm_include_dir MATCHES "^${MXVK_MINGW_PREFIX}(/|$)")
                    target_include_directories(mxvk PUBLIC ${glm_include_dir})
                endif()
            endforeach()
        endif()
    else()
        target_include_directories(mxvk PUBLIC ${GLM_INCLUDE_DIRS})
    endif()
endif()
if(CV OR MXVK_CUDA_ENABLED)
    target_include_directories(mxvk PUBLIC ${OpenCV_INCLUDE_DIRS})
endif()
if(CV)
    target_compile_definitions(mxvk PUBLIC MXVK_WITH_CV)
endif()
if(MXVK_CUDA_ENABLED)
    if(MXVK_CUDA_USE_CUDAToolkit)
        target_link_libraries(mxvk PUBLIC CUDA::cudart CUDA::cuda_driver)
        if(TARGET CUDA::nppicc AND TARGET CUDA::nppidei)
            target_link_libraries(mxvk PUBLIC CUDA::nppicc CUDA::nppidei)
            target_compile_definitions(mxvk PUBLIC MXVK_CUDA_NPP)
        endif()
    else()
        target_include_directories(mxvk PUBLIC ${CUDA_INCLUDE_DIRS})
        target_link_libraries(mxvk PUBLIC ${CUDA_LIBRARIES})
    endif()
    target_compile_definitions(mxvk PUBLIC MXVK_CUDA)
endif()
if(MIXER)
    target_compile_definitions(mxvk PUBLIC MXVK_WITH_MIXER WITH_MIXER)
endif()
if(JPEG)
    target_compile_definitions(mxvk PUBLIC MXVK_WITH_JPEG WITH_JPEG)
endif()
if(MXVK_USE_MOLTENVK)
    target_compile_definitions(mxvk PUBLIC MXVK_USE_MOLTENVK VK_ENABLE_BETA_EXTENSIONS)
endif()
target_link_libraries(mxvk PUBLIC volk SDL3::SDL3 SDL3_ttf::SDL3_ttf Vulkan::Vulkan PNG::PNG ZLIB::ZLIB)
if(MIXER)
    target_link_libraries(mxvk PUBLIC SDL3_mixer::SDL3_mixer)
endif()
if(JPEG)
    target_link_libraries(mxvk PUBLIC JPEG::JPEG)
endif()
if(CV OR MXVK_CUDA_ENABLED)
    target_link_libraries(mxvk PUBLIC ${OpenCV_LIBS})
endif()
if(TARGET glm::glm)
    if(NOT (MINGW AND CMAKE_CROSSCOMPILING))
        target_link_libraries(mxvk PUBLIC glm::glm)
    endif()
endif()
add_dependencies(mxvk mxvk_shaders)
target_compile_definitions(mxvk PUBLIC
    MXVK_SPRITE_SHADER_DIR="${mxvk_SHADER_OUTPUT_DIR}"
    MXVK_TEXT_SHADER_DIR="${mxvk_SHADER_OUTPUT_DIR}"
    MXVK_SPRITE3D_SHADER_DIR="${mxvk_SHADER_OUTPUT_DIR}"
    MXVK_DEFAULT_FONT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/mxvk/data"
)

if(PYTHON_MODULE)
    if(CMAKE_VERSION VERSION_LESS 3.15)
        message(FATAL_ERROR "PYTHON_MODULE requires CMake 3.15 or newer")
    endif()

    find_package(Python 3.8 COMPONENTS Interpreter Development.Module REQUIRED)
    find_package(nanobind CONFIG QUIET)
    if(NOT nanobind_FOUND)
        execute_process(
            COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
            RESULT_VARIABLE NANOBIND_CMAKE_DIR_RESULT
            OUTPUT_VARIABLE NANOBIND_CMAKE_DIR
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if(NOT NANOBIND_CMAKE_DIR_RESULT EQUAL 0 OR NANOBIND_CMAKE_DIR STREQUAL "")
            message(FATAL_ERROR
                "PYTHON_MODULE requires nanobind for ${Python_EXECUTABLE}. "
                "Install it with: ${Python_EXECUTABLE} -m pip install nanobind"
            )
        endif()
        string(REPLACE "\\" "/" NANOBIND_CMAKE_DIR "${NANOBIND_CMAKE_DIR}")
        find_package(nanobind CONFIG REQUIRED PATHS "${NANOBIND_CMAKE_DIR}" NO_DEFAULT_PATH)
    endif()

    nanobind_add_module(mxvk_ext mxvk/src/mxvk_nanobind.cpp)
    target_link_libraries(mxvk_ext PRIVATE mxvk ${CMAKE_DL_LIBS})

    set(MXVK_PYTHON_INSTALL_DIR
        "${CMAKE_INSTALL_LIBDIR}/python${Python_VERSION_MAJOR}.${Python_VERSION_MINOR}/site-packages"
        CACHE STRING "Install directory for the MXVK Python module"
    )
    install(TARGETS mxvk_ext
        LIBRARY DESTINATION "${MXVK_PYTHON_INSTALL_DIR}"
        RUNTIME DESTINATION "${MXVK_PYTHON_INSTALL_DIR}"
    )
endif()

add_executable(mxmod2obj tools/mxmod2obj.cpp)
target_link_libraries(mxmod2obj PRIVATE mxvk)
mxvk_configure_windows_target(mxmod2obj)

if(EXAMPLES)
    message(STATUS "Examples ON")
    add_subdirectory(examples/skeleton)
    mxvk_configure_mingw_target(skeleton)
    add_subdirectory(examples/surface)
    mxvk_configure_mingw_target(surface)
    add_subdirectory(examples/stencil_surface)
    mxvk_configure_mingw_target(stencil_surface)
    add_subdirectory(examples/hello_world)
    mxvk_configure_mingw_target(hello_world)
    add_subdirectory(examples/headless)
    mxvk_configure_mingw_target(headless_example)
    if(TARGET mxwrite)
        add_subdirectory(examples/fill-pixel)
        mxvk_configure_mingw_target(fill_pixel)
    endif()
    add_subdirectory(examples/static_example)
    mxvk_configure_mingw_target(static_example)
    add_subdirectory(examples/stencil)
    mxvk_configure_mingw_target(stencil)
    add_subdirectory(examples/sprite_example)
    mxvk_configure_mingw_target(sprite_example)
    add_subdirectory(examples/3dmath)
    mxvk_configure_mingw_target(math3d)
    add_subdirectory(examples/3dmath_cube)
    mxvk_configure_mingw_target(math3d_cube)
    add_subdirectory(examples/3dmath_pong)
    mxvk_configure_mingw_target(math3d_pong)
    add_subdirectory(examples/3dmath_puzzle_drop)
    mxvk_configure_mingw_target(math3d_puzzle_drop)
    add_subdirectory(examples/3dmath_pyramid)
    mxvk_configure_mingw_target(math3d_pyramid)
    add_subdirectory(examples/3dmath_plg_loader)
    mxvk_configure_mingw_target(math3d_plg_loader)
    add_subdirectory(examples/3dmath_obj_loader)
    mxvk_configure_mingw_target(math3d_obj_loader)
    add_subdirectory(examples/3dmath_texture)
    mxvk_configure_mingw_target(math3d_texture)
    add_subdirectory(examples/3dmath_texture_array)
    mxvk_configure_mingw_target(math3d_texture_array)
    add_subdirectory(examples/sprite3d_example)
    mxvk_configure_mingw_target(sprite3d_example)
    add_subdirectory(examples/text_example)
    mxvk_configure_mingw_target(text_example)
    add_subdirectory(examples/text_map)
    mxvk_configure_mingw_target(text_map)
    add_subdirectory(examples/rain)
    mxvk_configure_mingw_target(rain)
    add_subdirectory(examples/model_example)
    mxvk_configure_mingw_target(model_example)
    add_subdirectory(examples/viewer)
    mxvk_configure_mingw_target(viewer)
    add_subdirectory(examples/dark)
    mxvk_configure_mingw_target(dark)
    add_subdirectory(examples/moon)
    mxvk_configure_mingw_target(moon)
    add_subdirectory(examples/starship)
    mxvk_configure_mingw_target(starship)
    add_subdirectory(examples/starfield)
    mxvk_configure_mingw_target(starfield)
    add_subdirectory(examples/pointsprite)
    mxvk_configure_mingw_target(pointsprite)
    add_subdirectory(examples/fireworks)
    mxvk_configure_mingw_target(fireworks)
    add_subdirectory(examples/fire)
    mxvk_configure_mingw_target(fire)
    add_subdirectory(examples/planet)
    mxvk_configure_mingw_target(planet)
    add_subdirectory(examples/tux_example)
    mxvk_configure_mingw_target(tux_example)
    add_subdirectory(examples/glitch_cube)
    mxvk_configure_mingw_target(glitch_cube)
    add_subdirectory(examples/asteroids)
    mxvk_configure_mingw_target(asteroids)
    add_subdirectory(examples/asteroids3d)
    mxvk_configure_mingw_target(asteroids3d)
    add_subdirectory(examples/asteroids-net)
    mxvk_configure_mingw_target(asteroids-net)
    add_subdirectory(examples/defender)
    mxvk_configure_mingw_target(defender)
    add_subdirectory(examples/pong)
    mxvk_configure_mingw_target(pong)
    add_subdirectory(examples/breakout)
    mxvk_configure_mingw_target(breakout)
    add_subdirectory(examples/tetris)
    mxvk_configure_mingw_target(tetris)
    add_subdirectory(examples/puzzle_drop)
    mxvk_configure_mingw_target(puzzle_drop)
    add_subdirectory(examples/mutatris)
    mxvk_configure_mingw_target(mutatris)
    add_subdirectory(examples/tictactoe)
    mxvk_configure_mingw_target(tictactoe)
    add_subdirectory(examples/knight)
    mxvk_configure_mingw_target(knight)
    add_subdirectory(examples/puzzle)
    mxvk_configure_mingw_target(puzzle)
    add_subdirectory(examples/pool_demo)
    mxvk_configure_mingw_target(Pool3D)
    if(FRACTAL_ZOOM)
        add_subdirectory(examples/fractal_zoom)
        mxvk_configure_mingw_target(fractal_zoom)
    endif()
    add_subdirectory(examples/masterpiece)
    mxvk_configure_mingw_target(masterpiece)
    add_subdirectory(examples/3dmath_masterpiece)
    mxvk_configure_mingw_target(math3d_masterpiece)
    add_subdirectory(examples/console_demo)
    mxvk_configure_mingw_target(console_demo)
    add_subdirectory(examples/postprocess)
    mxvk_configure_mingw_target(postprocess)
    add_subdirectory(examples/cfg_example)
    mxvk_configure_mingw_target(cfg_example)
    add_subdirectory(examples/matrix)
    mxvk_configure_mingw_target(matrix)
    add_subdirectory(examples/binary_matrix)
    mxvk_configure_mingw_target(binary_matrix)
    add_subdirectory(examples/walk)
    mxvk_configure_mingw_target(walk_example)
    add_subdirectory(examples/walk_post)
    mxvk_configure_mingw_target(walk_post)
    add_subdirectory(examples/bluesky)
    mxvk_configure_mingw_target(bluesky)
    if(CV)
        add_subdirectory(examples/compute_shader)
        mxvk_configure_mingw_target(compute_shader)
        add_subdirectory(examples/opencv_example)
        mxvk_configure_mingw_target(opencv_example)
        add_subdirectory(examples/shader_viewer)
        mxvk_configure_mingw_target(shader_viewer)
        add_subdirectory(examples/opencv_model)
        mxvk_configure_mingw_target(opencv_model)
    endif()

    file(GLOB mxvk_example_cmake_files "${CMAKE_CURRENT_SOURCE_DIR}/examples/*/CMakeLists.txt")
    foreach(mxvk_example_cmake_file IN LISTS mxvk_example_cmake_files)
        get_filename_component(mxvk_example_source_dir ${mxvk_example_cmake_file} DIRECTORY)
        file(RELATIVE_PATH mxvk_example_relative_dir "${CMAKE_CURRENT_SOURCE_DIR}/examples" ${mxvk_example_source_dir})
        set(mxvk_example_font_output_dir "${CMAKE_CURRENT_BINARY_DIR}/examples/${mxvk_example_relative_dir}/data")
        file(MAKE_DIRECTORY ${mxvk_example_font_output_dir})
        configure_file(${mxvk_DEFAULT_FONT} ${mxvk_example_font_output_dir}/default.ttf COPYONLY)
    endforeach()

    function(mxvk_copy_runtime_shaders target_name)
        if(NOT TARGET ${target_name})
            return()
        endif()

        get_target_property(target_runtime_dir ${target_name} RUNTIME_OUTPUT_DIRECTORY)
        if(NOT target_runtime_dir)
            get_target_property(target_runtime_dir ${target_name} BINARY_DIR)
        endif()

        if(NOT target_runtime_dir MATCHES "\\$<")
            file(MAKE_DIRECTORY ${target_runtime_dir}/data)
            configure_file(${mxvk_DEFAULT_FONT} ${target_runtime_dir}/data/default.ttf COPYONLY)
        endif()

        string(MAKE_C_IDENTIFIER "${target_name}" target_name_id)
        set(copy_target "mxvk_copy_runtime_shaders_${target_name_id}")

        set(copy_commands
            COMMAND ${CMAKE_COMMAND} -E make_directory ${target_runtime_dir}/data
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_VERTEX_SPV}
                ${target_runtime_dir}/data/sprite.vert.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_VERTEX_SPV}
                ${target_runtime_dir}/data/sprite_vert.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_FRAGMENT_SPV}
                ${target_runtime_dir}/data/sprite.frag.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_FRAGMENT_SPV}
                ${target_runtime_dir}/data/sprite_frag.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_TEXT_VERTEX_SPV}
                ${target_runtime_dir}/data/text.vert.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_TEXT_VERTEX_SPV}
                ${target_runtime_dir}/data/text_vert.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_TEXT_FRAGMENT_SPV}
                ${target_runtime_dir}/data/text.frag.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_TEXT_FRAGMENT_SPV}
                ${target_runtime_dir}/data/text_frag.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_SPRITE3D_VERTEX_SPV}
                ${target_runtime_dir}/data/sprite3d.vert.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_SPRITE3D_FRAGMENT_SPV}
                ${target_runtime_dir}/data/sprite3d.frag.spv
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${mxvk_DEFAULT_FONT}
                ${target_runtime_dir}/data/default.ttf
        )

        add_custom_target(${copy_target}
            ${copy_commands}
            COMMENT "Copying MXVK sprite/text runtime shaders to ${target_name} data directory"
            VERBATIM
        )
        add_dependencies(${copy_target} mxvk_shaders)
        if(TARGET ${target_name}_runtime_data)
            add_dependencies(${copy_target} ${target_name}_runtime_data)
        endif()
        add_dependencies(${target_name} ${copy_target})
    endfunction()

    set(mxvk_example_targets
        skeleton
        surface
        stencil_surface
        hello_world
        headless_example
        fill_pixel
        static_example
        stencil
        sprite_example
        math3d
        math3d_cube
        math3d_puzzle_drop
        math3d_pyramid
        math3d_texture
        math3d_texture_array
        sprite3d_example
        text_example
        text_map
        rain
        model_example
        viewer
        math3d_obj_loader
        dark
        moon
        starship
        starfield
        pointsprite
        fireworks
        fire
        planet
        tux_example
        glitch_cube
        asteroids
        asteroids3d
        asteroids-net
        defender
        pong
        breakout
        tetris
        puzzle_drop
        mutatris
        tictactoe
        knight
        puzzle
        Pool3D
        masterpiece
        math3d_masterpiece
        console_demo
        postprocess
        cfg_example
        matrix
        binary_matrix
        walk_example
        walk_post
    )
    if(FRACTAL_ZOOM)
        list(APPEND mxvk_example_targets fractal_zoom)
    endif()
    if(CV)
        list(APPEND mxvk_example_targets compute_shader opencv_example shader_viewer opencv_model)
    endif()

    foreach(example_target IN LISTS mxvk_example_targets)
        mxvk_copy_runtime_shaders(${example_target})
    endforeach()

    function(mxvk_install_example target_name)
        if(NOT TARGET ${target_name})
            return()
        endif()

        get_target_property(target_type ${target_name} TYPE)
        if(NOT target_type STREQUAL "EXECUTABLE")
            return()
        endif()

        get_target_property(target_binary_dir ${target_name} BINARY_DIR)
        get_target_property(target_output_name ${target_name} OUTPUT_NAME)
        if(NOT target_output_name OR target_output_name MATCHES "-NOTFOUND$")
            set(target_output_name ${target_name})
        endif()
        get_target_property(target_install_name ${target_name} MXVK_INSTALL_NAME)
        if(NOT target_install_name OR target_install_name MATCHES "-NOTFOUND$")
            set(target_install_name ${target_name})
        endif()

        if(NOT UNIX OR APPLE)
            install(TARGETS ${target_name}
                RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}/${target_install_name}
                BUNDLE DESTINATION ${CMAKE_INSTALL_BINDIR}/${target_install_name}
            )
            install(DIRECTORY ${target_binary_dir}/data/
                DESTINATION ${CMAKE_INSTALL_BINDIR}/${target_install_name}/data
                OPTIONAL
            )
            install(DIRECTORY ${target_binary_dir}/shaders/
                DESTINATION ${CMAKE_INSTALL_BINDIR}/${target_install_name}/shaders
                OPTIONAL
            )
            return()
        endif()

        if(IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}")
            set(MXVK_EXAMPLE_SCRIPT_TO_PREFIX ".")
            set(MXVK_EXAMPLE_BINARY_PATH "${CMAKE_INSTALL_FULL_LIBEXECDIR}/${target_install_name}/${target_output_name}")
            set(MXVK_EXAMPLE_ASSET_PATH "${CMAKE_INSTALL_FULL_DATADIR}/mxvk/examples/${target_install_name}")
        else()
            file(RELATIVE_PATH MXVK_EXAMPLE_SCRIPT_TO_PREFIX "/${CMAKE_INSTALL_BINDIR}" "/")
            if(MXVK_EXAMPLE_SCRIPT_TO_PREFIX STREQUAL "")
                set(MXVK_EXAMPLE_SCRIPT_TO_PREFIX ".")
            endif()

            if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBEXECDIR}")
                set(MXVK_EXAMPLE_BINARY_PATH "${CMAKE_INSTALL_LIBEXECDIR}/${target_install_name}/${target_output_name}")
            else()
                set(MXVK_EXAMPLE_BINARY_PATH "\${prefix}/${CMAKE_INSTALL_LIBEXECDIR}/${target_install_name}/${target_output_name}")
            endif()

            if(IS_ABSOLUTE "${CMAKE_INSTALL_DATADIR}")
                set(MXVK_EXAMPLE_ASSET_PATH "${CMAKE_INSTALL_DATADIR}/mxvk/examples/${target_install_name}")
            else()
                set(MXVK_EXAMPLE_ASSET_PATH "\${prefix}/${CMAKE_INSTALL_DATADIR}/mxvk/examples/${target_install_name}")
            endif()
        endif()

        set(MXVK_EXAMPLE_LAUNCHER "${CMAKE_CURRENT_BINARY_DIR}/example-launchers/${target_install_name}")
        configure_file(
            ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mxvk-example-launcher.in
            ${MXVK_EXAMPLE_LAUNCHER}
            @ONLY
        )

        install(TARGETS ${target_name}
            RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/${target_install_name}
        )
        install(PROGRAMS ${MXVK_EXAMPLE_LAUNCHER}
            DESTINATION ${CMAKE_INSTALL_BINDIR}
            RENAME ${target_install_name}
        )
        install(DIRECTORY ${target_binary_dir}/data/
            DESTINATION ${CMAKE_INSTALL_DATADIR}/mxvk/examples/${target_install_name}/data
            OPTIONAL
        )
        install(DIRECTORY ${target_binary_dir}/shaders/
            DESTINATION ${CMAKE_INSTALL_DATADIR}/mxvk/examples/${target_install_name}/shaders
            OPTIONAL
        )
    endfunction()

    set(mxvk_generic_install_targets ${mxvk_example_targets})
    list(APPEND mxvk_generic_install_targets bluesky)
    list(REMOVE_ITEM mxvk_generic_install_targets rain asteroids3d asteroids-net mutatris)
    list(REMOVE_DUPLICATES mxvk_generic_install_targets)
    foreach(example_target IN LISTS mxvk_generic_install_targets)
        mxvk_install_example(${example_target})
    endforeach()

    set(mxvk_installed_application_targets ${mxvk_generic_install_targets})
    list(APPEND mxvk_installed_application_targets asteroids3d asteroids-net mutatris)
    list(REMOVE_ITEM mxvk_installed_application_targets math3d_obj_loader)
    list(REMOVE_DUPLICATES mxvk_installed_application_targets)

    if(WIN32)
        foreach(example_target IN LISTS mxvk_installed_application_targets)
            if(NOT TARGET ${example_target} OR example_target STREQUAL "asteroids3d" OR example_target STREQUAL "asteroids-net")
                continue()
            endif()

            set(MXVK_EXAMPLE_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/examples/icons/${example_target}.ico")
            if(NOT EXISTS "${MXVK_EXAMPLE_ICON_PATH}")
                message(STATUS "Skipping Windows icon for ${example_target}: ${MXVK_EXAMPLE_ICON_PATH} is missing")
                continue()
            endif()

            set(MXVK_EXAMPLE_RESOURCE_FILE "${CMAKE_CURRENT_BINARY_DIR}/example-resources/${example_target}.rc")
            configure_file(
                ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mxvk-example-icon.rc.in
                ${MXVK_EXAMPLE_RESOURCE_FILE}
                @ONLY
            )
            target_sources(${example_target} PRIVATE ${MXVK_EXAMPLE_RESOURCE_FILE})
        endforeach()
    endif()

    if(UNIX AND NOT APPLE)
        set(MXVK_INSTALLED_APPLICATION_TARGETS)
        foreach(example_target IN LISTS mxvk_generic_install_targets)
            if(NOT TARGET ${example_target} OR example_target STREQUAL "math3d_obj_loader")
                continue()
            endif()

            set(mxvk_example_icon "${CMAKE_CURRENT_SOURCE_DIR}/examples/icons/${example_target}.png")
            set(mxvk_example_icon_256 "${CMAKE_CURRENT_SOURCE_DIR}/examples/icons/${example_target}-256.png")
            if(EXISTS "${mxvk_example_icon}" AND EXISTS "${mxvk_example_icon_256}")
                set(MXVK_EXAMPLE_DESKTOP_ID ${example_target})
                string(REPLACE "_" " " MXVK_EXAMPLE_DISPLAY_NAME ${example_target})
                set(MXVK_EXAMPLE_DESKTOP_FILE "${CMAKE_CURRENT_BINARY_DIR}/example-desktop/${example_target}.desktop")
                configure_file(
                    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mxvk-example.desktop.in
                    ${MXVK_EXAMPLE_DESKTOP_FILE}
                    @ONLY
                )
                list(APPEND MXVK_INSTALLED_APPLICATION_TARGETS ${example_target})
            else()
                message(STATUS "Skipping XDG desktop integration for ${example_target}: required PNG icons are missing")
            endif()
        endforeach()
        configure_file(
            ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mxvk-install-user-desktop.cmake.in
            ${CMAKE_CURRENT_BINARY_DIR}/mxvk-install-user-desktop.cmake
            @ONLY
        )
        install(SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/mxvk-install-user-desktop.cmake)
    endif()
else()
    message(STATUS "Examples OFF")
endif()
set(MXVK_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/mxvk")

install(TARGETS mxvk
    EXPORT mxvkTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(TARGETS mxmod2obj
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/mxvk/include/mxvk
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(FILES
    ${mxvk_VERTEX_SPV}
    ${mxvk_FRAGMENT_SPV}
    ${mxvk_TEXT_VERTEX_SPV}
    ${mxvk_TEXT_FRAGMENT_SPV}
    ${mxvk_SPRITE3D_VERTEX_SPV}
    ${mxvk_SPRITE3D_FRAGMENT_SPV}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/mxvk/shaders
)

install(FILES
    ${mxvk_VERSION_HEADER_OUTPUT}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/mxvk
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/mxvkConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mxvkConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/mxvkConfig.cmake
    INSTALL_DESTINATION ${MXVK_INSTALL_CMAKEDIR}
)

install(EXPORT mxvkTargets
    FILE mxvkTargets.cmake
    NAMESPACE mxvk::
    DESTINATION ${MXVK_INSTALL_CMAKEDIR}
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/mxvkConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/mxvkConfigVersion.cmake
    DESTINATION ${MXVK_INSTALL_CMAKEDIR}
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/cmake_uninstall.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
    IMMEDIATE
    @ONLY
)

add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
)
