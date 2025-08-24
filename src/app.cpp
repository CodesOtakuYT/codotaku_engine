#include "app.hpp"

App::App(std::span<char *>) {
}

auto App::Init() -> SDL_AppResult {
    window_.emplace("Codotaku App", glm::ivec2{800, 600});
    gpu_.emplace(*window_);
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
    renderer_->render();
    return SDL_APP_CONTINUE;
}

auto App::Quit(SDL_AppResult result) -> void {
}
