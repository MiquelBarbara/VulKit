#pragma once
#include "Buffer.h"
#include <cstdint>
#include <utility>

class Mesh {
public:
    Mesh(Buffer&& vertexBuffer, Buffer&& indexBuffer, uint32_t indexCount, vk::IndexType indexType)
        : vertexBuffer(std::move(vertexBuffer)),
          indexBuffer(std::move(indexBuffer)),
          indexCount(indexCount),
          indexType(indexType)
    {
    }

    vk::Buffer getVertexBuffer() const { return vertexBuffer.getBuffer(); }
    vk::Buffer getIndexBuffer() const { return indexBuffer.getBuffer(); }
    uint32_t getIndexCount() const { return indexCount; }
    vk::IndexType getIndexType() const { return indexType; }

private:
    Buffer vertexBuffer;
    Buffer indexBuffer;
    uint32_t indexCount;    
    vk::IndexType indexType;
};
