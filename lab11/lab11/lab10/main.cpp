#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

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

// ============================================================================
// ЧАСТЬ 1: геометрия и управление
// ============================================================================
struct Vertex {
    GLfloat x, y;
    GLfloat r, g, b;
};

struct Shape {
    GLuint  vbo;
    GLsizei count;
    GLenum  mode;
};

enum ShapeId { SHAPE_QUAD = 0, SHAPE_FAN = 1, SHAPE_PENTAGON = 2, SHAPE_COUNT = 3 };
enum ModeId { MODE_FLAT = 0, MODE_UNIFORM = 1, MODE_GRADIENT = 2 };

Shape  shapes[SHAPE_COUNT];
int    currentShape = SHAPE_QUAD;
int    currentMode = MODE_FLAT;
GLuint VAO;

const float PI = 3.14159265358979f;

const GLfloat White[3] = { 1.0f, 1.0f, 1.0f };
// Радуга: красный, оранжевый, жёлтый, зелёный, голубой, синий, фиолетовый
const GLfloat Palette[7][3] = {
    { 1.0f, 0.0f, 0.0f }, { 1.0f, 0.5f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
    { 0.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 1.0f }
};

Vertex MakeVertex(float x, float y, const GLfloat* c) {
    Vertex v = { x, y, c[0], c[1], c[2] };
    return v;
}

Shape MakeShape(const std::vector<Vertex>& v, GLenum mode) {
    Shape s;
    s.mode = mode;
    s.count = (GLsizei)v.size();
    s.vbo = 0;
    glGenBuffers(1, &s.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return s;
}

Shape BuildQuad() {
    std::vector<Vertex> v;
    v.push_back(MakeVertex(-0.6f, -0.5f, Palette[0]));
    v.push_back(MakeVertex(0.6f, -0.5f, Palette[3]));
    v.push_back(MakeVertex(0.5f, 0.5f, Palette[5]));
    v.push_back(MakeVertex(-0.5f, 0.5f, Palette[2]));
    return MakeShape(v, GL_TRIANGLE_FAN);
}

Shape BuildFan() {
    const int   segments = 6;
    const float cx = 0.0f, cy = -0.6f, r = 1.0f;
    const float a0 = 150.0f * PI / 180.0f;
    const float a1 = 30.0f * PI / 180.0f;

    std::vector<Vertex> v;
    v.push_back(MakeVertex(cx, cy, White));
    for (int i = 0; i <= segments; ++i) {
        float a = a0 + (a1 - a0) * i / segments;
        v.push_back(MakeVertex(cx + r * std::cos(a), cy + r * std::sin(a), Palette[i]));
    }
    return MakeShape(v, GL_TRIANGLE_FAN);
}

Shape BuildPentagon() {
    const float cx = 0.0f, cy = 0.0f, r = 0.8f;

    std::vector<Vertex> v;
    v.push_back(MakeVertex(cx, cy, White));
    for (int k = 0; k <= 5; ++k) {
        float a = PI / 2.0f + 2.0f * PI * k / 5.0f; // шаг 72 градуса
        v.push_back(MakeVertex(cx + r * std::cos(a), cy + r * std::sin(a), Palette[k % 5])); 
    }
    return MakeShape(v, GL_TRIANGLE_FAN);
}

void InitShapes() {
    glGenVertexArrays(1, &VAO);
    shapes[SHAPE_QUAD] = BuildQuad();
    shapes[SHAPE_FAN] = BuildFan();
    shapes[SHAPE_PENTAGON] = BuildPentagon();
    checkOpenGLerror();
}

void DrawShape(const Shape& s, GLint posAttrib) {
    glEnableVertexAttribArray(posAttrib);
    glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    glVertexAttribPointer(posAttrib, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, x));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDrawArrays(s.mode, 0, s.count);
    glDisableVertexAttribArray(posAttrib);
}

void ReleaseShapes() {
    for (int i = 0; i < SHAPE_COUNT; ++i) {
        glDeleteBuffers(1, &shapes[i].vbo);
    }
    glDeleteVertexArrays(1, &VAO);
}

// ============================================================================
// ЧАСТЬ 2: плоская закраска
// ----------------------------------------------------------------------------
// Задание 2: цвет задан константой в GLSL, из C++ передаётся только номер фигуры.
// Задание 3: цвет каждой фигуры передаётся из C++ через uniform vec4 uColor.
// ============================================================================

GLuint Program_flat;
GLint  Attrib_flat_coord = -1;
GLint  Uniform_flat_shape = -1;

const char* FlatVertexShaderSource = R"(#version 330 core
in vec2 coord;
void main() {
    gl_Position = vec4(coord, 0.0, 1.0);
}
)";

