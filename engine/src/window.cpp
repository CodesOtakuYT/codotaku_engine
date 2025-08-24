#include "window.hpp"
#include <SDL3/SDL_vulkan.h>

class SDLException final : public std::runtime_error {
public:
    explicit SDLException(std::string_view message) : std::runtime_error(
        std::format("{}: {}", message, SDL_GetError())) {
    }
};

Window::Window(std::string const &title, glm::ivec2 size) : window(
    SDL_CreateWindow(title.c_str(), size.x, size.y, SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE),
    SDL_DestroyWindow) {
    if (!window)
        throw SDLException("Failed to create window");
}

vk::raii::SurfaceKHR Window::CreateSurface(vk::raii::Instance &instance) {
    VkSurfaceKHR surface;
    if (!SDL_Vulkan_CreateSurface(window.get(), *instance, nullptr, &surface))
        throw SDLException("Failed to create window vulkan surface");
    return {instance, surface};
}

std::span<const char * const> Window::GetInstanceRequiredExtensions() {
    uint32_t count;
    return {SDL_Vulkan_GetInstanceExtensions(&count), count};
}

bool Window::SupportPresentation(vk::raii::Instance &instance, vk::raii::PhysicalDevice &physicalDevice,
                                 uint32_t queueFamilyIndex) {
    return SDL_Vulkan_GetPresentationSupport(*instance, *physicalDevice, queueFamilyIndex);
}

void Window::Show() {
    if (!SDL_ShowWindow(window.get()))
        throw SDLException("Failed to show window");
}

glm::ivec2 Window::GetSize() {
    int width, height;
    if (!SDL_GetWindowSizeInPixels(window.get(), &width, &height))
        throw SDLException("Failed to get window size");
    return {width, height};
}
