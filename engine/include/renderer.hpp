#pragma once
#include <vulkan/vulkan_raii.hpp>

#include "gpu.hpp"

struct FrameResources {
    vk::raii::CommandBuffer graphicsCommandBuffer_;
    vk::raii::Semaphore imageAvailableSemaphore_;
    vk::raii::Semaphore renderFinishedSemaphore_;
    vk::raii::Fence inFlightFence_;
};

class Renderer {
public:
    Renderer(Gpu &gpu, Window &window);

    void render(vk::raii::Pipeline &graphicsPipeline, vk::raii::PipelineLayout &graphicsPipelineLayout,
                glm::vec4 clearColor, Mesh &mesh, std::span<Buffer> uniformBuffers,
                std::span<const std::byte> uniform, Texture &texture);

private:
    static constexpr size_t IN_FLIGHT_FRAME_COUNT = 2;

    Gpu &gpu_;
    vk::raii::SurfaceKHR surface_;
    Swapchain swapchain_;
    std::optional<vk::raii::CommandPool> graphicsCommandPool_;
    std::array<std::optional<FrameResources>, IN_FLIGHT_FRAME_COUNT> frameResources_;
    size_t frameIndex_ = 0;
};

