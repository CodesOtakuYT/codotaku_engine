#include <fstream>
#include <functional>
#include <gpu.hpp>
#include <ranges>

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#define VMA_IMPLEMENTATION
#include "vk_mem_alloc.h"

auto makeInstance(vk::raii::Context &context, std::span<const char * const> requiredExtensions) -> vk::raii::Instance {
    return {
        context, vk::InstanceCreateInfo{}
        .setPApplicationInfo(&vk::ApplicationInfo{}
            .setApiVersion(vk::ApiVersion14))
        .setPEnabledExtensionNames(requiredExtensions)
    };
}

auto selectPhysicalDevice(Window &window,
                          vk::raii::Instance &instance,
                          vk::QueueFlags requiredQueueFlags) -> std::optional<std::pair<vk::raii::PhysicalDevice,
    uint32_t> > {
    auto support_presentation = std::bind_front(&Window::SupportPresentation, std::ref(window), std::ref(instance));

    for (auto physical_device: instance.enumeratePhysicalDevices())
        for (auto [queue_family_index, queue_family]:
             physical_device.getQueueFamilyProperties() | std::views::enumerate)
            if ((queue_family.queueFlags & requiredQueueFlags) == requiredQueueFlags && support_presentation(
                    physical_device, queue_family_index))
                return {{physical_device, queue_family_index}};

    return {};
}

Gpu::Gpu(Window &compatibleWindow)
    : instance_(makeInstance(context_, compatibleWindow.GetInstanceRequiredExtensions())) {
    auto physical_device_and_queue_family = selectPhysicalDevice(compatibleWindow, instance_,
                                                                 vk::QueueFlagBits::eGraphics);
    if (!physical_device_and_queue_family)
        throw std::runtime_error("No suitable physical device found");
    physicalDevice_.emplace(physical_device_and_queue_family->first);
    graphics_queue_family_index_ = physical_device_and_queue_family->second;
    float priority = 1.0f;
    std::array requiredExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
    };
    vk::StructureChain<vk::DeviceCreateInfo, vk::PhysicalDeviceVulkan13Features, vk::PhysicalDeviceVulkan14Features>
            device_create_info;
    device_create_info.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering = true;
    device_create_info.get<vk::PhysicalDeviceVulkan14Features>().pushDescriptor = true;

    device_.emplace(*physicalDevice_, device_create_info.get<vk::DeviceCreateInfo>()
                    .setQueueCreateInfos({
                        vk::DeviceQueueCreateInfo{}
                        .setQueueFamilyIndex(graphics_queue_family_index_)
                        .setQueuePriorities(priority)
                    }).setPEnabledExtensionNames(requiredExtensions));
    queue_.emplace(*device_, graphics_queue_family_index_, 0);

    VmaVulkanFunctions vulkanFunctions = {};
    vulkanFunctions.vkGetInstanceProcAddr = instance_.getDispatcher()->vkGetInstanceProcAddr;
    vulkanFunctions.vkGetDeviceProcAddr = device_->getDispatcher()->vkGetDeviceProcAddr;

    VmaAllocatorCreateInfo allocatorCreateInfo = {};
    allocatorCreateInfo.vulkanApiVersion = VK_API_VERSION_1_4;
    allocatorCreateInfo.physicalDevice = **physicalDevice_;
    allocatorCreateInfo.device = **device_;
    allocatorCreateInfo.instance = *instance_;
    allocatorCreateInfo.pVulkanFunctions = &vulkanFunctions;

    VmaAllocator allocator;
    if (vmaCreateAllocator(&allocatorCreateInfo, &allocator) != VK_SUCCESS)
        throw std::runtime_error("Failed to create VMA allocator");
    allocator_.reset(allocator);
}

auto Gpu::createSwapchain(vk::raii::SurfaceKHR &surface, glm::ivec2 size) -> Swapchain {
    auto surfaceCapabilities = physicalDevice_->getSurfaceCapabilitiesKHR(surface);
    vk::raii::SwapchainKHR swapchain_{
        *device_, vk::SwapchainCreateInfoKHR{}
        .setSurface(surface)
        .setClipped(true)
        .setImageFormat(vk::Format::eR8G8B8A8Srgb)
        .setImageArrayLayers(1)
        .setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
        .setImageExtent(vk::Extent2D{}.setWidth(size[0]).setHeight(size[1]))
        .setMinImageCount(surfaceCapabilities.minImageCount + 1)
    };
    return {*this, std::move(swapchain_)};
}

auto Gpu::createImageView(vk::Image image, vk::Format format) -> vk::raii::ImageView {
    return {
        *device_,
        vk::ImageViewCreateInfo{}
        .setImage(image)
        .setViewType(vk::ImageViewType::e2D)
        .setFormat(format)
        .setSubresourceRange(
            vk::ImageSubresourceRange{}
            .setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setLevelCount(1)
            .setLayerCount(1))
    };
}

auto Gpu::createSemaphore() -> vk::raii::Semaphore {
    return {*device_, vk::SemaphoreCreateInfo{}};
}

auto Gpu::createFence() -> vk::raii::Fence {
    return {*device_, vk::FenceCreateInfo{}.setFlags(vk::FenceCreateFlagBits::eSignaled)};
}

auto Gpu::createCommandPool(uint32_t queueFamilyIndex) -> vk::raii::CommandPool {
    return {
        *device_,
        vk::CommandPoolCreateInfo{}.setQueueFamilyIndex(queueFamilyIndex).setFlags(
            vk::CommandPoolCreateFlagBits::eResetCommandBuffer | vk::CommandPoolCreateFlagBits::eTransient)
    };
}

