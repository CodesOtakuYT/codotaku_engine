#pragma once
#include <SDL3/SDL_video.h>

#include <glm/glm.hpp>
#include <string>
#include <vulkan/vulkan_raii.hpp>

class window {
 public:
  window(std::string const &title, glm::ivec2 size);

  auto create_surface(vk::raii::Instance &instance) const
      -> vk::raii::SurfaceKHR;

  static auto get_instance_required_extensions()
      -> std::span<char const *const>;

  static auto support_presentation(
      vk::raii::Instance const &instance,
      vk::raii::PhysicalDevice const &physical_device,
      uint32_t queue_family_index) -> bool;

  auto show() const -> void;

  [[nodiscard]] auto get_size() const -> glm::ivec2;

 private:
  std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_;
};
