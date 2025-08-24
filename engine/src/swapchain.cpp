#include "swapchain.hpp"

#include <ranges>

#include "gpu.hpp"

Swapchain::Swapchain(Gpu &gpu, vk::raii::SwapchainKHR swapchain) : gpu_(gpu), swapchain_(std::move(swapchain)) {
    images_ = swapchain_.getImages();
    imageViews_ = images_ | std::views::transform([this](vk::Image image) {
        return gpu_.createImageView(image, vk::Format::eR8G8B8A8Srgb);
    }) | std::ranges::to<std::vector>();
}

auto Swapchain::acquireImage(vk::Semaphore imageAcquiredSemaphore) -> std::pair<vk::Image, vk::raii::ImageView &> {
    auto [result, imageIndex] = swapchain_.acquireNextImage(std::numeric_limits<uint32_t>::max(),
                                                            imageAcquiredSemaphore);
    imageIndex_ = imageIndex;
    return {images_[imageIndex_], imageViews_[imageIndex_]};
}

auto Swapchain::present(vk::raii::Semaphore &waitSemaphore) -> void {
    gpu_.present(swapchain_, imageIndex_, waitSemaphore);
}
