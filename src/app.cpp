#include "app.hpp"

#include <ranges>
#include <glm/gtc/matrix_transform.hpp>
#include <SDL3/SDL_timer.h>

App::App(std::span<char *>) {
}

struct Vertex {
    glm::vec2 pos;
    glm::vec3 color;
    glm::vec2 texCoord;

    static vk::VertexInputBindingDescription getBindingDescription() {
        return vk::VertexInputBindingDescription{}.setStride(sizeof(Vertex));
    }


    static std::array<vk::VertexInputAttributeDescription, 3> getAttributeDescriptions() {
        return {
            vk::VertexInputAttributeDescription{}
            .setFormat(vk::Format::eR32G32Sfloat),
            vk::VertexInputAttributeDescription{}
            .setFormat(vk::Format::eR32G32B32Sfloat)
            .setLocation(1)
            .setOffset(offsetof(Vertex, color)),
            vk::VertexInputAttributeDescription{}
            .setFormat(vk::Format::eR32G32Sfloat)
            .setLocation(2)
            .setOffset(offsetof(Vertex, texCoord))
        };
    }
};

struct UniformBufferObject {
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

auto App::Init() -> SDL_AppResult {
    window_.emplace("Codotaku App", glm::ivec2{800, 600});
    window2_.emplace("Codotaku App 2", glm::ivec2{800, 600});
    gpu_.emplace(*window_);

    sampler_.emplace(gpu_->createSampler());
    texture_.emplace(gpu_->loadTexture("assets/texture.jpg", *sampler_));

    static_assert(std::is_trivially_copyable_v<Vertex>);

    const std::vector<Vertex> vertices = {
        {{-0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
        {{0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
        {{0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
        {{-0.5f, 0.5f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}}
    };


    constexpr std::array indices = {
        0u, 1u, 2u, 2u, 3u, 0u
    };

    mesh_.emplace(gpu_->loadMesh(std::span{vertices}, std::span{indices}));

    UniformBufferObject uniform{};

    for (auto i = 0; i < 2; ++i)
        uniform_buffers_.emplace_back(
            gpu_->createStagingBuffer(std::as_bytes(std::span{&uniform, 1}),
                                      vk::BufferUsageFlagBits::eUniformBuffer));

    vertex_shader_.emplace(gpu_->compileShader("shaders/triangle.vert"));
    fragment_shader_.emplace(gpu_->compileShader("shaders/triangle.frag"));
    std::array bindings{
        vk::DescriptorSetLayoutBinding{}
        .setDescriptorType(vk::DescriptorType::eUniformBuffer)
        .setDescriptorCount(1)
        .setStageFlags(vk::ShaderStageFlagBits::eVertex),
        vk::DescriptorSetLayoutBinding{}
        .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
        .setDescriptorCount(1)
        .setStageFlags(vk::ShaderStageFlagBits::eFragment)
        .setBinding(1)
    };
    descriptor_set_layouts_.emplace_back(gpu_->createDescriptorSetLayout(bindings));
    auto descriptor_set_layouts = descriptor_set_layouts_
                                  | std::views::transform([](vk::raii::DescriptorSetLayout &x) { return *x; })
                                  | std::ranges::to<std::vector<vk::DescriptorSetLayout> >();
    pipeline_layout_.emplace(gpu_->createPipelineLayout(descriptor_set_layouts));
    pipeline_.emplace(gpu_->createGraphicsPipeline(*pipeline_layout_, *vertex_shader_, *fragment_shader_,
                                                   Vertex::getAttributeDescriptions(),
                                                   std::array{Vertex::getBindingDescription()}));
    renderer_.emplace(*gpu_, *window_);
    renderer2_.emplace(*gpu_, *window2_);
    window_->Show();
    window2_->Show();
    return SDL_APP_CONTINUE;
}

auto App::Event(SDL_Event *event) -> SDL_AppResult {
    switch (event->type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            return SDL_APP_SUCCESS;
        default:
            return SDL_APP_CONTINUE;
    }
}

auto App::Iterate() -> SDL_AppResult {
    auto time = SDL_GetTicks() / 1000.0f;
    UniformBufferObject uniform{
        .model = glm::rotate(glm::mat4(1.0f), time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f)),
        .view = glm::lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)),
        .proj = glm::perspective(glm::radians(45.0f), 800.f / 600.f, 0.1f, 10.0f),
    };

    renderer_->render(*pipeline_, *pipeline_layout_, {0.01f, 0.01f, 0.01f, 1.0f}, *mesh_,
                      std::span{uniform_buffers_}, std::as_bytes(std::span{&uniform, 1}), *texture_);
    renderer2_->render(*pipeline_, *pipeline_layout_, {0.01f, 0.01f, 0.01f, 1.0f}, *mesh_,
                       std::span{uniform_buffers_}, std::as_bytes(std::span{&uniform, 1}), *texture_);
    return SDL_APP_CONTINUE;
}

auto App::Quit(SDL_AppResult result) -> void {
    gpu_->waitIdle();
}
