add_library(codotaku_engine
        src/gpu.cpp
        include/gpu.hpp
        src/renderer.cpp
        include/renderer.hpp
        src/swapchain.cpp
        include/swapchain.hpp)
target_include_directories(codotaku_engine PUBLIC include)
target_sources(codotaku_engine PRIVATE src/window.cpp)

target_compile_definitions(codotaku_engine PUBLIC SDL_MAIN_USE_CALLBACKS GLM_FORCE_RADIANS)

find_package(Vulkan)
target_link_libraries(codotaku_engine PRIVATE Vulkan::Headers)

find_package(SDL3 CONFIG REQUIRED)
target_link_libraries(codotaku_engine PUBLIC SDL3::SDL3)

find_package(SDL3_image CONFIG REQUIRED)
target_link_libraries(codotaku_engine PRIVATE $<IF:$<TARGET_EXISTS:SDL3_image::SDL3_image-shared>,SDL3_image::SDL3_image-shared,SDL3_image::SDL3_image-static>)

find_package(glm CONFIG REQUIRED)
target_link_libraries(codotaku_engine PUBLIC glm::glm)

find_package(unofficial-shaderc CONFIG REQUIRED)
target_link_libraries(codotaku_engine PRIVATE unofficial::shaderc::shaderc)

find_package(VulkanMemoryAllocator CONFIG REQUIRED)
target_link_libraries(codotaku_engine PRIVATE GPUOpen::VulkanMemoryAllocator)