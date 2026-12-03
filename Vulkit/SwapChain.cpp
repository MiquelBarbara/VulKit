#include "SwapChain.h"
#include <algorithm>
#include <cassert>
#include <limits>

SwapChain::SwapChain(Device& gpu, vk::Extent2D framebufferExtent) : gpu(gpu) {
    createSwapChain(framebufferExtent);

    const auto images = swapChain.getImages();
    textures.reserve(images.size());
    renderFinishedSemaphores.reserve(images.size());
    for (vk::Image image : images)
    {
        textures.emplace_back(image, gpu.createImageView(image, surfaceFormat.format, vk::ImageAspectFlagBits::eColor, 1));
        renderFinishedSemaphores.emplace_back(gpu.Logic(), vk::SemaphoreCreateInfo{});
    }
}

uint32_t SwapChain::chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities)
{
    auto minImageCount = std::max(3u, surfaceCapabilities.minImageCount);
    if ((0 < surfaceCapabilities.maxImageCount) && (surfaceCapabilities.maxImageCount < minImageCount))
    {
        minImageCount = surfaceCapabilities.maxImageCount;
    }
    return minImageCount;
}

vk::SurfaceFormatKHR SwapChain::chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats)
{
    const auto formatIt = std::ranges::find_if(
        availableFormats,
        [](const auto& format) { return format.format == vk::Format::eB8G8R8A8Srgb && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear; });
    return formatIt != availableFormats.end() ? *formatIt : availableFormats[0];
}

vk::PresentModeKHR SwapChain::chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const& availablePresentModes)
{
    assert(std::ranges::any_of(availablePresentModes, [](auto presentMode) { return presentMode == vk::PresentModeKHR::eFifo; }));
    return std::ranges::any_of(availablePresentModes,
        [](const vk::PresentModeKHR value) { return vk::PresentModeKHR::eMailbox == value; }) ?
        vk::PresentModeKHR::eMailbox :
        vk::PresentModeKHR::eFifo;
}

vk::Extent2D SwapChain::chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities, vk::Extent2D framebufferExtent)
{
    // currentExtent is only set to the special "undefined" value described above
    // when the window manager lets us choose the extent ourselves; any other value
    // means the surface already dictates a fixed extent that we must use as-is.
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
    {
        return capabilities.currentExtent;
    }
    return {
        std::clamp(framebufferExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
        std::clamp(framebufferExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
    };
}

void SwapChain::createSwapChain(vk::Extent2D framebufferExtent)
{
    vk::SurfaceCapabilitiesKHR surfaceCapabilities = gpu.Physical().getSurfaceCapabilitiesKHR(gpu.Surface());
    extent = chooseSwapExtent(surfaceCapabilities, framebufferExtent);
    uint32_t minImageCount = chooseSwapMinImageCount(surfaceCapabilities);

    std::vector<vk::SurfaceFormatKHR> availableFormats = gpu.Physical().getSurfaceFormatsKHR(gpu.Surface());
    surfaceFormat = chooseSwapSurfaceFormat(availableFormats);

    std::vector<vk::PresentModeKHR> availablePresentModes = gpu.Physical().getSurfacePresentModesKHR(gpu.Surface());

    vk::SwapchainCreateInfoKHR swapChainCreateInfo{.surface = gpu.Surface(),
                                                   .minImageCount = minImageCount,
                                                   .imageFormat = surfaceFormat.format,
                                                   .imageColorSpace = surfaceFormat.colorSpace,
                                                   .imageExtent = extent,
                                                   .imageArrayLayers = 1,
                                                   .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
                                                   .imageSharingMode = vk::SharingMode::eExclusive,
                                                   .preTransform = surfaceCapabilities.currentTransform,
                                                   .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
                                                   .presentMode = chooseSwapPresentMode(availablePresentModes),
                                                   .clipped = true };
    swapChain = vk::raii::SwapchainKHR(gpu.Logic(), swapChainCreateInfo);
}
