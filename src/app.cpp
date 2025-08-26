#include "app.hpp"

#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_vulkan.h>

#include <glm/gtc/matrix_transform.hpp>
#include <ranges>

app::app(std::span<char *>) {}

struct vertex {
  glm::vec2 pos;
  glm::vec3 color;
  glm::vec2 tex_coord;

  static auto get_binding_description() -> vk::VertexInputBindingDescription {
    return vk::VertexInputBindingDescription{}.setStride(sizeof(vertex));
  }

  static auto get_attribute_descriptions()
      -> std::array<vk::VertexInputAttributeDescription, 3> {
    return {vk::VertexInputAttributeDescription{}.setFormat(
                vk::Format::eR32G32Sfloat),
            vk::VertexInputAttributeDescription{}
                .setFormat(vk::Format::eR32G32B32Sfloat)
                .setLocation(1)
                .setOffset(offsetof(vertex, color)),
            vk::VertexInputAttributeDescription{}
                .setFormat(vk::Format::eR32G32Sfloat)
                .setLocation(2)
                .setOffset(offsetof(vertex, tex_coord))};
  }
};

struct uniform_buffer_object {
  glm::mat4 model;
  glm::mat4 view;
  glm::mat4 proj;
};

auto app::init() -> SDL_AppResult {
  window_.emplace("Codotaku App", glm::ivec2{800, 600});
  window2_.emplace("Codotaku App 2", glm::ivec2{800, 600});
  gpu_.emplace();

  sampler_.emplace(gpu_->create_sampler());
  texture_.emplace(gpu_->load_texture("assets/texture.jpg", *sampler_));

  static_assert(std::is_trivially_copyable_v<vertex>);

  std::vector<vertex> const vertices = {
      {{-0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
      {{0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
      {{0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
      {{-0.5f, 0.5f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}}};

  constexpr std::array indices = {0u, 1u, 2u, 2u, 3u, 0u};

  mesh_.emplace(gpu_->load_mesh(std::span{vertices}, std::span{indices}));

  uniform_buffer_object uniform{};

  for (auto i = 0; i < 2; ++i)
    uniform_buffers_.emplace_back(
        gpu_->create_staging_buffer(std::as_bytes(std::span{&uniform, 1}),
                                    vk::BufferUsageFlagBits::eUniformBuffer));

  vertex_shader_.emplace(gpu_->compile_shader("shaders/triangle.vert"));
  fragment_shader_.emplace(gpu_->compile_shader("shaders/triangle.frag"));
  std::array bindings{
      vk::DescriptorSetLayoutBinding{}
          .setDescriptorType(vk::DescriptorType::eUniformBuffer)
          .setDescriptorCount(1)
          .setStageFlags(vk::ShaderStageFlagBits::eVertex),
      vk::DescriptorSetLayoutBinding{}
          .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
          .setDescriptorCount(1)
          .setStageFlags(vk::ShaderStageFlagBits::eFragment)
          .setBinding(1)};
  descriptor_set_layouts_.emplace_back(
      gpu_->create_descriptor_set_layout(bindings));
  auto descriptor_set_layouts =
      descriptor_set_layouts_ |
      std::views::transform(
          [](vk::raii::DescriptorSetLayout const &x) { return *x; }) |
      std::ranges::to<std::vector<vk::DescriptorSetLayout> >();
  pipeline_layout_.emplace(
      gpu_->create_pipeline_layout(descriptor_set_layouts));
  pipeline_.emplace(gpu_->create_graphics_pipeline(
      *pipeline_layout_, *vertex_shader_, *fragment_shader_,
      vertex::get_attribute_descriptions(),
      std::array{vertex::get_binding_description()}));
  renderer_.emplace(*gpu_, *window_);
  renderer2_.emplace(*gpu_, *window2_);
  window_->show();
  window2_->show();
  return SDL_APP_CONTINUE;
}

// ReSharper disable once CppMemberFunctionMayBeStatic
auto app::event(SDL_Event const *event) -> SDL_AppResult {
  switch (event->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      return SDL_APP_SUCCESS;
    default:
      return SDL_APP_CONTINUE;
  }
}

auto app::iterate() -> SDL_AppResult {
  auto const time = static_cast<float>(SDL_GetTicks()) / 1000.0f;
  uniform_buffer_object uniform{
      .model = rotate(glm::mat4(1.0f), time * glm::radians(90.0f),
                      glm::vec3(0.0f, 0.0f, 1.0f)),
      .view = lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f),
                     glm::vec3(0.0f, 0.0f, 1.0f)),
      .proj = glm::perspective(glm::radians(45.0f), 800.f / 600.f, 0.1f, 10.0f),
  };

  renderer_->render(*pipeline_, *pipeline_layout_, {0.01f, 0.01f, 0.01f, 1.0f},
                    *mesh_, std::span{uniform_buffers_},
                    std::as_bytes(std::span{&uniform, 1}), *texture_);
  renderer2_->render(*pipeline_, *pipeline_layout_, {0.01f, 0.01f, 0.01f, 1.0f},
                     *mesh_, std::span{uniform_buffers_},
                     std::as_bytes(std::span{&uniform, 1}), *texture_);
  return SDL_APP_CONTINUE;
}

auto app::quit(SDL_AppResult) const -> void { gpu_->wait_idle(); }
