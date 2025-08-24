#include <ranges>
#include <renderer.hpp>

ImageState ImageState::none() {
    return {
        vk::ImageLayout::eUndefined,
        vk::PipelineStageFlagBits::eTopOfPipe,
        {}
    };
}

ImageState ImageState::clear() {
    return {
        vk::ImageLayout::eTransferDstOptimal,
        vk::PipelineStageFlagBits::eTransfer,
        vk::AccessFlagBits::eTransferWrite
    };
}

ImageState ImageState::present() {
    return {
        vk::ImageLayout::ePresentSrcKHR,
        vk::PipelineStageFlagBits::eBottomOfPipe,
        {}
    };
}

void FrameResources::transitionImageState(vk::Image image, ImageState oldState, ImageState newState) {
    graphicsCommandBuffer_.pipelineBarrier(
        oldState.stage,
        newState.stage,
        {},
        {},
        {},
        vk::ImageMemoryBarrier{}
        .setOldLayout(oldState.layout)
        .setNewLayout(newState.layout)
        .setSrcAccessMask(oldState.access)
        .setDstAccessMask(newState.access)
        .setImage(image)
        .setSubresourceRange(
            vk::ImageSubresourceRange{}
            .setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setLevelCount(1)
            .setLayerCount(1)));
}

Renderer::Renderer(Gpu &gpu, Window &window)
    : gpu_(gpu),
      surface_{gpu.createSurface(window)},
      swapchain_{gpu.createSwapchain(surface_, window.GetSize())} {
    graphicsCommandPool_.emplace(gpu.createCommandPool(gpu.GetGraphicsQueueFamilyIndex()));

    auto cbs = gpu.allocateCommandBuffers(*graphicsCommandPool_, IN_FLIGHT_FRAME_COUNT);
    for (auto &&[frame, cb]:
         std::views::zip(frameResources_, std::views::as_rvalue(cbs))) {
        frame.emplace(std::move(cb),
                      gpu.createSemaphore(),
                      gpu.createSemaphore(),
                      gpu.createFence());
    }
}

void Renderer::render() {
    auto &frame = frameResources_[frameIndex_];
    gpu_.waitForFence({*frame->inFlightFence_});
    auto image = swapchain_.acquireImage(frame->imageAvailableSemaphore_);
    gpu_.resetFence({*frame->inFlightFence_});

    frame->graphicsCommandBuffer_.reset();
    frame->graphicsCommandBuffer_.begin(
        vk::CommandBufferBeginInfo{}.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

    frame->transitionImageState(image,
                                ImageState::none(),
                                ImageState::clear());

    frame->graphicsCommandBuffer_.clearColorImage(image, vk::ImageLayout::eTransferDstOptimal,
                                                  vk::ClearColorValue(std::array{1.f, 0.f, 0.f, 1.0f}),
                                                  vk::ImageSubresourceRange{}
                                                  .setAspectMask(vk::ImageAspectFlagBits::eColor)
                                                  .setLevelCount(1)
                                                  .setLayerCount(1));

    frame->transitionImageState(image,
                                ImageState::clear(),
                                ImageState::present());

    frame->graphicsCommandBuffer_.end();
    auto waitStage = vk::PipelineStageFlags{vk::PipelineStageFlagBits::eColorAttachmentOutput};
    gpu_.submitCommandBuffer(frame->graphicsCommandBuffer_,
                             frame->imageAvailableSemaphore_,
                             frame->renderFinishedSemaphore_,
                             &waitStage,
                             frame->inFlightFence_);

    swapchain_.present(frame->renderFinishedSemaphore_);
    frameIndex_ = (frameIndex_ + 1) % IN_FLIGHT_FRAME_COUNT;
}

