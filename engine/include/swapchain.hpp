#pragma once
#include <vulkan/vulkan_raii.hpp>

class gpu;

class swapchain {
public:
    swapchain(gpu &gpu, vk::raii::SwapchainKHR swapchain);

    auto acquire_image(vk::Semaphore image_acquired_semaphore) -> std::pair<vk::Image, vk::raii::ImageView &>;

    auto present(vk::raii::Semaphore const &wait_semaphore) const -> void;

private:
    gpu &gpu_;
    vk::raii::SwapchainKHR swapchain_;
    std::vector<vk::Image> images_;
    std::vector<vk::raii::ImageView> image_views_;
    uint32_t image_index_ = 0;
};
