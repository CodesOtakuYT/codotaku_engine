#pragma once
#include <filesystem>
#include <vulkan/vulkan_raii.hpp>

#include "swapchain.hpp"
#include "window.hpp"
#include "shaderc/shaderc.hpp"
#include <functional>

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#include "vk_mem_alloc.h"

struct Shader {
    std::vector<uint32_t> code;
    vk::raii::ShaderModule module;
    vk::ShaderStageFlagBits stage;
};

struct VmaAllocationDeleter {
    VmaAllocator allocator_{};

    using pointer = VmaAllocation;

    void operator()(VmaAllocation allocation) const noexcept {
        if (allocation && allocator_) {
            vmaFreeMemory(allocator_, allocation);
        }
    }
};

using UniqueVmaAllocation = std::unique_ptr<VmaAllocation, VmaAllocationDeleter>;

struct Buffer {
    vk::raii::Buffer buffer;
    UniqueVmaAllocation allocation;
    VmaAllocationInfo allocation_info;
};

struct Texture {
    vk::raii::Image image;
    UniqueVmaAllocation allocation;
    vk::raii::ImageView image_view;
    vk::Sampler sampler;
};

struct Mesh {
    Buffer vertex_buffer;
    Buffer index_buffer;
    uint32_t index_count;
};

struct ImageState {
    vk::ImageLayout layout;
    vk::PipelineStageFlags stage;
    vk::AccessFlags access;

    static ImageState none();

    static ImageState clear();

    static ImageState render();

    static ImageState present();
};

class Gpu {
public:
    explicit Gpu(Window &compatibleWindow);

    auto createSurface(Window &window) -> vk::raii::SurfaceKHR {
        return window.CreateSurface(instance_);
    }

    auto createSwapchain(
        vk::raii::SurfaceKHR &surface, glm::ivec2 size) -> Swapchain;

    auto createImageView(vk::Image image, vk::Format format) -> vk::raii::ImageView;

    auto createSemaphore() -> vk::raii::Semaphore;

    auto createFence() -> vk::raii::Fence;

    auto createCommandPool(uint32_t queueFamilyIndex) -> vk::raii::CommandPool;

    auto allocateCommandBuffers(vk::raii::CommandPool &commandPool, uint32_t count) -> vk::raii::CommandBuffers;

    auto present(vk::raii::SwapchainKHR &swapchain, uint32_t imageIndex, vk::raii::Semaphore &waitSemaphore) -> void;

    auto waitForFence(vk::ArrayProxy<const vk::Fence> const &fences) -> void;

    auto resetFence(vk::ArrayProxy<const vk::Fence> const &fences) -> void;

    auto submitCommandBuffer(vk::raii::CommandBuffer &commandBuffer, vk::raii::Semaphore &waitSemaphore,
                             vk::raii::Semaphore &signalSemaphore, const vk::PipelineStageFlags *waitDstStageMask,
                             vk::raii::Fence &fence) -> void;

    auto compileShader(const std::filesystem::path &path) -> Shader;

    auto runCommands(const std::function<void(vk::raii::CommandBuffer &)> &f) -> void;

    auto loadBuffer(std::span<const std::byte> data, vk::BufferUsageFlags buffer_usage_flags) -> Buffer;

    auto loadTexture(const std::filesystem::path &path, vk::Sampler sampler) -> Texture;

    uint32_t GetGraphicsQueueFamilyIndex();

    auto waitIdle() -> void;

    auto createPipelineLayout(
        std::span<const vk::DescriptorSetLayout> descriptor_set_layouts) -> vk::raii::PipelineLayout;

    auto createGraphicsPipeline(vk::raii::PipelineLayout &pipeline_layout, Shader &vertexShader,
                                Shader &fragmentShader,
                                std::span<const vk::VertexInputAttributeDescription> attribute_descriptions,
                                std::span<const vk::
                                    VertexInputBindingDescription> binding_descriptions) -> vk::raii::Pipeline;

    auto createStagingBuffer(std::span<const std::byte> data, vk::BufferUsageFlags buffer_usage_flags) -> Buffer;

    auto createDescriptorSetLayout(std::span<vk::DescriptorSetLayoutBinding> bindings) -> vk::raii::DescriptorSetLayout;

    auto createSampler() -> vk::raii::Sampler;

    auto createImage(glm::vec2 size, vk::Format format, vk::ImageUsageFlags usage_flags,
                     vk::Sampler sampler) -> Texture;

    auto createBuffer(vk::DeviceSize buffer_size, vk::BufferUsageFlags buffer_usage_flags) -> Buffer;

    void transitionImageState(vk::raii::CommandBuffer &command_buffer, vk::Image image, ImageState oldState,
                              ImageState newState);

    template<typename Vertex>
    auto loadMesh(std::span<Vertex> vertices, std::span<const uint32_t> indices) -> Mesh {
        static_assert(std::is_trivially_copyable_v<Vertex>);

        return {
            loadBuffer(std::as_bytes(vertices), vk::BufferUsageFlagBits::eVertexBuffer),
            loadBuffer(std::as_bytes(indices), vk::BufferUsageFlagBits::eIndexBuffer),
            static_cast<uint32_t>(indices.size())
        };
    }

private:
    shaderc::Compiler shaderCompiler_;
    vk::raii::Context context_;
    vk::raii::Instance instance_;
    std::optional<vk::raii::PhysicalDevice> physicalDevice_;
    uint32_t graphics_queue_family_index_;
    std::optional<vk::raii::Device> device_;
    std::optional<vk::raii::Queue> queue_;
    std::optional<vk::raii::CommandPool> command_pool_;
    std::optional<vk::raii::CommandBuffers> command_buffers_;
    std::unique_ptr<std::remove_pointer_t<VmaAllocator>, decltype(&vmaDestroyAllocator)> allocator_{
        nullptr, vmaDestroyAllocator
    };
};
