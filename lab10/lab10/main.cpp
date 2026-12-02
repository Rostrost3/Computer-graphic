#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <iostream>
#include <vector>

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
// ЧАСТЬ 2: шейдеры
// ============================================================================

// Вершинный шейдер
const char* VertexShaderSource = R"(#version 330 core
in vec2 coord;
void main() {
    gl_Position = vec4(coord, 0.0, 1.0);
}
)";

// Фрагментный шейдер
const char* FragShaderSource = R"(#version 330 core
out vec4 color;
void main() {
    color = vec4(0.0, 1.0, 0.0, 1.0);
}
)";

void ShaderLog(unsigned int shader) {
    int infologLen = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &infologLen);
    if (infologLen > 1) {
        int charsWritten = 0;
        std::vector<char> infoLog(infologLen);
        glGetShaderInfoLog(shader, infologLen, &charsWritten, infoLog.data());
        std::cout << "InfoLog: " << infoLog.data() << std::endl;
    }
}

void ProgramLog(unsigned int program) {
    int infologLen = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infologLen);
    if (infologLen > 1) {
        int charsWritten = 0;
        std::vector<char> infoLog(infologLen);
        glGetProgramInfoLog(program, infologLen, &charsWritten, infoLog.data());
        std::cout << "InfoLog: " << infoLog.data() << std::endl;
    }
}

GLuint CompileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        std::cout << "Ошибка компиляции шейдера:" << std::endl;
        ShaderLog(shader);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

void InitShader() {
    GLuint vShader = CompileShader(GL_VERTEX_SHADER, VertexShaderSource);
    GLuint fShader = CompileShader(GL_FRAGMENT_SHADER, FragShaderSource);
    if (!vShader || !fShader) {
        glDeleteShader(vShader);
        glDeleteShader(fShader);
        return;
    }

    Program = glCreateProgram();
    glAttachShader(Program, vShader);
    glAttachShader(Program, fShader);
    glLinkProgram(Program);

    glDeleteShader(vShader);
    glDeleteShader(fShader);

    GLint linked = GL_FALSE;
    glGetProgramiv(Program, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cout << "Ошибка линковки шейдерной программы:" << std::endl;
        ProgramLog(Program);
        glDeleteProgram(Program);
        Program = 0;
        return;
    }

    Attrib_vertex = glGetAttribLocation(Program, "coord");
    if (Attrib_vertex == -1) {
        std::cout << "Ошибка: не найден атрибут coord" << std::endl;
        return;
    }
    checkOpenGLerror();
}

// ============================================================================
// ЧАСТЬ 3: Данные и рисование
// ============================================================================

struct Vertex {
    GLfloat x;
    GLfloat y;
};

GLuint VAO;

void InitVBO() {
    Vertex triangle[3] = {
        { -0.5f, -0.5f },
        {  0.5f, -0.5f },
        {  0.0f,  0.5f }
    };

    glGenVertexArrays(1, &VAO);

    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangle), triangle, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    checkOpenGLerror();
}

void Init() {
    InitShader();
    InitVBO();
}

void Draw() {
    if (Program == 0 || Attrib_vertex == -1) return;

    glUseProgram(Program);
    glBindVertexArray(VAO);

    glEnableVertexAttribArray(Attrib_vertex);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glVertexAttribPointer(Attrib_vertex, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glDrawArrays(GL_TRIANGLES, 0, 3);

    glDisableVertexAttribArray(Attrib_vertex);
    glBindVertexArray(0);
    glUseProgram(0);

    checkOpenGLerror();
}

void Release() {
    glDeleteProgram(Program);
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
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