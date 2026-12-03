#pragma once
#include <cstdint>

class Device;
struct GLFWwindow;

class Window {
public:
    struct FramebufferSize {
        std::uint32_t width;
        std::uint32_t height;
    };

    Window(int width, int height, const char* title);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    static void pollEvents();
    bool shouldClose() const;
    FramebufferSize getFramebufferSize() const;
    bool waitForFramebuffer() const;
    bool consumeFramebufferResize();

private:
    friend class Device;

    GLFWwindow* handle = nullptr;
    bool framebufferResized = false;
};
