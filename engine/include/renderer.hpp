#pragma once
#include <vulkan/vulkan_raii.hpp>

#include "gpu.hpp"

struct ImageState {
    vk::ImageLayout layout;
    vk::PipelineStageFlags stage;
    vk::AccessFlags access;

    static ImageState none();

    static ImageState clear();

    static ImageState render();

    static ImageState present();
};

struct FrameResources {
    vk::raii::CommandBuffer graphicsCommandBuffer_;
    vk::raii::Semaphore imageAvailableSemaphore_;
    vk::raii::Semaphore renderFinishedSemaphore_;
    vk::raii::Fence inFlightFence_;

    void transitionImageState(vk::Image image, ImageState oldState, ImageState newState);
};

class Renderer {
public:
    Renderer(Gpu &gpu, Window &window);

    void render(vk::raii::Pipeline &graphicsPipeline, vk::raii::PipelineLayout &graphicsPipelineLayout,
                glm::vec4 clearColor, Buffer &vertex_buffer,
                Buffer &index_buffer, uint32_t indexCount, std::span<Buffer> uniformBuffers,
                std::span<const std::byte> uniform);

private:
    static constexpr size_t IN_FLIGHT_FRAME_COUNT = 2;

    Gpu &gpu_;
    vk::raii::SurfaceKHR surface_;
    Swapchain swapchain_;
    std::optional<vk::raii::CommandPool> graphicsCommandPool_;
    std::array<std::optional<FrameResources>, IN_FLIGHT_FRAME_COUNT> frameResources_;
    size_t frameIndex_ = 0;
};

