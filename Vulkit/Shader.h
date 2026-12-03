#pragma once
#include "VulkanCommon.h"
#include <utility>

class Shader {
public:
    explicit Shader(vk::raii::ShaderModule&& module) : module(std::move(module)) {}

    vk::ShaderModule GetShaderModule() const { return *module; }

private:
    vk::raii::ShaderModule module;
};
