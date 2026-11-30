#pragma once
#include "VulkanCommon.h"
#include <fstream>

// Shader resource
class Shader {
private:
    vk::ShaderModule shaderModule;
    vk::ShaderStageFlagBits stage;

public:
    Shader(vk::ShaderStageFlagBits shaderStage): stage(shaderStage) {
    }

    ~Shader() {

    }

    bool Load() {
        // Determine file extension based on shader stage
        std::string extension;
        switch (stage) {
        case vk::ShaderStageFlagBits::eVertex: extension = ".vert"; break;
        case vk::ShaderStageFlagBits::eFragment: extension = ".frag"; break;
        case vk::ShaderStageFlagBits::eCompute: extension = ".comp"; break;
        default: return false;
        }

        // Load shader from file
        std::string filePath = "shaders/" + extension + ".spv";

        // Read shader code
        std::vector<char> shaderCode;
        if (!ReadFile(filePath, shaderCode)) {
            return false;
        }

        // Create shader module
        CreateShaderModule(shaderCode);

        return true;
    }

    // Getters for Vulkan resources
    vk::ShaderModule GetShaderModule() const { return shaderModule; }
    vk::ShaderStageFlagBits GetStage() const { return stage; }

private:
    bool ReadFile(const std::string& filePath, std::vector<char>& buffer) {
        std::ifstream file(filePath, std::ios::ate | std::ios::binary);

        if (!file.is_open()) {
            throw std::runtime_error("failed to open file!");
        }
        std::vector<char> buffer(file.tellg());
        file.seekg(0, std::ios::beg);
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        file.close();

        return true;
    }

    void CreateShaderModule(const std::vector<char>& code) {
        vk::ShaderModuleCreateInfo createInfo{ .codeSize = code.size() * sizeof(char), .pCode = reinterpret_cast<const uint32_t*>(code.data()) };
        vk::raii::ShaderModule shaderModule{ device, createInfo };
        this->shaderModule = shaderModule;
    }

    vk::Device GetDevice() {
        // Get device from somewhere (e.g., singleton or parameter)
        // ...
        return vk::Device(); // Placeholder
    }
};