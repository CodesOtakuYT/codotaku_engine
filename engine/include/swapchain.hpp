#pragma once
#include <vulkan/vulkan_raii.hpp>

class Gpu;

class Swapchain {
public:
    Swapchain(Gpu &gpu, vk::raii::SwapchainKHR swapchain);

    auto acquireImage(vk::Semaphore imageAcquiredSemaphore) -> vk::Image;

    auto present(vk::raii::Semaphore &waitSemaphore) -> void;

private:
    Gpu &gpu_;
    vk::raii::SwapchainKHR swapchain_;
    std::vector<vk::Image> images_;
    uint32_t imageIndex_ = 0;
};
