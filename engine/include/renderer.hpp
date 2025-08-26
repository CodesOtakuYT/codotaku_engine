#pragma once
#include <vulkan/vulkan_raii.hpp>

#include "gpu.hpp"

struct frame_resources {
  vk::raii::CommandBuffer graphics_command_buffer;
  vk::raii::Semaphore image_available_semaphore;
  vk::raii::Semaphore render_finished_semaphore;
  vk::raii::Fence in_flight_fence;
};

class renderer {
 public:
  renderer(gpu &gpu, window const &window);

  auto render(vk::raii::Pipeline const &graphics_pipeline,
              vk::raii::PipelineLayout const &graphics_pipeline_layout,
              glm::vec4 clear_color, mesh &mesh,
              std::span<buffer> uniform_buffers,
              std::span<std::byte const> uniform, texture const &texture)
      -> void;

 private:
  static constexpr size_t in_flight_frame_count = 2;

  gpu &gpu_;
  vk::raii::SurfaceKHR surface_;
  swapchain swapchain_;
  std::optional<vk::raii::CommandPool> graphics_command_pool_;
  std::array<std::optional<frame_resources>, in_flight_frame_count>
      frame_resources_;
  size_t frame_index_ = 0;
};
