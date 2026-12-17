cmake_minimum_required(VERSION 3.20)

project(GreenTriangle LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SFML 3 CONFIG REQUIRED COMPONENTS Window)
find_package(GLEW CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(lab12 main.cpp)

target_link_libraries(lab12 PRIVATE
    SFML::Window
    GLEW::GLEW
    OpenGL::GL
)

# Картинки должны лежать рядом с исполняемым файлом при запуске из build.
add_custom_command(TARGET lab12 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/texture1.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/texture2.png"
        "$<TARGET_FILE_DIR:lab12>"
)
