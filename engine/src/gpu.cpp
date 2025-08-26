#include <SDL3_image/SDL_image.h>

#include <fstream>
#include <functional>
#include <gpu.hpp>
#include <print>
#include <ranges>

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 1
#define VMA_IMPLEMENTATION
#include <iostream>

#include "vk_mem_alloc.h"

auto image_state::none() -> image_state {
  return {
      vk::ImageLayout::eUndefined, vk::PipelineStageFlagBits::eTopOfPipe, {}};
}

auto image_state::clear() -> image_state {
  return {vk::ImageLayout::eTransferDstOptimal,
          vk::PipelineStageFlagBits::eTransfer,
          vk::AccessFlagBits::eTransferWrite};
}

auto image_state::render() -> image_state {
  return {vk::ImageLayout::eColorAttachmentOptimal,
          vk::PipelineStageFlagBits::eColorAttachmentOutput,
          vk::AccessFlagBits::eColorAttachmentWrite};
}

auto image_state::present() -> image_state {
  return {vk::ImageLayout::ePresentSrcKHR,
          vk::PipelineStageFlagBits::eBottomOfPipe,
          {}};
}

auto make_instance(vk::raii::Context &context,
                   std::span<char const *const> required_extensions)
    -> vk::raii::Instance {
  return {context,
          vk::InstanceCreateInfo{}
              .setPApplicationInfo(
                  &vk::ApplicationInfo{}.setApiVersion(vk::ApiVersion14))
              .setPEnabledExtensionNames(required_extensions)};
}

auto select_physical_device(vk::raii::Instance const &instance,
                            vk::QueueFlags const required_queue_flags)
    -> std::optional<std::pair<vk::raii::PhysicalDevice, uint32_t> > {
  for (auto const &physical_device : instance.enumeratePhysicalDevices())
    for (auto [queue_family_index, queue_family] :
         physical_device.getQueueFamilyProperties() | std::views::enumerate)
      if ((queue_family.queueFlags & required_queue_flags) ==
              required_queue_flags &&
          window::support_presentation(
              instance, physical_device,
              static_cast<uint32_t>(queue_family_index)))
        return {{physical_device, queue_family_index}};

  return {};
}

gpu::gpu()
    : instance_(
          make_instance(context_, window::get_instance_required_extensions())) {
  auto physical_device_and_queue_family =
      select_physical_device(instance_, vk::QueueFlagBits::eGraphics);
  if (!physical_device_and_queue_family)
    throw std::runtime_error("No suitable physical device found");
  physical_device_.emplace(physical_device_and_queue_family->first);
  graphics_queue_family_index_ = physical_device_and_queue_family->second;
  float priority = 1.0f;
  std::array required_extensions = {
      VK_KHR_SWAPCHAIN_EXTENSION_NAME,
  };
  vk::StructureChain<vk::DeviceCreateInfo, vk::PhysicalDeviceVulkan13Features,
                     vk::PhysicalDeviceVulkan14Features>
      device_create_info;
  device_create_info.get<vk::PhysicalDeviceVulkan13Features>()
      .dynamicRendering = true;
  device_create_info.get<vk::PhysicalDeviceVulkan14Features>().pushDescriptor =
      true;

  device_.emplace(
      *physical_device_,
      device_create_info.get<vk::DeviceCreateInfo>()
          .setQueueCreateInfos(
              {vk::DeviceQueueCreateInfo{}
                   .setQueueFamilyIndex(graphics_queue_family_index_)
                   .setQueuePriorities(priority)})
          .setPEnabledExtensionNames(required_extensions));
  queue_.emplace(*device_, graphics_queue_family_index_, 0);

  VmaVulkanFunctions vulkan_functions = {};
  vulkan_functions.vkGetInstanceProcAddr =
      instance_.getDispatcher()->vkGetInstanceProcAddr;
  vulkan_functions.vkGetDeviceProcAddr =
      device_->getDispatcher()->vkGetDeviceProcAddr;

  VmaAllocatorCreateInfo allocator_create_info = {};
  allocator_create_info.vulkanApiVersion = VK_API_VERSION_1_4;
  allocator_create_info.physicalDevice = **physical_device_;
  allocator_create_info.device = **device_;
  allocator_create_info.instance = *instance_;
  allocator_create_info.pVulkanFunctions = &vulkan_functions;

  VmaAllocator allocator;
  if (vmaCreateAllocator(&allocator_create_info, &allocator) != VK_SUCCESS)
    throw std::runtime_error("Failed to create VMA allocator");
  allocator_.reset(allocator);

  command_pool_.emplace(create_command_pool(graphics_queue_family_index_));
  command_buffers_.emplace(allocate_command_buffers(*command_pool_, 1));
}

