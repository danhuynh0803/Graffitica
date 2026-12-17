cmake_minimum_required(VERSION 3.16)
project(graffitica LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 23)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
endif()

# Set all libs to be static
option(BUILD_SHARED_LIBS "Build dependencies as static libraries" OFF)

# vcpkg must be selected before project() by the user (for example with
# -DCMAKE_TOOLCHAIN_FILE=...). Do not force the bundled Windows-oriented
# toolchain on macOS.

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(TO_CMAKE_PATH "${PROJECT_BINARY_DIR}/CMakeLists.txt" LOC_PATH)
if (EXISTS "${LOC_PATH}")
  message(FATAL_ERROR "build must be out of source")
endif()

# TODO clean up and split cmakelists between modules later
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp" "src/*.h")

# The D3D12 implementation is Windows-only. Keep its files out of the
# macOS target while retaining the complete implementation on Windows.
if(APPLE)
    list(FILTER SOURCES EXCLUDE REGEX "/rhi/d3d12/")
else()
    list(FILTER SOURCES EXCLUDE REGEX "/rhi/metal/")
endif()

    foreach(SOURCE_FILE ${SOURCES})
        # Extract the relative path from the source directory
        string(REPLACE "${CMAKE_SOURCE_DIR}/src/" "" RELATIVE_PATH "${SOURCE_FILE}")

        # Extract the directory part of the relative path
        get_filename_component(DIR_NAME "${RELATIVE_PATH}" DIRECTORY)

        # Replace slashes with backslashes for Visual Studio folder structure
        string(REPLACE "/" "\\" VS_FOLDER "${DIR_NAME}")

        # Group the file into the corresponding Visual Studio folder
        source_group("${VS_FOLDER}" FILES "${SOURCE_FILE}")
    endforeach()

add_executable(${PROJECT_NAME}
    ${SOURCES}
)

if(APPLE)
    target_sources(${PROJECT_NAME} PRIVATE
        src/runtime/rhi/metal/metal_rhi.mm
        src/runtime/rhi/metal/metal_graphics_context.mm)
    set_source_files_properties(
        src/runtime/rhi/metal/metal_rhi.mm
        src/runtime/rhi/metal/metal_graphics_context.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

    set(GRAFFITICA_METAL_CPP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/metal-cpp" CACHE PATH
        "Path to the Apple metal-cpp submodule")
    if(NOT GRAFFITICA_METAL_CPP_ROOT)
        set(GRAFFITICA_METAL_CPP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/metal-cpp" CACHE PATH
            "Path to the Apple metal-cpp submodule" FORCE)
    endif()
    if(NOT EXISTS "${GRAFFITICA_METAL_CPP_ROOT}/Metal/Metal.hpp")
        message(FATAL_ERROR
            "metal-cpp headers were not found in external/metal-cpp. Initialize the git submodule before configuring.")
    endif()
    target_include_directories(${PROJECT_NAME} PRIVATE "${GRAFFITICA_METAL_CPP_ROOT}")
endif()

#file(GLOB_RECURSE SOURCES "src/*.hlsl")
#
#    foreach(SOURCE_FILE ${SOURCES})
#        # Extract the relative path from the source directory
#        string(REPLACE "${CMAKE_SOURCE_DIR}/src/" "" RELATIVE_PATH "${SOURCE_FILE}")
#
#        # Extract the directory part of the relative path
#        get_filename_component(DIR_NAME "${RELATIVE_PATH}" DIRECTORY)
#
#        # Replace slashes with backslashes for Visual Studio folder structure
#        string(REPLACE "/" "\\" VS_FOLDER "${DIR_NAME}")
#
#        # Group the file into the corresponding Visual Studio folder
#        source_group("${VS_FOLDER}" FILES "${SOURCE_FILE}")
#
#        # Disable Visual Studio's automatic HLSL compilation
#        set_source_files_properties(${SHADER} PROPERTIES
#            VS_TOOL_OVERRIDE "None"
#            HEADER_FILE_ONLY TRUE
#        )
#    endforeach()
#)


# Allow for VS cpu instrumentation
if (MSVC)
    set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS "/PROFILE")
endif()

# Link the Vulkan loader on macOS and select the KosmicKrisp ICD at runtime.
# Keep the platform-specific shader tools as requirements only where the
# current shader build uses them.
if(APPLE)
    # The SDK's setup-env.sh exports VULKAN_SDK, but make the usual per-user
    # installation work even when CMake is launched without that environment.
    if(NOT DEFINED Vulkan_ROOT AND NOT "$ENV{VULKAN_SDK}" STREQUAL "")
        set(Vulkan_ROOT "$ENV{VULKAN_SDK}")
    endif()

    if(NOT Vulkan_ROOT)
        file(GLOB _VULKAN_SDK_ROOTS LIST_DIRECTORIES TRUE
            "$ENV{HOME}/VulkanSDK/*/macOS")
        list(SORT _VULKAN_SDK_ROOTS COMPARE NATURAL ORDER DESCENDING)
        if(_VULKAN_SDK_ROOTS)
            list(GET _VULKAN_SDK_ROOTS 0 Vulkan_ROOT)
        endif()
    endif()

    find_package(Vulkan 1.4 REQUIRED)
    set(SLANG_INCLUDE_DIR "${Vulkan_ROOT}/include")
    set(SLANG_LIB_DIR "${Vulkan_ROOT}/lib")