const char* FlatFragShaderSource = R"(#version 330 core
uniform int uShape;
out vec4 color;
void main() {
    // ShapeId: quad = 0, fan = 1, pentagon = 2.
    switch (uShape) {
    case 0:  color = vec4(1.0, 0.0, 0.0, 1.0); break;
    case 1:  color = vec4(0.0, 1.0, 0.0, 1.0); break;
    case 2:  color = vec4(0.0, 0.0, 1.0, 1.0); break;
    default: color = vec4(1.0, 1.0, 1.0, 1.0); break;
    }
}
)";

void InitShaderFlat() {
    GLuint vShader = CompileShader(GL_VERTEX_SHADER, FlatVertexShaderSource);
    GLuint fShader = CompileShader(GL_FRAGMENT_SHADER, FlatFragShaderSource);
    if (!vShader || !fShader) {
        glDeleteShader(vShader);
        glDeleteShader(fShader);
        return;
    }

    Program_flat = glCreateProgram();
    glAttachShader(Program_flat, vShader);
    glAttachShader(Program_flat, fShader);
    glLinkProgram(Program_flat);

    glDeleteShader(vShader);
    glDeleteShader(fShader);

    GLint linked = GL_FALSE;
    glGetProgramiv(Program_flat, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cout << "Ошибка линковки шейдерной программы:" << std::endl;
        ProgramLog(Program_flat);
        glDeleteProgram(Program_flat);
        Program_flat = 0;
        return;
    }

    Attrib_flat_coord = glGetAttribLocation(Program_flat, "coord");
    Uniform_flat_shape = glGetUniformLocation(Program_flat, "uShape");
    if (Attrib_flat_coord == -1 || Uniform_flat_shape == -1) {
        std::cout << "Ошибка: не найден coord или uShape (константа)" << std::endl;
        glDeleteProgram(Program_flat);
        Program_flat = 0;
        return;
    }
    checkOpenGLerror();
}

void DrawFlat() {
    if (Program_flat == 0 || Attrib_flat_coord == -1 || Uniform_flat_shape == -1) return;
    glUseProgram(Program_flat);
    glUniform1i(Uniform_flat_shape, currentShape);
    DrawShape(shapes[currentShape], Attrib_flat_coord);
}

GLuint Program_uniform;
GLint  Attrib_uniform_coord = -1;
GLint  Uniform_uniform_color = -1;

const GLfloat ShapeColors[SHAPE_COUNT][4] = {
    { 1.0f, 0.5f, 0.0f, 1.0f }, // четырёхугольник — оранжевый
    { 0.0f, 1.0f, 1.0f, 1.0f }, // веер — голубой
    { 1.0f, 0.0f, 1.0f, 1.0f }  // пятиугольник — пурпурный
};

const char* UniformFragShaderSource = R"(#version 330 core
uniform vec4 uColor;
out vec4 color;
void main() {
    color = uColor;
}
)";

