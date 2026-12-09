cmake_minimum_required(VERSION 3.20)

project(GreenTriangle LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SFML 3 CONFIG REQUIRED COMPONENTS Window)
find_package(GLEW CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(GreenTriangle main.cpp)

target_link_libraries(GreenTriangle PRIVATE
    SFML::Window
    GLEW::GLEW
    OpenGL::GL
)
