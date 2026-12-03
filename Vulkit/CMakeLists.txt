cmake_minimum_required(VERSION 3.29)
project(VulKit LANGUAGES CXX)
find_package(Vulkan 1.4.335 REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_path(STB_INCLUDE_DIR NAMES stb_image.h REQUIRED)
find_path(TINYOBJLOADER_INCLUDE_DIR NAMES tiny_obj_loader.h REQUIRED)

find_program(SLANGC_EXECUTABLE
    NAMES slangc
    HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
    DOC "Path to the Slang shader compiler (slangc)"
    REQUIRED
)

# Compile both entry points into one SPIR-V module, as in the tutorial.
function(add_slang_shader_target TARGET)
    cmake_parse_arguments(PARSE_ARGV 1 SHADER "" "OUTPUT" "SOURCES")
    if(NOT SHADER_SOURCES OR NOT SHADER_OUTPUT)
        message(FATAL_ERROR "add_slang_shader_target requires SOURCES and OUTPUT")
    endif()

    get_filename_component(OUTPUT_DIR "${SHADER_OUTPUT}" DIRECTORY)
    add_custom_command(
        OUTPUT "${SHADER_OUTPUT}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${OUTPUT_DIR}"
        COMMAND "${SLANGC_EXECUTABLE}" ${SHADER_SOURCES}
            -target spirv -profile spirv_1_4 -emit-spirv-directly
            -fvk-use-entrypoint-name -entry vertMain -entry fragMain
            -o "${SHADER_OUTPUT}"
        DEPENDS ${SHADER_SOURCES} "${SLANGC_EXECUTABLE}"
        COMMENT "Compiling Slang shaders for ${TARGET}"
        VERBATIM
    )
    add_custom_target(${TARGET} DEPENDS "${SHADER_OUTPUT}")
endfunction()

add_slang_shader_target(VulKitShaders
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/shader.slang"
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shaders/slang.spv"
)

add_executable(VulKit main.cpp DescriptorSets.cpp GraphicsPipeline.cpp Renderer.cpp RenderPass.cpp SwapChain.cpp VulkanDevice.cpp Window.cpp)
add_dependencies(VulKit VulKitShaders)
target_compile_features(VulKit PRIVATE cxx_std_20)
target_include_directories(VulKit PRIVATE "${STB_INCLUDE_DIR}" "${TINYOBJLOADER_INCLUDE_DIR}")
target_link_libraries(VulKit PRIVATE Vulkan::Vulkan glfw glm::glm)

# Keep debug symbols in the object files to avoid the compiler PDB server.
if(MSVC AND NOT DEFINED CMAKE_MSVC_DEBUG_INFORMATION_FORMAT)
    set_property(TARGET VulKit PROPERTY MSVC_DEBUG_INFORMATION_FORMAT
        "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
endif()

# readFile("shaders/slang.spv") is relative to the process working directory.
set_target_properties(VulKit PROPERTIES
    CXX_EXTENSIONS OFF
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
)
