#include <ranges>
#include <renderer.hpp>

renderer::renderer(gpu &gpu, window const &window)
    : gpu_(gpu),
      surface_{gpu.create_surface(window)},
      swapchain_{gpu.create_swapchain(surface_, window.get_size())} {
  graphics_command_pool_.emplace(
      gpu.create_command_pool(gpu.get_graphics_queue_family_index()));

  for (auto cbs = gpu.allocate_command_buffers(*graphics_command_pool_,
                                               in_flight_frame_count);
       auto &&[frame, cb] :
       std::views::zip(frame_resources_, std::views::as_rvalue(cbs)))
    frame.emplace(std::move(cb), gpu.create_semaphore(), gpu.create_semaphore(),
                  gpu.create_fence());
}

auto renderer::render(vk::raii::Pipeline const &graphics_pipeline,
                      vk::raii::PipelineLayout const &graphics_pipeline_layout,
                      glm::vec4 clear_color, mesh &mesh,
                      std::span<buffer> const uniform_buffers,
                      std::span<std::byte const> const uniform,
                      texture const &texture) -> void {
  auto const &frame = frame_resources_[frame_index_];
  gpu_.wait_for_fence({*frame->in_flight_fence});
  auto [image, imageView] =
      swapchain_.acquire_image(frame->image_available_semaphore);
  gpu_.reset_fence({*frame->in_flight_fence});

  auto const uniform_buffer = &uniform_buffers[frame_index_];
  auto dst = std::span{
      static_cast<std::byte *>(uniform_buffer->allocation_info.pMappedData),
      uniform.size()};
  auto src = std::as_bytes(std::span{uniform});
  std::ranges::copy(src, dst.begin());

  frame->graphics_command_buffer.reset();
  frame->graphics_command_buffer.begin(vk::CommandBufferBeginInfo{}.setFlags(
      vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

  gpu::transition_image_state(frame->graphics_command_buffer, image,
                              image_state::none(), image_state::render());

  frame->graphics_command_buffer.beginRendering(
      vk::RenderingInfo{}
          .setRenderArea(vk::Rect2D{}.setExtent({800, 600}))
          .setLayerCount(1)
          .setColorAttachments(
              vk::RenderingAttachmentInfo{}
                  .setImageView(*imageView)
                  .setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
                  .setLoadOp(vk::AttachmentLoadOp::eClear)
                  .setClearValue(vk::ClearValue{}.setColor(vk::ClearColorValue{
                      std::array{clear_color[0], clear_color[1], clear_color[2],
                                 clear_color[3]}}))));

  frame->graphics_command_buffer.setViewport(
      0, vk::Viewport{}.setWidth(800.0f).setHeight(600.0f).setMaxDepth(1.0f));
  frame->graphics_command_buffer.setScissor(
      0, vk::Rect2D{}.setOffset({0, 0}).setExtent({800, 600}));
  frame->graphics_command_buffer.bindPipeline(vk::PipelineBindPoint::eGraphics,
                                              graphics_pipeline);
  frame->graphics_command_buffer.bindVertexBuffers(
      0, {mesh.vertex_buffer.handle}, {0});
  frame->graphics_command_buffer.bindIndexBuffer(mesh.index_buffer.handle, 0,
                                                 vk::IndexType::eUint32);
  std::array const descriptors{
      vk::WriteDescriptorSet{}
          .setDescriptorType(vk::DescriptorType::eUniformBuffer)
          .setDescriptorCount(1)
          .setBufferInfo(vk::DescriptorBufferInfo{}
                             .setBuffer(uniform_buffer->handle)
                             .setRange(vk::WholeSize)),
      vk::WriteDescriptorSet{}
          .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
          .setDescriptorCount(1)
          .setImageInfo(
              vk::DescriptorImageInfo{}
                  .setImageView(*texture.view)
                  .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
                  .setSampler(texture.sampler))
          .setDstBinding(1)};
  frame->graphics_command_buffer.pushDescriptorSet(
      vk::PipelineBindPoint::eGraphics, graphics_pipeline_layout, 0,
      descriptors);
  frame->graphics_command_buffer.drawIndexed(mesh.index_count, 1, 0, 0, 0);
  frame->graphics_command_buffer.endRendering();

  gpu::transition_image_state(frame->graphics_command_buffer, image,
                              image_state::render(), image_state::present());

  frame->graphics_command_buffer.end();
  constexpr auto wait_stage =
      vk::PipelineStageFlags{vk::PipelineStageFlagBits::eColorAttachmentOutput};
  gpu_.submit_command_buffer(
      frame->graphics_command_buffer, frame->image_available_semaphore,
      frame->render_finished_semaphore, &wait_stage, frame->in_flight_fence);

  swapchain_.present(frame->render_finished_semaphore);
  frame_index_ = (frame_index_ + 1) % in_flight_frame_count;
}
