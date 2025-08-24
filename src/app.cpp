#include "app.hpp"

App::App(std::span<char *>) {
}

struct Vertex {
    glm::vec2 pos;
    glm::vec3 color;

    static vk::VertexInputBindingDescription getBindingDescription() {
        return vk::VertexInputBindingDescription{}.setStride(sizeof(Vertex));
    }


    static std::array<vk::VertexInputAttributeDescription, 2> getAttributeDescriptions() {
        return {
            vk::VertexInputAttributeDescription{}
            .setFormat(vk::Format::eR32G32Sfloat),
            vk::VertexInputAttributeDescription{}
            .setFormat(vk::Format::eR32G32B32Sfloat)
            .setLocation(1)
            .setOffset(offsetof(Vertex, color)),
        };
    }
};


auto App::Init() -> SDL_AppResult {
    window_.emplace("Codotaku App", glm::ivec2{800, 600});
    gpu_.emplace(*window_);

    static_assert(std::is_trivially_copyable_v<Vertex>);

    constexpr std::array vertices = {
        Vertex{{0.0f, -0.5f}, {1.0f, 0.0f, 0.0f}},
        Vertex{{0.5f, 0.5f}, {0.0f, 1.0f, 0.0f}},
        Vertex{{-0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}}
    };

    constexpr std::array indices = {
        0u, 1u, 2u
    };

    vertex_buffer_.emplace(
        gpu_->createStagingBuffer(std::as_bytes(std::span{vertices}), vk::BufferUsageFlagBits::eVertexBuffer));

    index_buffer_.emplace(
        gpu_->createStagingBuffer(std::as_bytes(std::span{indices}), vk::BufferUsageFlagBits::eIndexBuffer));

    vertex_shader_.emplace(gpu_->compileShader("shaders/triangle.vert"));
    fragment_shader_.emplace(gpu_->compileShader("shaders/triangle.frag"));
    pipeline_layout_.emplace(gpu_->createPipelineLayout());
    pipeline_.emplace(gpu_->createGraphicsPipeline(*pipeline_layout_, *vertex_shader_, *fragment_shader_,
                                                   Vertex::getAttributeDescriptions(),
                                                   std::array{Vertex::getBindingDescription()}));
    renderer_.emplace(*gpu_, *window_);
    window_->Show();
    return SDL_APP_CONTINUE;
}

auto App::Event(SDL_Event *event) -> SDL_AppResult {
    switch (event->type) {
        case SDL_EVENT_QUIT:
            return SDL_APP_SUCCESS;
        default:
            return SDL_APP_CONTINUE;
    }
}

auto App::Iterate() -> SDL_AppResult {
    renderer_->render(*pipeline_, {0.01f, 0.01f, 0.01f, 1.0f}, *vertex_buffer_, *index_buffer_, 3);
    return SDL_APP_CONTINUE;
}

auto App::Quit(SDL_AppResult result) -> void {
    gpu_->waitIdle();
}