else()
    find_package(Vulkan REQUIRED COMPONENTS glslc shaderc_combined dxc)
endif()

find_path(VMA_INCLUDE_DIR
    NAMES vk_mem_alloc.h
    HINTS
        ${Vulkan_INCLUDE_DIRS}
        ${Vulkan_INCLUDE_DIR}
        "${Vulkan_ROOT}/include"
        "$ENV{VULKAN_SDK}/include"
        "$ENV{VULKAN_SDK}/Include"
    PATH_SUFFIXES vma
)
if(NOT VMA_INCLUDE_DIR)
    message(FATAL_ERROR "Could not find vk_mem_alloc.h. Install VMA with the Vulkan SDK or set VMA_INCLUDE_DIR.")
endif()

# Point to your Vulkan SDK installation
#set(VULKAN_SDK $ENV{VULKAN_SDK})

target_include_directories(${PROJECT_NAME} PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime"
    "${SDL3_Headers}"
    Tracy::TracyClient
)
target_include_directories(${PROJECT_NAME} PRIVATE "${VMA_INCLUDE_DIR}")

if(APPLE)
    target_include_directories(${PROJECT_NAME} PRIVATE "${SLANG_INCLUDE_DIR}")
    target_link_directories(${PROJECT_NAME} PRIVATE "${SLANG_LIB_DIR}")
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE Vulkan::Vulkan)
target_compile_definitions(${PROJECT_NAME} PRIVATE GRAFFITICA_HAS_VULKAN=1)

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(GRAFFITICA_VULKAN_DRIVER "KosmicKrisp" CACHE STRING
        "Vulkan implementation to run on macOS (KosmicKrisp or MoltenVK)")
    set_property(CACHE GRAFFITICA_VULKAN_DRIVER PROPERTY STRINGS KosmicKrisp MoltenVK)

    set(GRAFFITICA_KOSMICKRISP_ICD "" CACHE FILEPATH
        "Path to the Vulkan SDK libkosmickrisp_icd.json manifest")
    set(GRAFFITICA_MOLTENVK_ICD "" CACHE FILEPATH
        "Path to the Vulkan SDK MoltenVK_icd.json manifest")

    if(NOT GRAFFITICA_KOSMICKRISP_ICD)
        find_file(GRAFFITICA_KOSMICKRISP_ICD_FOUND
            NAMES libkosmickrisp_icd.json
            HINTS
                "${Vulkan_ROOT}/share/vulkan/icd.d"
                "$ENV{VULKAN_SDK}/share/vulkan/icd.d"
                "$ENV{VULKAN_SDK}/macOS/share/vulkan/icd.d"
                "/usr/local/share/vulkan/icd.d"
        )
        if(GRAFFITICA_KOSMICKRISP_ICD_FOUND)
            set(GRAFFITICA_KOSMICKRISP_ICD
                "${GRAFFITICA_KOSMICKRISP_ICD_FOUND}" CACHE FILEPATH
                "Path to the Vulkan SDK libkosmickrisp_icd.json manifest" FORCE)
        endif()
    endif()

    if(NOT GRAFFITICA_MOLTENVK_ICD)
        find_file(GRAFFITICA_MOLTENVK_ICD_FOUND
            NAMES MoltenVK_icd.json
            HINTS
                "${Vulkan_ROOT}/share/vulkan/icd.d"
                "$ENV{VULKAN_SDK}/share/vulkan/icd.d"
                "$ENV{VULKAN_SDK}/macOS/share/vulkan/icd.d"
                "/usr/local/share/vulkan/icd.d"
        )
        if(GRAFFITICA_MOLTENVK_ICD_FOUND)
            set(GRAFFITICA_MOLTENVK_ICD
                "${GRAFFITICA_MOLTENVK_ICD_FOUND}" CACHE FILEPATH
                "Path to the Vulkan SDK MoltenVK_icd.json manifest" FORCE)
        endif()
    endif()

    if(GRAFFITICA_VULKAN_DRIVER STREQUAL "KosmicKrisp")
        set(_GRAFFITICA_SELECTED_ICD "${GRAFFITICA_KOSMICKRISP_ICD}")
        set(_GRAFFITICA_SELECTED_ICD_NAME "KosmicKrisp")
    elseif(GRAFFITICA_VULKAN_DRIVER STREQUAL "MoltenVK")
        set(_GRAFFITICA_SELECTED_ICD "${GRAFFITICA_MOLTENVK_ICD}")
        set(_GRAFFITICA_SELECTED_ICD_NAME "MoltenVK")
    else()
        message(FATAL_ERROR
            "Unsupported GRAFFITICA_VULKAN_DRIVER='${GRAFFITICA_VULKAN_DRIVER}'. Choose KosmicKrisp or MoltenVK.")
    endif()

    if(NOT _GRAFFITICA_SELECTED_ICD)
        message(FATAL_ERROR
            "Could not find the ${_GRAFFITICA_SELECTED_ICD_NAME} ICD manifest. Set VULKAN_SDK or the matching GRAFFITICA_*_ICD cache variable directly.")
    endif()

    add_custom_target(run_vulkan
        COMMAND ${CMAKE_COMMAND} -E env
            "VK_DRIVER_FILES=${_GRAFFITICA_SELECTED_ICD}"
            "$<TARGET_FILE:${PROJECT_NAME}>"
        DEPENDS ${PROJECT_NAME}
        USES_TERMINAL
        COMMENT "Running ${PROJECT_NAME} with ${_GRAFFITICA_SELECTED_ICD_NAME}"
        VERBATIM
    )

    if(GRAFFITICA_KOSMICKRISP_ICD)
        add_custom_target(run_kosmickrisp
            COMMAND ${CMAKE_COMMAND} -E env
                "VK_DRIVER_FILES=${GRAFFITICA_KOSMICKRISP_ICD}"
                "$<TARGET_FILE:${PROJECT_NAME}>"
            DEPENDS ${PROJECT_NAME}
            USES_TERMINAL
            COMMENT "Running ${PROJECT_NAME} with KosmicKrisp"
            VERBATIM
        )
    endif()

    if(GRAFFITICA_MOLTENVK_ICD)
        add_custom_target(run_moltenvk
            COMMAND ${CMAKE_COMMAND} -E env
                "VK_DRIVER_FILES=${GRAFFITICA_MOLTENVK_ICD}"
                "$<TARGET_FILE:${PROJECT_NAME}>"
            DEPENDS ${PROJECT_NAME}
            USES_TERMINAL
            COMMENT "Running ${PROJECT_NAME} with MoltenVK"
            VERBATIM
        )
    endif()

    if(CMAKE_GENERATOR STREQUAL "Xcode")
        set_property(TARGET ${PROJECT_NAME} PROPERTY XCODE_GENERATE_SCHEME TRUE)
        set_property(TARGET ${PROJECT_NAME} PROPERTY XCODE_SCHEME_ENVIRONMENT
            "VK_DRIVER_FILES=${_GRAFFITICA_SELECTED_ICD}")
        set_property(TARGET ${PROJECT_NAME} PROPERTY XCODE_SCHEME_ARGUMENTS
            "-rhi=vulkan")
    endif()