void InitShaderUniform() {
    // Положение вершин вычисляется так же, как в режиме константной закраски.
    GLuint vShader = CompileShader(GL_VERTEX_SHADER, FlatVertexShaderSource);
    GLuint fShader = CompileShader(GL_FRAGMENT_SHADER, UniformFragShaderSource);
    if (!vShader || !fShader) {
        glDeleteShader(vShader);
        glDeleteShader(fShader);
        return;
    }

    Program_uniform = glCreateProgram();
    glAttachShader(Program_uniform, vShader);
    glAttachShader(Program_uniform, fShader);
    glLinkProgram(Program_uniform);

    glDeleteShader(vShader);
    glDeleteShader(fShader);

    GLint linked = GL_FALSE;
    glGetProgramiv(Program_uniform, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cout << "Ошибка линковки шейдерной программы (uniform):" << std::endl;
        ProgramLog(Program_uniform);
        glDeleteProgram(Program_uniform);
        Program_uniform = 0;
        return;
    }

    // Адреса получаем после линковки именно этой программы.
    Attrib_uniform_coord = glGetAttribLocation(Program_uniform, "coord");
    Uniform_uniform_color = glGetUniformLocation(Program_uniform, "uColor");
    if (Attrib_uniform_coord == -1 || Uniform_uniform_color == -1) {
        std::cout << "Ошибка: не найден coord или uColor (uniform)" << std::endl;
        glDeleteProgram(Program_uniform);
        Program_uniform = 0;
        return;
    }
    checkOpenGLerror();
}

void DrawUniform() {
    if (Program_uniform == 0 || Attrib_uniform_coord == -1 || Uniform_uniform_color == -1) return;
    glUseProgram(Program_uniform);
    // glUniform меняет данные текущей программы; цвет одинаков для всех фрагментов фигуры.
    const GLfloat* c = ShapeColors[currentShape];
    glUniform4f(Uniform_uniform_color, c[0], c[1], c[2], c[3]);
    DrawShape(shapes[currentShape], Attrib_uniform_coord);
}


GLuint Program_gradient;
GLint  Attrib_gradient_coord;
GLint  Attrib_gradient_color;

const char* GradientVertexShaderSource = R"(#version 330 core
in vec2 coord;
in vec3 color;
out vec3 vColor;
void main() {
    gl_Position = vec4(coord, 0.0, 1.0);
    vColor = color;
}
)";

const char* GradientFragShaderSource = R"(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(vColor, 1.0);
}
)";

void InitShaderGradient() {
    GLuint vShader = CompileShader(GL_VERTEX_SHADER, GradientVertexShaderSource);
    GLuint fShader = CompileShader(GL_FRAGMENT_SHADER, GradientFragShaderSource);
    if (!vShader || !fShader) {
        glDeleteShader(vShader);
        glDeleteShader(fShader);
        return;
    }

    Program_gradient = glCreateProgram();
    glAttachShader(Program_gradient, vShader);
    glAttachShader(Program_gradient, fShader);
    glLinkProgram(Program_gradient);

    glDeleteShader(vShader);
    glDeleteShader(fShader);

    GLint linked = GL_FALSE;
    glGetProgramiv(Program_gradient, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cout << "Ошибка линковки шейдерной программы (градиент):" << std::endl;
        ProgramLog(Program_gradient);
        glDeleteProgram(Program_gradient);
        Program_gradient = 0;
        return;
    }

    Attrib_gradient_coord = glGetAttribLocation(Program_gradient, "coord");
    Attrib_gradient_color = glGetAttribLocation(Program_gradient, "color");
    if (Attrib_gradient_coord == -1 || Attrib_gradient_color == -1) {
        std::cout << "Ошибка: не найден атрибут "
                  << (Attrib_gradient_coord == -1 ? "coord" : "color") << " (градиент)" << std::endl;
        glDeleteProgram(Program_gradient);
        Program_gradient = 0;
        return;
    }
    checkOpenGLerror();
}