auto Gpu::allocateCommandBuffers(vk::raii::CommandPool &commandPool,
                                 uint32_t count) -> vk::raii::CommandBuffers {
    return {
        *device_, vk::CommandBufferAllocateInfo{}.setCommandPool(commandPool).setCommandBufferCount(count)
    };
}

auto Gpu::present(vk::raii::SwapchainKHR &swapchain, uint32_t imageIndex,
                  vk::raii::Semaphore &waitSemaphore) -> void {
    auto result = queue_->presentKHR(
        vk::PresentInfoKHR{}
        .setSwapchains(*swapchain)
        .setImageIndices(imageIndex)
        .setWaitSemaphores(*waitSemaphore));
}

auto Gpu::waitForFence(vk::ArrayProxy<const vk::Fence> const &fences) -> void {
    (void) device_->waitForFences(fences, VK_TRUE, std::numeric_limits<uint64_t>::max());
}

auto Gpu::resetFence(vk::ArrayProxy<const vk::Fence> const &fences) -> void {
    (void) device_->resetFences(fences);
}

auto Gpu::submitCommandBuffer(vk::raii::CommandBuffer &commandBuffer,
                              vk::raii::Semaphore &waitSemaphore,
                              vk::raii::Semaphore &signalSemaphore,
                              const vk::PipelineStageFlags *waitDstStageMask,
                              vk::raii::Fence &fence) -> void {
    queue_->submit(
        vk::SubmitInfo{}
        .setCommandBuffers(*commandBuffer)
        .setWaitSemaphores(*waitSemaphore).
        setSignalSemaphores(*signalSemaphore)
        .setPWaitDstStageMask(waitDstStageMask), fence);
}

auto Gpu::compileShader(const std::filesystem::path &path) -> Shader {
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

uint32_t Gpu::GetGraphicsQueueFamilyIndex() {
    return graphics_queue_family_index_;
}

auto Gpu::waitIdle() -> void {
    device_->waitIdle();
}

auto Gpu::createPipelineLayout(
    std::span<const vk::DescriptorSetLayout> descriptor_set_layouts) ->
    vk::raii::PipelineLayout {
    return device_->createPipelineLayout(vk::PipelineLayoutCreateInfo{}
        .setSetLayouts(descriptor_set_layouts));
}

auto Gpu::createGraphicsPipeline(vk::raii::PipelineLayout &pipeline_layout, Shader &vertexShader,
                                 Shader &fragmentShader,
                                 std::span<const vk::VertexInputAttributeDescription> attribute_descriptions,
                                 std::span<const vk::VertexInputBindingDescription> binding_descriptions) ->
    vk::raii::Pipeline {
    auto stages = std::array{
        vk::PipelineShaderStageCreateInfo{}
        .setStage(vertexShader.stage)
        .setModule(vertexShader.module)
        .setPName("main"),
        vk::PipelineShaderStageCreateInfo{}
        .setStage(fragmentShader.stage)
        .setModule(fragmentShader.module)
        .setPName("main"),
    };
    std::array dynamicStates{
        vk::DynamicState::eViewport,
        vk::DynamicState::eScissor,
    };
    auto vertexInputState = vk::PipelineVertexInputStateCreateInfo{}
            .setVertexAttributeDescriptions(
                attribute_descriptions)
            .setVertexBindingDescriptions(binding_descriptions);
    auto multipleSampleState = vk::PipelineMultisampleStateCreateInfo{}.setRasterizationSamples(
        vk::SampleCountFlagBits::e1);
    auto rasterizationState = vk::PipelineRasterizationStateCreateInfo{}.setLineWidth(1);
    auto input_assembly_state = vk::PipelineInputAssemblyStateCreateInfo{}
            .setTopology(vk::PrimitiveTopology::eTriangleList);
    auto viewportState = vk::PipelineViewportStateCreateInfo{}
            .setViewportCount(1)
            .setScissorCount(1);
    return device_->createGraphicsPipeline(nullptr, vk::GraphicsPipelineCreateInfo{}
                                           .setStages(stages)
                                           .setLayout(pipeline_layout)
                                           .setPDynamicState(
                                               &vk::PipelineDynamicStateCreateInfo{}.setDynamicStates(dynamicStates)
                                           )
                                           .setPVertexInputState(&vertexInputState)
                                           .setPMultisampleState(&multipleSampleState)
                                           .setPRasterizationState(&rasterizationState)
                                           .setPInputAssemblyState(&input_assembly_state)
                                           .setPViewportState(&viewportState)
    );
}

auto Gpu::createStagingBuffer(std::span<const std::byte> data, vk::BufferUsageFlags buffer_usage_flags) -> Buffer {
    VkBufferCreateInfo bufCreateInfo = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufCreateInfo.size = data.size();
    bufCreateInfo.usage = static_cast<VkBufferUsageFlags>(buffer_usage_flags);
    VmaAllocationCreateInfo allocCreateInfo = {};
    allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                            VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VkBuffer buf;
    VmaAllocation alloc;
    VmaAllocationInfo allocInfo;
    vmaCreateBuffer(allocator_.get(), &bufCreateInfo, &allocCreateInfo, &buf, &alloc, &allocInfo);

    std::memcpy(allocInfo.pMappedData, data.data(), data.size());

    return {
        vk::raii::Buffer{*device_, buf},
        UniqueVmaAllocation{alloc, VmaAllocationDeleter{allocator_.get()}},
        allocInfo
    };
}

auto Gpu::createDescriptorSetLayout(
    std::span<vk::DescriptorSetLayoutBinding> bindings) -> vk::raii::DescriptorSetLayout {
    return {
        *device_, vk::DescriptorSetLayoutCreateInfo{}
        .setBindings(bindings)
        .setFlags(vk::DescriptorSetLayoutCreateFlagBits::ePushDescriptor)
    };
}