endif()

#find_package(directx-headers CONFIG REQUIRED)
#find_package(directx12-agility CONFIG REQUIRED)

# Vulkan SDK root
if(WIN32)
set(VULKAN_SDK $ENV{VULKAN_SDK})

# Slang paths inside Vulkan SDK
set(VULKAN_INCLUDE_DIR "${VULKAN_SDK}/Include/")
set(VULKAN_LIB_DIR  "${VULKAN_SDK}/Lib")

target_include_directories(graffitica PRIVATE ${VULKAN_INCLUDE_DIR})
target_link_directories(graffitica PRIVATE ${VULKAN_LIB_DIR})
endif()

#find_package(directx-headers CONFIG REQUIRED)
#find_package(directx12-agility CONFIG REQUIRED)

target_link_libraries(${PROJECT_NAME} PRIVATE
    SDL3::SDL3
    #Microsoft::DirectX12-Agility

    xxHash::xxhash

    fastgltf

    Tracy::TracyClient
)

if(NOT APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        Vulkan::shaderc_combined
    )
else()
    target_compile_definitions(${PROJECT_NAME} PRIVATE GRAFFITICA_METAL=1)
endif()
target_link_libraries(${PROJECT_NAME} PRIVATE slang slang-compiler)
target_compile_definitions(${PROJECT_NAME} PRIVATE GRAFFITICA_HAS_SLANG=1)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        d3d12 dxgi dxguid d3dcompiler Microsoft::DirectX-Headers)
endif()

