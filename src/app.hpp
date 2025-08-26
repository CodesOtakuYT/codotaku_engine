#pragma once
#include <SDL3/SDL_init.h>

#include <span>
#include <window.hpp>

#include "gpu.hpp"
#include "renderer.hpp"

class app {
 public:
  explicit app(std::span<char *> args);

  auto init() -> SDL_AppResult;

  auto event(SDL_Event const *event) -> SDL_AppResult;

  auto iterate() -> SDL_AppResult;

  auto quit(SDL_AppResult result) const -> void;

 private:
  std::optional<window> window_;
  std::optional<window> window2_;
  std::optional<gpu> gpu_;
  std::optional<vk::raii::Sampler> sampler_;
  std::optional<texture> texture_;
  std::optional<mesh> mesh_;
  std::vector<buffer> uniform_buffers_;
  std::optional<shader> vertex_shader_, fragment_shader_;
  std::vector<vk::raii::DescriptorSetLayout> descriptor_set_layouts_;
  std::optional<vk::raii::PipelineLayout> pipeline_layout_;
  std::optional<vk::raii::Pipeline> pipeline_;
  std::optional<renderer> renderer_;
  std::optional<renderer> renderer2_;
};
