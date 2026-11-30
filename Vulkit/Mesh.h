#pragma once
#include "VulkanCommon.h"
#include "Vertex.h"

// Mesh resource
class Mesh {
private:
    // Vertex data management - stores per-vertex attributes like position, normal, UV coordinates
    vk::Buffer vertexBuffer;                // GPU buffer containing vertex attribute data
    vk::DeviceMemory vertexBufferMemory;    // GPU memory backing the vertex buffer
    vk::DeviceSize vertexBufferOffset;      // Offset within the memory allocation for vertex buffer
    uint32_t vertexCount = 0;               // Number of vertices in this mesh

    // Index data management - defines triangle connectivity using vertex indices
    vk::Buffer indexBuffer;                 // GPU buffer containing triangle index data
    vk::DeviceMemory indexBufferMemory;     // GPU memory backing the index buffer
    vk::DeviceSize indexBufferOffset;       // Offset within the memory allocation for index buffer
    uint32_t indexCount = 0;                // Number of indices in this mesh (typically 3 per triangle)

public:
    explicit Mesh() {}

    ~Mesh() {
        //Unload();                           // Ensure GPU resources are cleaned up
    }
};