if(APPLE)
    # metal-cpp is header-only; its Foundation, Metal, and QuartzCore
    # implementations resolve symbols from these Apple frameworks.
    find_library(GRAFFITICA_FOUNDATION_FRAMEWORK Foundation REQUIRED)
    find_library(GRAFFITICA_METAL_FRAMEWORK Metal REQUIRED)
    find_library(GRAFFITICA_QUARTZCORE_FRAMEWORK QuartzCore REQUIRED)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ${GRAFFITICA_FOUNDATION_FRAMEWORK}
        ${GRAFFITICA_METAL_FRAMEWORK}
        ${GRAFFITICA_QUARTZCORE_FRAMEWORK})
endif()

if(TARGET Microsoft::DirectX12-Agility)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${PROJECT_NAME}>/D3D12"
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_PROPERTY:Microsoft::DirectX12-Core,IMPORTED_LOCATION_RELEASE> $<TARGET_FILE_DIR:${PROJECT_NAME}>/D3D12
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_PROPERTY:Microsoft::DirectX12-Layers,IMPORTED_LOCATION_DEBUG> $<TARGET_FILE_DIR:${PROJECT_NAME}>/D3D12
    )
endif()


target_compile_definitions(${PROJECT_NAME} PRIVATE
    NOMINMAX
)

target_compile_options(${PROJECT_NAME} PRIVATE
    #$<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
    $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra -Werror>
    $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Werror>
)

# OpenMP
if(APPLE)
    # AppleClang does not ship OpenMP runtime support by default. The current
    # CPU rasterizer remains usable without OpenMP on macOS.
    find_package(OpenMP QUIET)
else()
    find_package(OpenMP REQUIRED)
endif()
if (OPENMP_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE OpenMP::OpenMP_CXX)
    target_compile_options(${PROJECT_NAME} PRIVATE
        ${OpenMP_CXX_FLAGS} # Or OpenMP_C_FLAGS, OpenMP_Fortran_FLAGS
    )
endif()

#find_package(directx12-agility CONFIG REQUIRED)

add_subdirectory(external)
add_subdirectory(test)
add_subdirectory(src/shaders)
add_dependencies(${PROJECT_NAME} CompileShaders)

add_dependencies(${PROJECT_NAME} CopyShaders)


