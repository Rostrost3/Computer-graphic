#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <iostream>

GLuint Program;
GLint Attrib_vertex;
GLuint VBO;

void checkOpenGLerror() {
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR) {
        const char* name = "неизвестная ошибка";
        switch (err) {
        case GL_INVALID_ENUM:      name = "GL_INVALID_ENUM"; break;
        case GL_INVALID_VALUE:     name = "GL_INVALID_VALUE"; break;
        case GL_INVALID_OPERATION: name = "GL_INVALID_OPERATION"; break;
        case GL_OUT_OF_MEMORY:     name = "GL_OUT_OF_MEMORY"; break;
        }
        std::cout << "OpenGL error: " << name << std::endl;
    }
}

// ============================================================================
// ЧАСТЬ 2: сюда вставить исходники шейдеров, ShaderLog() и InitShader()
// ЧАСТЬ 3: сюда вставить struct Vertex и InitVBO()
// (вставлять выше функции Init)
// ============================================================================

void Init() {
    // ЧАСТЬ 2: InitShader();
    // ЧАСТЬ 3: InitVBO();
}

void Draw() {
    // ЧАСТЬ 3: glUseProgram(Program); ... glDrawArrays(GL_TRIANGLES, 0, 3); ...
}

void Release() {
    // ЧАСТЬ 2: glDeleteProgram(Program);
    // ЧАСТЬ 3: glDeleteBuffers(1, &VBO);
}

int main() {
    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    sf::Window window(sf::VideoMode({ 600, 600 }), "Green triangle", sf::Style::Default, sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    window.setActive(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "Ошибка: glewInit не сработал" << std::endl;
        return 1;
    }
    glGetError();

    glViewport(0, 0, 600, 600);

    std::cout << "OpenGL:   " << glGetString(GL_VERSION) << "\n" << "GLSL:     " << glGetString(GL_SHADING_LANGUAGE_VERSION) << "\n" << "Renderer: " << glGetString(GL_RENDERER) << std::endl;
    sf::ContextSettings got = window.getSettings();
    if (got.majorVersion < 3 || (got.majorVersion == 3 && got.minorVersion < 3)) {
        std::cout << "Внимание: получен OpenGL " << got.majorVersion << "." << got.minorVersion << ", а для шейдеров #version 330 нужен 3.3 или выше" << std::endl;
    }

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    Init();
    checkOpenGLerror();

    bool running = true;
    while (running) {
        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                running = false;
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->scancode == sf::Keyboard::Scancode::Escape) {
                    running = false;
                }
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                glViewport(0, 0, resized->size.x, resized->size.y);
            }
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        Draw();
        checkOpenGLerror();
        window.display();
    }

    Release();
    window.close();
    return 0;
}