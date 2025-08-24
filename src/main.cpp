#include <memory>
#include <SDL3/SDL_main.h>

#include "app.hpp"

SDL_AppResult SDL_AppInit(void **appstate, const int argc, char *argv[]) {
    auto app = std::make_unique<App>(std::span{argv, static_cast<std::size_t>(argc)});
    const auto result = app->Init();
    *appstate = app.release();
    return result;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {
    auto app = static_cast<App *>(appstate);
    return app->Event(event);
}

SDL_AppResult SDL_AppIterate(void *appstate) {
    auto app = static_cast<App *>(appstate);
    return app->Iterate();
}

void SDL_AppQuit(void *appstate, SDL_AppResult result) {
    std::unique_ptr<App> app{static_cast<App *>(appstate)};
    app->Quit(result);
}
