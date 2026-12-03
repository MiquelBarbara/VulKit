#include "Window.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <stdexcept>
#include <utility>

namespace {
class GlfwRuntime {
public:
    GlfwRuntime()
    {
        if (!glfwInit())
        {
            throw std::runtime_error("failed to initialize GLFW");
        }
    }

    ~GlfwRuntime() { glfwTerminate(); }
};
}

Window::Window(int width, int height, const char* title)
{
    if (width <= 0 || height <= 0)
    {
        throw std::invalid_argument("window dimensions must be positive");
    }

    static const GlfwRuntime runtime;
    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    handle = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (!handle)
    {
        throw std::runtime_error("failed to create GLFW window");
    }

    glfwSetWindowUserPointer(handle, this);
    glfwSetFramebufferSizeCallback(handle, [](GLFWwindow* window, int, int) {
        auto* owner = static_cast<Window*>(glfwGetWindowUserPointer(window));
        owner->framebufferResized = true;
    });
}

Window::~Window()
{
    glfwDestroyWindow(handle);
}

void Window::pollEvents()
{
    glfwPollEvents();
}

bool Window::shouldClose() const
{
    return glfwWindowShouldClose(handle);
}

Window::FramebufferSize Window::getFramebufferSize() const
{
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(handle, &width, &height);
    return {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
}

bool Window::waitForFramebuffer() const
{
    while (!shouldClose())
    {
        const auto size = getFramebufferSize();
        if (size.width > 0 && size.height > 0)
        {
            return true;
        }
        glfwWaitEvents();
    }
    return false;
}

bool Window::consumeFramebufferResize()
{
    return std::exchange(framebufferResized, false);
}
