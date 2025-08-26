#pragma once
#include <filesystem>
#include <functional>
#include <vulkan/vulkan_raii.hpp>

#include "shaderc/shaderc.hpp"
#include "swapchain.hpp"
#include "window.hpp"

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#include "vk_mem_alloc.h"

struct shader {
  std::vector<uint32_t> code;
  vk::raii::ShaderModule module;
  vk::ShaderStageFlagBits stage;
};

struct vma_allocation_deleter {
  VmaAllocator allocator{};

  using pointer = VmaAllocation;

  auto operator()(VmaAllocation_T *allocation) const noexcept -> void {
    if (allocation && allocator) vmaFreeMemory(allocator, allocation);
  }
};

using unique_vma_allocation =
    std::unique_ptr<VmaAllocation, vma_allocation_deleter>;

struct buffer {
  vk::raii::Buffer handle;
  unique_vma_allocation allocation;
  VmaAllocationInfo allocation_info;
};

struct texture {
  vk::raii::Image handle;
  unique_vma_allocation allocation;
  vk::raii::ImageView view;
  vk::Sampler sampler;
};

struct mesh {
  buffer vertex_buffer;
  buffer index_buffer;
  uint32_t index_count;
};

struct image_state {
  vk::ImageLayout layout;
  vk::PipelineStageFlags stage;
  vk::AccessFlags access;

  static auto none() -> image_state;

  static auto clear() -> image_state;

  static auto render() -> image_state;

  static auto present() -> image_state;
};

class gpu {
 public:
  explicit gpu();

  auto create_surface(window const &window) -> vk::raii::SurfaceKHR {
    return window.create_surface(instance_);
  }

  auto create_swapchain(vk::raii::SurfaceKHR const &surface, glm::ivec2 size)
      -> swapchain;

  auto create_image_view(vk::Image image, vk::Format format)
      -> vk::raii::ImageView;

  auto create_semaphore() -> vk::raii::Semaphore;

  auto create_fence() -> vk::raii::Fence;

  auto create_command_pool(uint32_t queue_family_index)
      -> vk::raii::CommandPool;

  auto allocate_command_buffers(vk::raii::CommandPool const &command_pool,
                                uint32_t count) -> vk::raii::CommandBuffers;

  auto present(vk::raii::SwapchainKHR const &swapchain, uint32_t image_index,
               vk::raii::Semaphore const &wait_semaphore) const -> void;

  auto wait_for_fence(vk::ArrayProxy<vk::Fence const> const &fences) const
      -> void;

  auto reset_fence(vk::ArrayProxy<vk::Fence const> const &fences) const -> void;

  auto submit_command_buffer(vk::raii::CommandBuffer const &command_buffer,
                             vk::raii::Semaphore const &wait_semaphore,
                             vk::raii::Semaphore const &signal_semaphore,
                             vk::PipelineStageFlags const *wait_dst_stage_mask,
                             vk::raii::Fence const &fence) const -> void;

  [[nodiscard]] auto compile_shader(std::filesystem::path const &path) const
      -> shader;

  auto run_commands(std::function<void(vk::raii::CommandBuffer &)> const &f)
      -> void;

  auto load_buffer(std::span<std::byte const> data,
                   vk::BufferUsageFlags buffer_usage_flags) -> buffer;

  auto load_texture(std::filesystem::path const &path, vk::Sampler sampler)
      -> texture;

  [[nodiscard]] auto get_graphics_queue_family_index() const -> uint32_t;

  auto wait_idle() const -> void;

  [[nodiscard]] auto create_pipeline_layout(
      std::span<vk::DescriptorSetLayout const> descriptor_set_layouts) const
      -> vk::raii::PipelineLayout;

  [[nodiscard]] auto create_graphics_pipeline(
      vk::raii::PipelineLayout const &pipeline_layout,
      shader const &vertex_shader, shader const &fragment_shader,
      std::span<vk::VertexInputAttributeDescription const>
          attribute_descriptions,
      std::span<vk::VertexInputBindingDescription const> binding_descriptions)
      const -> vk::raii::Pipeline;

  [[nodiscard]] auto create_staging_buffer(
      std::span<std::byte const> data,
      vk::BufferUsageFlags buffer_usage_flags) const -> buffer;

  auto create_descriptor_set_layout(
      std::span<vk::DescriptorSetLayoutBinding> bindings)
      -> vk::raii::DescriptorSetLayout;

  auto create_sampler() -> vk::raii::Sampler;

  auto create_image(glm::vec2 size, vk::Format format,
                    vk::ImageUsageFlags usage_flags, vk::Sampler sampler)
      -> texture;

  [[nodiscard]] auto create_buffer(
      vk::DeviceSize buffer_size, vk::BufferUsageFlags buffer_usage_flags) const
      -> buffer;

  static auto transition_image_state(
      vk::raii::CommandBuffer const &command_buffer, vk::Image image,
      image_state old_state, image_state new_state) -> void;

  template <typename Vertex>
  auto load_mesh(std::span<Vertex> vertices,
                 std::span<uint32_t const> const indices) -> mesh {
    static_assert(std::is_trivially_copyable_v<Vertex>);

    return {load_buffer(std::as_bytes(vertices),
                        vk::BufferUsageFlagBits::eVertexBuffer),
            load_buffer(std::as_bytes(indices),
                        vk::BufferUsageFlagBits::eIndexBuffer),
            static_cast<uint32_t>(indices.size())};
  }

 private:
  shaderc::Compiler shader_compiler_;
  vk::raii::Context context_;
  vk::raii::Instance instance_;
  std::optional<vk::raii::PhysicalDevice> physical_device_;
  uint32_t graphics_queue_family_index_;
  std::optional<vk::raii::Device> device_;
  std::optional<vk::raii::Queue> queue_;
  std::optional<vk::raii::CommandPool> command_pool_;
  std::optional<vk::raii::CommandBuffers> command_buffers_;
  std::unique_ptr<std::remove_pointer_t<VmaAllocator>,
                  decltype(&vmaDestroyAllocator)>
      allocator_{nullptr, vmaDestroyAllocator};
};