void DrawGradient() {
    if (Program_gradient == 0) return;
    glUseProgram(Program_gradient);

    glEnableVertexAttribArray(Attrib_gradient_color);
    glBindBuffer(GL_ARRAY_BUFFER, shapes[currentShape].vbo);
    glVertexAttribPointer(Attrib_gradient_color, 3, GL_FLOAT, GL_FALSE,
                          sizeof(Vertex), (void*)offsetof(Vertex, r));
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    DrawShape(shapes[currentShape], Attrib_gradient_coord);

    glDisableVertexAttribArray(Attrib_gradient_color);
}

void Init() {
    InitShaderFlat();
    InitShaderUniform();
    InitShaderGradient();
    InitShapes();
}

void Draw() {
    glBindVertexArray(VAO);
    switch (currentMode) {
    case MODE_FLAT:     DrawFlat();     break;
    case MODE_UNIFORM:  DrawUniform();  break;
    case MODE_GRADIENT: DrawGradient(); break;
    }
    glBindVertexArray(0);
    glUseProgram(0);
    checkOpenGLerror();
}

void Release() {
    glDeleteProgram(Program_flat);
    glDeleteProgram(Program_uniform);
    glDeleteProgram(Program_gradient);
    ReleaseShapes();
}

const char* ShapeNames[SHAPE_COUNT] = { "quad", "fan", "pentagon" };
const char* ModeNames[3] = { "flat (constant)", "flat (uniform)", "gradient" };

void ShowState(sf::Window& window) {
    std::string title = std::string("Lab 11 | shape: ") + ShapeNames[currentShape] + " | mode: " + ModeNames[currentMode];
    window.setTitle(title);
    std::cout << "Фигура: " << ShapeNames[currentShape] << ", режим: " << ModeNames[currentMode] << std::endl;
}

void UpdateViewport(int w, int h) {
    int side = w < h ? w : h;
    glViewport((w - side) / 2, (h - side) / 2, side, side);
}

int main() {
    #ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
    #endif

    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    sf::Window window(sf::VideoMode({ 600, 600 }), "Lab 11", sf::Style::Default, sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    window.setActive(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "Ошибка: glewInit не сработал" << std::endl;
        return 1;
    }
    glGetError();

    UpdateViewport(600, 600);

    std::cout << "OpenGL:   " << glGetString(GL_VERSION) << "\n" << "GLSL:     " << glGetString(GL_SHADING_LANGUAGE_VERSION) << "\n" << "Renderer: " << glGetString(GL_RENDERER) << std::endl;
    sf::ContextSettings got = window.getSettings();
    if (got.majorVersion < 3 || (got.majorVersion == 3 && got.minorVersion < 3)) {
        std::cout << "Внимание: получен OpenGL " << got.majorVersion << "." << got.minorVersion << ", а для шейдеров #version 330 нужен 3.3 или выше" << std::endl;
    }

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    Init();
    checkOpenGLerror();

    std::cout << "Управление: 1 - четырёхугольник, 2 - веер, 3 - пятиугольник;\n"
        << "            Q - плоский (константа), W - плоский (uniform), E - градиент; Esc - выход" << std::endl;
    ShowState(window);

    bool running = true;
    while (running) {
        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                running = false;
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                switch (key->scancode) {
                case sf::Keyboard::Scancode::Escape: running = false; break;
                case sf::Keyboard::Scancode::Num1: currentShape = SHAPE_QUAD;     ShowState(window); break;
                case sf::Keyboard::Scancode::Num2: currentShape = SHAPE_FAN;      ShowState(window); break;
                case sf::Keyboard::Scancode::Num3: currentShape = SHAPE_PENTAGON; ShowState(window); break;
                case sf::Keyboard::Scancode::Q:    currentMode = MODE_FLAT;       ShowState(window); break;
                case sf::Keyboard::Scancode::W:    currentMode = MODE_UNIFORM;    ShowState(window); break;
                case sf::Keyboard::Scancode::E:    currentMode = MODE_GRADIENT;   ShowState(window); break;
                default: break;
                }
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                UpdateViewport((int)resized->size.x, (int)resized->size.y);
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
