#include <functional>
#include <gpu.hpp>
#include <ranges>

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
    vk::StructureChain<vk::DeviceCreateInfo, vk::PhysicalDeviceVulkan13Features> device_create_info;
    device_create_info.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering = true;

    device_.emplace(*physicalDevice_, device_create_info.get<vk::DeviceCreateInfo>()
                    .setQueueCreateInfos({
                        vk::DeviceQueueCreateInfo{}
                        .setQueueFamilyIndex(graphics_queue_family_index_)
                        .setQueuePriorities(priority)
                    }).setPEnabledExtensionNames(requiredExtensions));
    queue_.emplace(*device_, graphics_queue_family_index_, 0);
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

auto Gpu::present(vk::raii::SwapchainKHR &swapchain, uint32_t imageIndex, vk::raii::Semaphore &waitSemaphore) -> void {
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

uint32_t Gpu::GetGraphicsQueueFamilyIndex() {
    return graphics_queue_family_index_;
}

auto Gpu::waitIdle() -> void {
    device_->waitIdle();
}

auto Gpu::createPipelineLayout() -> vk::raii::PipelineLayout {
    return device_->createPipelineLayout(vk::PipelineLayoutCreateInfo{});
}

auto Gpu::createGraphicsPipeline(vk::raii::PipelineLayout &pipeline_layout, Shader &vertexShader,
                                 Shader &fragmentShader) -> vk::raii::Pipeline {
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
    auto vertexInputState = vk::PipelineVertexInputStateCreateInfo{};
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
