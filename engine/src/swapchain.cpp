#include "swapchain.hpp"

#include <ranges>

#include "gpu.hpp"

swapchain::swapchain(gpu &gpu, vk::raii::SwapchainKHR swapchain)
    : gpu_(gpu), swapchain_(std::move(swapchain)) {
  images_ = swapchain_.getImages();
  image_views_ =
      images_ | std::views::transform([this](vk::Image const image) {
        return gpu_.create_image_view(image, vk::Format::eR8G8B8A8Srgb);
      }) |
      std::ranges::to<std::vector>();
}

auto swapchain::acquire_image(vk::Semaphore const image_acquired_semaphore)
    -> std::pair<vk::Image, vk::raii::ImageView &> {
  auto [result, imageIndex] = swapchain_.acquireNextImage(
      std::numeric_limits<uint32_t>::max(), image_acquired_semaphore);
  image_index_ = imageIndex;
  return {images_[image_index_], image_views_[image_index_]};
}

auto swapchain::present(vk::raii::Semaphore const &wait_semaphore) const
    -> void {
  gpu_.present(swapchain_, image_index_, wait_semaphore);
}
