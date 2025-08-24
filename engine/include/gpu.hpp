#pragma once
#include <filesystem>
#include <fstream>
#include <vulkan/vulkan_raii.hpp>

#include "swapchain.hpp"
#include "window.hpp"
#include "shaderc/shaderc.hpp"

struct Shader {
    std::vector<uint32_t> code;
    vk::raii::ShaderModule module;
    vk::ShaderStageFlagBits stage;
};

class Gpu {
public:
    explicit Gpu(Window &compatibleWindow);

    auto createSurface(Window &window) -> vk::raii::SurfaceKHR {
        return window.CreateSurface(instance_);
    }

    auto createSwapchain(
        vk::raii::SurfaceKHR &surface, glm::ivec2 size) -> Swapchain;

    auto createImageView(vk::Image image, vk::Format format) -> vk::raii::ImageView;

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

    auto compileShader(const std::filesystem::path &path) -> Shader {
        std::ifstream file{path, std::ios::binary | std::ios::ate};
        if (!file.is_open())
            throw std::runtime_error("Failed to open shader file: " + path.string());
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        std::vector<char> buffer(size);
        if (!file.read(buffer.data(), size))
            throw std::runtime_error("Failed to read shader file: " + path.string());

        shaderc_shader_kind shader_kind;
        vk::ShaderStageFlagBits stage;
        if (path.extension() == ".vert") {
            shader_kind = shaderc_glsl_vertex_shader;
            stage = vk::ShaderStageFlagBits::eVertex;
        } else if (path.extension() == ".frag") {
            shader_kind = shaderc_glsl_fragment_shader;
            stage = vk::ShaderStageFlagBits::eFragment;
        } else if (path.extension() == ".comp") {
            shader_kind = shaderc_glsl_compute_shader;
            stage = vk::ShaderStageFlagBits::eCompute;
        } else
            throw std::runtime_error("Unsupported shader extension: " + path.string());

        auto result = shaderCompiler_.CompileGlslToSpv(buffer.data(), buffer.size(),
                                                       shader_kind, path.string().c_str());
        if (result.GetCompilationStatus() != shaderc_compilation_status_success)
            throw std::runtime_error("Failed to compile shader: " + result.GetErrorMessage());

        std::vector code(result.cbegin(), result.cend());
        auto module{device_->createShaderModule(vk::ShaderModuleCreateInfo{}.setCode(code))};

        return {
            std::move(code),
            std::move(module),
            stage,
        };
    }

    uint32_t GetGraphicsQueueFamilyIndex();

    auto waitIdle() -> void;

    auto createPipelineLayout() -> vk::raii::PipelineLayout;

    auto createGraphicsPipeline(vk::raii::PipelineLayout &pipeline_layout, Shader &vertexShader,
                                Shader &fragmentShader) -> vk::raii::Pipeline;

private:
    shaderc::Compiler shaderCompiler_;
    vk::raii::Context context_;
    vk::raii::Instance instance_;
    std::optional<vk::raii::PhysicalDevice> physicalDevice_;
    uint32_t graphics_queue_family_index_;
    std::optional<vk::raii::Device> device_;
    std::optional<vk::raii::Queue> queue_;
};
