#pragma once
#include "VulkanCommon.h"
#include "Vertex.h"

class Mesh
{
public:
	std::vector<uint32_t> getIndices() const { return indices; }
private:
	std::vector<Vertex>    vertices;
	std::vector<uint32_t>  indices;
	vk::raii::Buffer       vertexBuffer = nullptr;
	vk::raii::DeviceMemory vertexBufferMemory = nullptr;
	vk::raii::Buffer       indexBuffer = nullptr;
	vk::raii::DeviceMemory indexBufferMemory = nullptr;
};