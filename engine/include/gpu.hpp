#pragma once
#include <filesystem>
#include <vulkan/vulkan_raii.hpp>

#include "swapchain.hpp"
#include "window.hpp"
#include "shaderc/shaderc.hpp"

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

private:
    shaderc::Compiler shaderCompiler_;
    vk::raii::Context context_;
    vk::raii::Instance instance_;
    std::optional<vk::raii::PhysicalDevice> physicalDevice_;
    uint32_t graphics_queue_family_index_;
    std::optional<vk::raii::Device> device_;
    std::optional<vk::raii::Queue> queue_;
    std::unique_ptr<std::remove_pointer_t<VmaAllocator>, decltype(&vmaDestroyAllocator)> allocator_{
        nullptr, vmaDestroyAllocator
    };
};
