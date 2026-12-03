#pragma once
#include "Texture.h"
#include "VulkanCommon.h"
#include "VulkanDevice.h"
#include <span>
#include <vector>

class SwapChain {
public:
    SwapChain(Device& gpu, vk::Extent2D framebufferExtent);

    const vk::raii::SwapchainKHR& getSwapChain() const { return swapChain; }
    vk::Extent2D getSwapChainExtent() const { return extent; }
    vk::SurfaceFormatKHR getSwapChainSurfaceFormat() const { return surfaceFormat; }
    std::span<const Texture> getTextures() const { return textures; }
    const vk::raii::Semaphore& getRenderFinishedSemaphore(std::uint32_t imageIndex) const
    {
        return renderFinishedSemaphores[imageIndex];
    }

private:
    void createSwapChain(vk::Extent2D framebufferExtent);

    uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities);
    vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats);
    vk::PresentModeKHR chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const& availablePresentModes);
    vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities, vk::Extent2D framebufferExtent);

    Device& gpu;

    vk::raii::SwapchainKHR swapChain = nullptr;
    vk::Extent2D extent;
    vk::SurfaceFormatKHR surfaceFormat;
    std::vector<Texture> textures;
    std::vector<vk::raii::Semaphore> renderFinishedSemaphores;
};
