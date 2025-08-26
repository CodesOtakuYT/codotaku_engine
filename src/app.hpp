#pragma once
#include <span>
#include <SDL3/SDL_init.h>
#include <window.hpp>

#include "gpu.hpp"
#include "renderer.hpp"

class App {
public:
    explicit App(std::span<char *> args);

    auto Init() -> SDL_AppResult;

    auto Event(SDL_Event *event) -> SDL_AppResult;

    auto Iterate() -> SDL_AppResult;

    auto Quit(SDL_AppResult result) -> void;

private:
    std::optional<Window> window_;
    std::optional<Gpu> gpu_;
    std::optional<Buffer> vertex_buffer_, index_buffer_;
    std::vector<Buffer> uniform_buffers_;
    std::optional<Shader> vertex_shader_, fragment_shader_;
    std::vector<vk::raii::DescriptorSetLayout> descriptor_set_layouts_;
    std::optional<vk::raii::PipelineLayout> pipeline_layout_;
    std::optional<vk::raii::Pipeline> pipeline_;
    std::optional<Renderer> renderer_;
};
