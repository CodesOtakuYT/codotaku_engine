#pragma once
#include <string>
#include <glm/glm.hpp>
#include <SDL3/SDL_video.h>
#include <vulkan/vulkan_raii.hpp>

class Window {
public:
    Window(std::string const &title, glm::ivec2 size);

    vk::raii::SurfaceKHR CreateSurface(vk::raii::Instance &instance);

    std::span<const char * const> GetInstanceRequiredExtensions();

    bool SupportPresentation(vk::raii::Instance &instance, vk::raii::PhysicalDevice &physicalDevice,
                             uint32_t queueFamilyIndex);

    void Show();

    glm::ivec2 GetSize();

private:
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window;
};
