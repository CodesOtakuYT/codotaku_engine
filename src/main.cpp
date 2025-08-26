#include <SDL3/SDL_main.h>

#include <memory>

#include "app.hpp"

// ReSharper disable once CppInconsistentNaming
auto SDL_AppInit(void **appstate, int const argc, char *argv[])
    -> SDL_AppResult {
  auto app_ =
      std::make_unique<app>(std::span{argv, static_cast<std::size_t>(argc)});
  auto const result = app_->init();
  *appstate = app_.release();
  return result;
}

// ReSharper disable once CppInconsistentNaming
auto SDL_AppIterate(void *appstate) -> SDL_AppResult {
  auto const app_ = static_cast<app *>(appstate);
  return app_->iterate();
}

// ReSharper disable once CppInconsistentNaming
auto SDL_AppEvent(void *appstate, SDL_Event *event) -> SDL_AppResult {
  auto const app_ = static_cast<app *>(appstate);
  return app_->event(event);
}

// ReSharper disable once CppInconsistentNaming
auto SDL_AppQuit(void *appstate, SDL_AppResult const result) -> void {
  std::unique_ptr<app> const app_{static_cast<app *>(appstate)};
  app_->quit(result);
}
