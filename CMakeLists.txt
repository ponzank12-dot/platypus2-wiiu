cmake_minimum_required(VERSION 3.16)
project(Platypus2Port LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

find_package(SDL2 REQUIRED)
find_package(SDL2_image REQUIRED)
find_package(SDL2_mixer REQUIRED)

add_executable(platypus2
    src/main.cpp
    src/level_loader.cpp
)
target_link_libraries(platypus2 PRIVATE SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer)
