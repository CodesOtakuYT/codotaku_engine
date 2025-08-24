find_package(Vulkan)
find_package(SDL3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(unofficial-shaderc CONFIG REQUIRED)
find_package(VulkanMemoryAllocator CONFIG REQUIRED)

add_library(codotaku_engine
        src/gpu.cpp
        include/gpu.hpp
        src/renderer.cpp
        include/renderer.hpp
        src/swapchain.cpp
        include/swapchain.hpp)
target_include_directories(codotaku_engine PUBLIC include)
target_sources(codotaku_engine PRIVATE src/window.cpp)

target_link_libraries(codotaku_engine PUBLIC Vulkan::Headers GPUOpen::VulkanMemoryAllocator SDL3::SDL3 glm::glm unofficial::shaderc::shaderc)
target_compile_definitions(codotaku_engine PUBLIC SDL_MAIN_USE_CALLBACKS)