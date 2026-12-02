#pragma once
#include "VulkanCommon.h"
#include "VulkanDevice.h"

class SwapChain {
public:
    SwapChain(Device& gpu, GLFWwindow* window);

    const vk::raii::SwapchainKHR& getSwapChain() const { return swapChain; }
    vk::Extent2D getSwapChainExtent() const { return extent; }
    vk::SurfaceFormatKHR getSwapChainSurfaceFormat() const { return surfaceFormat; }

private:
    void createSwapChain();

    uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities);
    vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats);
    vk::PresentModeKHR chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const& availablePresentModes);
    vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities);

    Device& gpu;
	GLFWwindow* window;

    vk::raii::SwapchainKHR swapChain = nullptr;
    vk::Extent2D extent;
    vk::SurfaceFormatKHR surfaceFormat;
};
