#pragma once
#include <vulkan/vulkan_raii.hpp>

#include "swapchain.hpp"
#include "window.hpp"

class Gpu {
public:
    explicit Gpu(Window &compatibleWindow);

    auto createSurface(Window &window) -> vk::raii::SurfaceKHR {
        return window.CreateSurface(instance_);
    }

    auto createSwapchain(
        vk::raii::SurfaceKHR &surface, glm::ivec2 size) -> Swapchain;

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

    uint32_t GetGraphicsQueueFamilyIndex();

private:
    vk::raii::Context context_;
    vk::raii::Instance instance_;
    std::optional<vk::raii::PhysicalDevice> physicalDevice_;
    uint32_t graphics_queue_family_index_;
    std::optional<vk::raii::Device> device_;
    std::optional<vk::raii::Queue> queue_;
};