auto gpu::create_swapchain(vk::raii::SurfaceKHR const &surface, glm::ivec2 size)
    -> swapchain {
  auto const surface_capabilities =
      physical_device_->getSurfaceCapabilitiesKHR(surface);
  vk::raii::SwapchainKHR swapchain{
      *device_,
      vk::SwapchainCreateInfoKHR{}
          .setSurface(surface)
          .setClipped(true)
          .setImageFormat(vk::Format::eR8G8B8A8Srgb)
          .setImageArrayLayers(1)
          .setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
          .setImageExtent(vk::Extent2D{}
                              .setWidth(static_cast<uint32_t>(size[0]))
                              .setHeight(static_cast<uint32_t>(size[1])))
          .setMinImageCount(surface_capabilities.minImageCount + 1)};
  return {*this, std::move(swapchain)};
}

auto gpu::create_image_view(vk::Image const image, vk::Format const format)
    -> vk::raii::ImageView {
  return {*device_, vk::ImageViewCreateInfo{}
                        .setImage(image)
                        .setViewType(vk::ImageViewType::e2D)
                        .setFormat(format)
                        .setSubresourceRange(
                            vk::ImageSubresourceRange{}
                                .setAspectMask(vk::ImageAspectFlagBits::eColor)
                                .setLevelCount(1)
                                .setLayerCount(1))};
}

auto gpu::create_semaphore() -> vk::raii::Semaphore {
  return {*device_, vk::SemaphoreCreateInfo{}};
}

auto gpu::create_fence() -> vk::raii::Fence {
  return {*device_,
          vk::FenceCreateInfo{}.setFlags(vk::FenceCreateFlagBits::eSignaled)};
}

auto gpu::create_command_pool(uint32_t const queue_family_index)
    -> vk::raii::CommandPool {
  return {*device_,
          vk::CommandPoolCreateInfo{}
              .setQueueFamilyIndex(queue_family_index)
              .setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer |
                        vk::CommandPoolCreateFlagBits::eTransient)};
}

auto gpu::allocate_command_buffers(vk::raii::CommandPool const &command_pool,
                                   uint32_t const count)
    -> vk::raii::CommandBuffers {
  return {*device_, vk::CommandBufferAllocateInfo{}
                        .setCommandPool(command_pool)
                        .setCommandBufferCount(count)};
}

auto gpu::present(vk::raii::SwapchainKHR const &swapchain, uint32_t image_index,
                  vk::raii::Semaphore const &wait_semaphore) const -> void {
  (void)queue_->presentKHR(vk::PresentInfoKHR{}
                               .setSwapchains(*swapchain)
                               .setImageIndices(image_index)
                               .setWaitSemaphores(*wait_semaphore));
}

auto gpu::wait_for_fence(vk::ArrayProxy<vk::Fence const> const &fences) const
    -> void {
  (void)device_->waitForFences(fences, VK_TRUE,
                               std::numeric_limits<uint64_t>::max());
}

auto gpu::reset_fence(vk::ArrayProxy<vk::Fence const> const &fences) const
    -> void {
  device_->resetFences(fences);
}

auto gpu::submit_command_buffer(
    vk::raii::CommandBuffer const &command_buffer,
    vk::raii::Semaphore const &wait_semaphore,
    vk::raii::Semaphore const &signal_semaphore,
    vk::PipelineStageFlags const *wait_dst_stage_mask,
    vk::raii::Fence const &fence) const -> void {
  queue_->submit(vk::SubmitInfo{}
                     .setCommandBuffers(*command_buffer)
                     .setWaitSemaphores(*wait_semaphore)
                     .setSignalSemaphores(*signal_semaphore)
                     .setPWaitDstStageMask(wait_dst_stage_mask),
                 fence);
}

