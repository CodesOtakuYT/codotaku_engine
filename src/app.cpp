#include "app.hpp"

App::App(std::span<char *>) {
}

auto App::Init() -> SDL_AppResult {
    window_.emplace("Codotaku App", glm::ivec2{800, 600});
    gpu_.emplace(*window_);
    vertex_shader_.emplace(gpu_->compileShader("shaders/triangle.vert"));
    fragment_shader_.emplace(gpu_->compileShader("shaders/triangle.frag"));
    pipeline_layout_.emplace(gpu_->createPipelineLayout());
    pipeline_.emplace(gpu_->createGraphicsPipeline(*pipeline_layout_, *vertex_shader_, *fragment_shader_));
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
    renderer_->render(*pipeline_, {0.01f, 0.01f, 0.01f, 1.0f});
    return SDL_APP_CONTINUE;
}

auto App::Quit(SDL_AppResult result) -> void {
    gpu_->waitIdle();
}
