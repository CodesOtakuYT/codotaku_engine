cmake_minimum_required(VERSION 4.0)
project(codotaku_engine)

set(CMAKE_CXX_STANDARD 23)

add_subdirectory(engine)

if (${PROJECT_IS_TOP_LEVEL})
    add_executable(codotaku_app
            src/main.cpp
            src/app.cpp
            src/app.hpp)
    target_link_libraries(codotaku_app PRIVATE codotaku_engine)
endif ()