auto gpu::compile_shader(std::filesystem::path const &path) const -> shader {
  std::ifstream file{path, std::ios::binary | std::ios::ate};
  if (!file.is_open())
    throw std::runtime_error("Failed to open shader file: " + path.string());
  std::streamsize size = file.tellg();
  file.seekg(0, std::ios::beg);
  std::vector<char> buffer(static_cast<std::size_t>(size));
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

  auto result = shader_compiler_.CompileGlslToSpv(
      buffer.data(), buffer.size(), shader_kind, path.string().c_str());
  if (result.GetCompilationStatus() != shaderc_compilation_status_success)
    throw std::runtime_error("Failed to compile shader: " +
                             result.GetErrorMessage());

  std::vector code(result.cbegin(), result.cend());
  auto module{
      device_->createShaderModule(vk::ShaderModuleCreateInfo{}.setCode(code))};

  return {
      std::move(code),
      std::move(module),
      stage,
  };
}

auto gpu::run_commands(std::function<void(vk::raii::CommandBuffer &)> const &f)
    -> void {
  auto const command_buffer = &command_buffers_->front();
  command_buffer->begin(vk::CommandBufferBeginInfo{}.setFlags(
      vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

  f(*command_buffer);

  command_buffer->end();
  queue_->submit(vk::SubmitInfo{}.setCommandBuffers(**command_buffer));
  queue_->waitIdle();
  command_buffer->reset();
}

auto gpu::load_texture(std::filesystem::path const &path,
                       vk::Sampler const sampler) -> texture {
  auto const initial_surface = IMG_Load(path.string().c_str());
  if (!initial_surface)
    throw std::runtime_error(
        std::format("Couldn't load image {}", path.string()));
  auto const surface =
      SDL_ConvertSurface(initial_surface, SDL_PIXELFORMAT_RGBA32);
  if (!surface)
    throw std::runtime_error(
        std::format("Couldn't convert image {}", path.string()));
  SDL_DestroySurface(initial_surface);

  auto const width = static_cast<size_t>(surface->w);
  auto const height = static_cast<size_t>(surface->h);

  auto const staging_buffer = create_staging_buffer(
      std::as_bytes(
          std::span{static_cast<std::byte *>(surface->pixels),
                    static_cast<size_t>(surface->w * surface->h * 4)}),
      vk::BufferUsageFlagBits::eTransferSrc);

  SDL_DestroySurface(surface);

  auto texture = create_image(
      {static_cast<float>(width), static_cast<float>(height)},
      vk::Format::eR8G8B8A8Srgb, vk::ImageUsageFlagBits::eSampled, sampler);

  run_commands([&](vk::raii::CommandBuffer const &command_buffer) {
    transition_image_state(
        command_buffer, texture.handle,
        image_state{.layout = vk::ImageLayout::eUndefined,
                    .stage = vk::PipelineStageFlagBits::eTopOfPipe,
                    .access = {}},
        {.layout = vk::ImageLayout::eTransferDstOptimal,
         .stage = vk::PipelineStageFlagBits::eTransfer,
         .access = vk::AccessFlagBits::eTransferWrite});
    command_buffer.copyBufferToImage(
        *staging_buffer.handle, texture.handle,
        vk::ImageLayout::eTransferDstOptimal,
        vk::BufferImageCopy{}
            .setImageSubresource(
                vk::ImageSubresourceLayers{}
                    .setAspectMask(vk::ImageAspectFlagBits::eColor)
                    .setLayerCount(1))
            .setImageExtent(vk::Extent3D{}
                                .setWidth(static_cast<uint32_t>(width))
                                .setHeight(static_cast<uint32_t>(height))
                                .setDepth(1)));
    transition_image_state(command_buffer, texture.handle,
                           {.layout = vk::ImageLayout::eTransferDstOptimal,
                            .stage = vk::PipelineStageFlagBits::eTransfer,
                            .access = vk::AccessFlagBits::eTransferWrite},
                           {.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
                            .stage = vk::PipelineStageFlagBits::eFragmentShader,
                            .access = vk::AccessFlagBits::eShaderRead});
  });

  return texture;
}

auto gpu::get_graphics_queue_family_index() const -> uint32_t {
  return graphics_queue_family_index_;
}

auto gpu::wait_idle() const -> void { device_->waitIdle(); }

auto gpu::create_pipeline_layout(
    std::span<vk::DescriptorSetLayout const> descriptor_set_layouts) const
    -> vk::raii::PipelineLayout {
  return device_->createPipelineLayout(
      vk::PipelineLayoutCreateInfo{}.setSetLayouts(descriptor_set_layouts));
}

auto gpu::create_graphics_pipeline(
    vk::raii::PipelineLayout const &pipeline_layout,
    shader const &vertex_shader, shader const &fragment_shader,
    std::span<vk::VertexInputAttributeDescription const> attribute_descriptions,
    std::span<vk::VertexInputBindingDescription const> binding_descriptions)
    const -> vk::raii::Pipeline {
  auto stages = std::array{
      vk::PipelineShaderStageCreateInfo{}
          .setStage(vertex_shader.stage)
          .setModule(vertex_shader.module)
          .setPName("main"),
      vk::PipelineShaderStageCreateInfo{}
          .setStage(fragment_shader.stage)
          .setModule(fragment_shader.module)
          .setPName("main"),
  };
  std::array dynamic_states{
      vk::DynamicState::eViewport,
      vk::DynamicState::eScissor,
  };
  auto const vertex_input_state =
      vk::PipelineVertexInputStateCreateInfo{}
          .setVertexAttributeDescriptions(attribute_descriptions)
          .setVertexBindingDescriptions(binding_descriptions);
  constexpr auto multiple_sample_state =
      vk::PipelineMultisampleStateCreateInfo{}.setRasterizationSamples(
          vk::SampleCountFlagBits::e1);
  constexpr auto rasterization_state =
      vk::PipelineRasterizationStateCreateInfo{}.setLineWidth(1);
  constexpr auto input_assembly_state =
      vk::PipelineInputAssemblyStateCreateInfo{}.setTopology(
          vk::PrimitiveTopology::eTriangleList);
  constexpr auto viewport_state =
      vk::PipelineViewportStateCreateInfo{}.setViewportCount(1).setScissorCount(
          1);
  return device_->createGraphicsPipeline(
      nullptr, vk::GraphicsPipelineCreateInfo{}
                   .setStages(stages)
                   .setLayout(pipeline_layout)
                   .setPDynamicState(
                       &vk::PipelineDynamicStateCreateInfo{}.setDynamicStates(
                           dynamic_states))
                   .setPVertexInputState(&vertex_input_state)
                   .setPMultisampleState(&multiple_sample_state)
                   .setPRasterizationState(&rasterization_state)
                   .setPInputAssemblyState(&input_assembly_state)
                   .setPViewportState(&viewport_state));
}

auto gpu::create_image(glm::vec2 size, vk::Format const format,
                       vk::ImageUsageFlags const usage_flags,
                       vk::Sampler const sampler) -> texture {
  vk::ImageCreateInfo image_create_info{};
  image_create_info.setImageType(vk::ImageType::e2D)
      .setFormat(format)
      .setUsage(vk::ImageUsageFlagBits::eTransferDst | usage_flags)
      .setExtent(vk::Extent3D{}
                     .setWidth(static_cast<uint32_t>(size[0]))
                     .setHeight(static_cast<uint32_t>(size[1]))
                     .setDepth(1))
      .setArrayLayers(1)
      .setMipLevels(1)
      .setSamples(vk::SampleCountFlagBits::e1);
  VmaAllocationCreateInfo allocation_create_info = {};
  allocation_create_info.usage = VMA_MEMORY_USAGE_GPU_ONLY;

  VkImage image;
  VmaAllocation alloc;
  VmaAllocationInfo allocation_info;
  if (vmaCreateImage(allocator_.get(), &*image_create_info,
                     &allocation_create_info, &image, &alloc,
                     &allocation_info) != VK_SUCCESS)
    throw std::runtime_error("Failed to create image");

  return {
      vk::raii::Image{*device_, image},
      unique_vma_allocation{alloc, vma_allocation_deleter{allocator_.get()}},
      create_image_view(image, format), sampler};
}

auto gpu::create_buffer(vk::DeviceSize const buffer_size,
                        vk::BufferUsageFlags const buffer_usage_flags) const
    -> buffer {
  vk::BufferCreateInfo buffer_create_info{};
  buffer_create_info.size = buffer_size;
  buffer_create_info.usage =
      buffer_usage_flags | vk::BufferUsageFlagBits::eTransferDst;
  VmaAllocationCreateInfo allocation_create_info = {};
  allocation_create_info.usage = VMA_MEMORY_USAGE_GPU_ONLY;

  VkBuffer buf;
  VmaAllocation alloc;
  VmaAllocationInfo allocation_info;
  vmaCreateBuffer(allocator_.get(), &*buffer_create_info,
                  &allocation_create_info, &buf, &alloc, &allocation_info);

  return {
      vk::raii::Buffer{*device_, buf},
      unique_vma_allocation{alloc, vma_allocation_deleter{allocator_.get()}},
      allocation_info};
}

auto gpu::transition_image_state(vk::raii::CommandBuffer const &command_buffer,
                                 vk::Image const image,
                                 image_state const old_state,
                                 image_state const new_state) -> void {
  command_buffer.pipelineBarrier(
      old_state.stage, new_state.stage, {}, {}, {},
      vk::ImageMemoryBarrier{}
          .setOldLayout(old_state.layout)
          .setNewLayout(new_state.layout)
          .setSrcAccessMask(old_state.access)
          .setDstAccessMask(new_state.access)
          .setImage(image)
          .setSubresourceRange(
              vk::ImageSubresourceRange{}
                  .setAspectMask(vk::ImageAspectFlagBits::eColor)
                  .setLevelCount(1)
                  .setLayerCount(1)));
}

auto gpu::load_buffer(std::span<std::byte const> const data,
                      vk::BufferUsageFlags const buffer_usage_flags) -> buffer {
  auto const staging_buffer = create_staging_buffer(data, buffer_usage_flags);
  auto buffer = create_buffer(data.size(), buffer_usage_flags);
  run_commands([&](vk::raii::CommandBuffer const &command_buffer) {
    command_buffer.copyBuffer(*staging_buffer.handle, *buffer.handle,
                              vk::BufferCopy{}.setSize(data.size()));
  });
  return buffer;
}

auto gpu::create_staging_buffer(
    std::span<std::byte const> const data,
    vk::BufferUsageFlags const buffer_usage_flags) const -> buffer {
  vk::BufferCreateInfo buffer_create_info;
  buffer_create_info.setSize(data.size())
      .setUsage(buffer_usage_flags | vk::BufferUsageFlagBits::eTransferSrc);
  constexpr VmaAllocationCreateInfo alloc_create_info = {
      .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
               VMA_ALLOCATION_CREATE_MAPPED_BIT,
      .usage = VMA_MEMORY_USAGE_AUTO,
      .requiredFlags = 0,
      .preferredFlags = 0,
      .memoryTypeBits = 0,
      .pool = nullptr,
      .pUserData = nullptr,
      .priority = 0};

  VkBuffer buffer;
  VmaAllocation allocation;
  VmaAllocationInfo allocation_info;
  vmaCreateBuffer(allocator_.get(), &*buffer_create_info, &alloc_create_info,
                  &buffer, &allocation, &allocation_info);

  auto dst = std::span{static_cast<std::byte *>(allocation_info.pMappedData),
                       data.size()};
  auto src = std::as_bytes(std::span{data});
  std::ranges::copy(src, dst.begin());

  return {vk::raii::Buffer{*device_, buffer},
          unique_vma_allocation{allocation,
                                vma_allocation_deleter{allocator_.get()}},
          allocation_info};
}

auto gpu::create_descriptor_set_layout(
    std::span<vk::DescriptorSetLayoutBinding> bindings)
    -> vk::raii::DescriptorSetLayout {
  return {*device_,
          vk::DescriptorSetLayoutCreateInfo{}.setBindings(bindings).setFlags(
              vk::DescriptorSetLayoutCreateFlagBits::ePushDescriptor)};
}

auto gpu::create_sampler() -> vk::raii::Sampler {
  return {*device_, vk::SamplerCreateInfo{}
                        .setMagFilter(vk::Filter::eLinear)
                        .setMinFilter(vk::Filter::eLinear)
                        .setCompareOp(vk::CompareOp::eAlways)
                        .setMipmapMode(vk::SamplerMipmapMode::eLinear)};
}
