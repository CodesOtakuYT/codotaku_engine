#include "window.hpp"

#include <SDL3/SDL_vulkan.h>

class sdl_exception final : public std::runtime_error {
 public:
  explicit sdl_exception(std::string_view message)
      : std::runtime_error(std::format("{}: {}", message, SDL_GetError())) {}
};

window::window(std::string const &title, glm::ivec2 const size)
    : window_(SDL_CreateWindow(
                  title.c_str(), size.x, size.y,
                  SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE),
              SDL_DestroyWindow) {
  if (!window_) throw sdl_exception("Failed to create window");
}

auto window::create_surface(vk::raii::Instance &instance) const
    -> vk::raii::SurfaceKHR {
  VkSurfaceKHR surface;
  if (!SDL_Vulkan_CreateSurface(window_.get(), *instance, nullptr, &surface))
    throw sdl_exception("Failed to create window vulkan surface");
  return {instance, surface};
}

auto window::get_instance_required_extensions()
    -> std::span<char const *const> {
  uint32_t count;
  return {SDL_Vulkan_GetInstanceExtensions(&count), count};
}

auto window::support_presentation(
    vk::raii::Instance const &instance,
    vk::raii::PhysicalDevice const &physical_device,
    uint32_t const queue_family_index) -> bool {
  return SDL_Vulkan_GetPresentationSupport(*instance, *physical_device,
                                           queue_family_index);
}

auto window::show() const -> void {
  if (!SDL_ShowWindow(window_.get()))
    throw sdl_exception("Failed to show window");
}

auto window::get_size() const -> glm::ivec2 {
  int width, height;
  if (!SDL_GetWindowSizeInPixels(window_.get(), &width, &height))
    throw sdl_exception("Failed to get window size");
  return {width, height};
}
