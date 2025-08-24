#include "swapchain.hpp"
#include "gpu.hpp"

Swapchain::Swapchain(Gpu &gpu, vk::raii::SwapchainKHR swapchain) : gpu_(gpu), swapchain_(std::move(swapchain)) {
    images_ = swapchain_.getImages();
}

auto Swapchain::acquireImage(vk::Semaphore imageAcquiredSemaphore) -> vk::Image {
    auto [result, imageIndex] = swapchain_.acquireNextImage(std::numeric_limits<uint32_t>::max(),
                                                            imageAcquiredSemaphore);
    imageIndex_ = imageIndex;
    return images_[imageIndex];
}

auto Swapchain::present(vk::raii::Semaphore &waitSemaphore) -> void {
    gpu_.present(swapchain_, imageIndex_, waitSemaphore);
}
