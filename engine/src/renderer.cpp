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

ImageState ImageState::render() {
    return {
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::PipelineStageFlagBits::eColorAttachmentOutput,
        vk::AccessFlagBits::eColorAttachmentWrite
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

void Renderer::render(vk::raii::Pipeline &graphicsPipeline, vk::raii::PipelineLayout &graphicsPipelineLayout,
                      glm::vec4 clearColor, Buffer &vertex_buffer,
                      Buffer &index_buffer, uint32_t indexCount, std::span<Buffer> uniformBuffers,
                      std::span<const std::byte> uniform) {
    auto &frame = frameResources_[frameIndex_];
    gpu_.waitForFence({*frame->inFlightFence_});
    auto [image, imageView] = swapchain_.acquireImage(frame->imageAvailableSemaphore_);
    gpu_.resetFence({*frame->inFlightFence_});

    auto uniformBuffer = &uniformBuffers[frameIndex_];
    std::memcpy(uniformBuffer->allocation_info.pMappedData, uniform.data(), uniform.size());


    frame->graphicsCommandBuffer_.reset();
    frame->graphicsCommandBuffer_.begin(
        vk::CommandBufferBeginInfo{}.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

    frame->transitionImageState(image,
                                ImageState::none(),
                                ImageState::render());

    frame->graphicsCommandBuffer_.beginRendering(vk::RenderingInfo{}
        .setRenderArea(vk::Rect2D{}
            .setExtent({800, 600}))
        .setLayerCount(1)
        .setColorAttachments(vk::RenderingAttachmentInfo{}
            .setImageView(*imageView)
            .setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setClearValue(vk::ClearValue{}
                .setColor(
                    vk::ClearColorValue{
                        std::array{clearColor[0], clearColor[1], clearColor[2], clearColor[3]}
                    }))));

    frame->graphicsCommandBuffer_.setViewport(0, vk::Viewport{}.setWidth(800.0f)
                                              .setHeight(600.0f)
                                              .setMaxDepth(1.0f));
    frame->graphicsCommandBuffer_.setScissor(0, vk::Rect2D{}.setOffset({0, 0}).setExtent({800, 600}));
    frame->graphicsCommandBuffer_.bindPipeline(vk::PipelineBindPoint::eGraphics, graphicsPipeline);
    frame->graphicsCommandBuffer_.bindVertexBuffers(0, {*vertex_buffer.buffer}, {0});
    frame->graphicsCommandBuffer_.bindIndexBuffer(index_buffer.buffer, 0, vk::IndexType::eUint32);
    vk::WriteDescriptorSet descriptor{};
    descriptor
            .setDescriptorType(vk::DescriptorType::eUniformBuffer)
            .setDescriptorCount(1)
            .setBufferInfo(vk::DescriptorBufferInfo{}
                .setBuffer(uniformBuffer->buffer)
                .setRange(vk::WholeSize));
    frame->graphicsCommandBuffer_.pushDescriptorSet(vk::PipelineBindPoint::eGraphics, graphicsPipelineLayout, 0,
                                                    descriptor);
    frame->graphicsCommandBuffer_.drawIndexed(indexCount, 1, 0, 0, 0);
    frame->graphicsCommandBuffer_.endRendering();

    frame->transitionImageState(image,
                                ImageState::render(),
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

