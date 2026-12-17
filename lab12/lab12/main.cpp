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

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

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

GLuint CreateProgram(const char* vertexSource, const char* fragmentSource) {
    GLuint vShader = CompileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vShader || !fShader) {
        glDeleteShader(vShader);
        glDeleteShader(fShader);
        return 0;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vShader);
    glAttachShader(program, fShader);
    glLinkProgram(program);
    glDeleteShader(vShader);
    glDeleteShader(fShader);

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        std::cout << "Ошибка линковки шейдерной программы:" << std::endl;
        ProgramLog(program);
        glDeleteProgram(program);
        return 0;
    }
    checkOpenGLerror();
    return program;
}

struct Vertex {
    GLfloat x, y, z;
    GLfloat r, g, b;
    GLfloat u, v;
};

Vertex MakeVertex(float x, float y, float z, float r, float g, float b, float u = 0.0f, float v = 0.0f) {
    Vertex vertex = { x, y, z, r, g, b, u, v };
    return vertex;
}

GLuint CreateVBO(const std::vector<Vertex>& vertices) {
    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    checkOpenGLerror();
    return vbo;
}

GLint GetAttrib(GLuint program, const char* name) {
    GLint location = glGetAttribLocation(program, name);
    if (location == -1) {
        std::cout << "Ошибка: не найден атрибут " << name << std::endl;
    }
    return location;
}

void EnableAttribs(GLuint vbo, GLint coord, GLint color, GLint texCoord) {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    if (coord >= 0) {
        glEnableVertexAttribArray(coord);
        glVertexAttribPointer(coord, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, x));
    }
    if (color >= 0) {
        glEnableVertexAttribArray(color);
        glVertexAttribPointer(color, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, r));
    }
    if (texCoord >= 0) {
        glEnableVertexAttribArray(texCoord);
        glVertexAttribPointer(texCoord, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, u));
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void DisableAttribs(GLint coord, GLint color, GLint texCoord) {
    if (coord >= 0)    glDisableVertexAttribArray(coord);
    if (color >= 0)    glDisableVertexAttribArray(color);
    if (texCoord >= 0) glDisableVertexAttribArray(texCoord);
}

GLint UniformLocation(GLuint program, const char* name) {
    GLint location = glGetUniformLocation(program, name);
    if (location == -1) {
        static std::vector<std::string> warned;
        std::string key = std::to_string(program) + ":" + name;
        for (size_t i = 0; i < warned.size(); ++i) {
            if (warned[i] == key) return location;
        }
        warned.push_back(key);
        std::cout << "Предупреждение: uniform " << name << " не найден в шейдере" << std::endl;
    }
    return location;
}

void SetUniform1f(GLuint program, const char* name, float a) {
    glUniform1f(UniformLocation(program, name), a);
}
void SetUniform2f(GLuint program, const char* name, float a, float b) {
    glUniform2f(UniformLocation(program, name), a, b);
}
void SetUniform3f(GLuint program, const char* name, float a, float b, float c) {
    glUniform3f(UniformLocation(program, name), a, b, c);
}

float Clamp(float value, float low, float high) {
    return value < low ? low : (value > high ? high : value);
}

bool Pressed(sf::Keyboard::Scancode key) {
    return sf::Keyboard::isKeyPressed(key);
}

struct Scene {
    const char* title;
    const char* help;
    void (*init)();
    void (*update)(float dt);
    void (*draw)();
    void (*release)();
    void (*onKey)(sf::Keyboard::Scancode key);
};

// ============================================================================
// ПУНКТ А: градиентный тетраэдр
// ============================================================================

const char* TetraVertexShader =
"#version 330 core\n"
"in vec3 coord;\n"
"in vec3 color;\n"
"out vec3 vColor;\n"
"uniform vec3 uOffset;   // смещение по осям (клавиши)\n"
"uniform vec2 uAngles;   // углы поворота: вокруг X и вокруг Y (радианы)\n"
"const float F = 1.7320508;   // 1 / tan(30 градусов): угол обзора 60\n"
"const float NEAR = 0.1;\n"
"const float FAR = 20.0;\n"
"void main() {\n"
"    vec3 p = coord;\n"
"    float cy = cos(uAngles.y), sy = sin(uAngles.y);\n"
"    p = vec3(cy * p.x + sy * p.z, p.y, -sy * p.x + cy * p.z);   // поворот вокруг Y\n"
"    float cx = cos(uAngles.x), sx = sin(uAngles.x);\n"
"    p = vec3(p.x, cx * p.y - sx * p.z, sx * p.y + cx * p.z);   // поворот вокруг X\n"
"    p += uOffset;\n"
"    vec3 v = p - vec3(0.0, 0.0, 3.0);   // камера в точке (0, 0, 3), смотрит вдоль -Z\n"
"    gl_Position = vec4(F * v.x, F * v.y,\n"
"                       (FAR + NEAR) / (NEAR - FAR) * v.z + 2.0 * FAR * NEAR / (NEAR - FAR),\n"
"                       -v.z);\n"
"    vColor = color;\n"
"}\n";

const char* TetraFragmentShader =
"#version 330 core\n"
"in vec3 vColor;\n"
"out vec4 fragColor;\n"
"void main() {\n"
"    fragColor = vec4(vColor, 1.0);\n"
"}\n";

GLuint TetraProgram = 0;
GLuint TetraVBO = 0;
GLint  TetraAttrCoord = -1;
GLint  TetraAttrColor = -1;

const float TetraStartAngles[2] = { 0.45f, 0.60f };
float tetraOffset[3] = { 0.0f, 0.0f, 0.0f };
float tetraAngles[2] = { TetraStartAngles[0], TetraStartAngles[1] };
bool  tetraSpin = false;

void InitScene1() {
    TetraProgram = CreateProgram(TetraVertexShader, TetraFragmentShader);
    if (!TetraProgram) return;
    TetraAttrCoord = GetAttrib(TetraProgram, "coord");
    TetraAttrColor = GetAttrib(TetraProgram, "color");

    const float s = 0.5f;
    Vertex a = MakeVertex(s, s, s, 1.0f, 0.0f, 0.0f);
    Vertex b = MakeVertex(s, -s, -s, 0.0f, 1.0f, 0.0f);
    Vertex c = MakeVertex(-s, s, -s, 0.0f, 0.0f, 1.0f);
    Vertex d = MakeVertex(-s, -s, s, 1.0f, 1.0f, 0.0f);

    std::vector<Vertex> v;
    Vertex faces[12] = { a, b, c,   a, d, b,   a, c, d,   b, d, c };
    v.assign(faces, faces + 12);
    TetraVBO = CreateVBO(v);
}

void UpdateScene1(float dt) {
    const float speed = 1.5f;
    if (Pressed(sf::Keyboard::Scancode::Left))     tetraOffset[0] -= speed * dt;
    if (Pressed(sf::Keyboard::Scancode::Right))    tetraOffset[0] += speed * dt;
    if (Pressed(sf::Keyboard::Scancode::Down))     tetraOffset[1] -= speed * dt;
    if (Pressed(sf::Keyboard::Scancode::Up))       tetraOffset[1] += speed * dt;
    if (Pressed(sf::Keyboard::Scancode::PageDown) || Pressed(sf::Keyboard::Scancode::S)) tetraOffset[2] -= speed * dt;   // от нас
    if (Pressed(sf::Keyboard::Scancode::PageUp) || Pressed(sf::Keyboard::Scancode::W)) tetraOffset[2] += speed * dt;   // к нам

    tetraOffset[0] = Clamp(tetraOffset[0], -2.5f, 2.5f);
    tetraOffset[1] = Clamp(tetraOffset[1], -2.5f, 2.5f);
    tetraOffset[2] = Clamp(tetraOffset[2], -8.0f, 1.8f);

    if (tetraSpin) tetraAngles[1] += 1.0f * dt;
}

void DrawScene1() {
    if (!TetraProgram) return;
    glUseProgram(TetraProgram);
    SetUniform3f(TetraProgram, "uOffset", tetraOffset[0], tetraOffset[1], tetraOffset[2]);
    SetUniform2f(TetraProgram, "uAngles", tetraAngles[0], tetraAngles[1]);

    EnableAttribs(TetraVBO, TetraAttrCoord, TetraAttrColor, -1);
    glDrawArrays(GL_TRIANGLES, 0, 12);
    DisableAttribs(TetraAttrCoord, TetraAttrColor, -1);
    glUseProgram(0);
}

void ReleaseScene1() {
    glDeleteProgram(TetraProgram);
    glDeleteBuffers(1, &TetraVBO);
}

void KeyScene1(sf::Keyboard::Scancode key) {
    if (key == sf::Keyboard::Scancode::R) {
        tetraSpin = !tetraSpin;
    }
    else if (key == sf::Keyboard::Scancode::Space) {
        tetraOffset[0] = tetraOffset[1] = tetraOffset[2] = 0.0f;
        tetraAngles[0] = TetraStartAngles[0];
        tetraAngles[1] = TetraStartAngles[1];
        tetraSpin = false;
    }
}

// ============================================================================
// ПУНКТ Б: куб с текстурой и цветом
// ============================================================================

GLuint LoadTexture(const char* path) {
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path, &width, &height, &nrChannels, 0);
    if (data) {
        GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);
    }
    else {
        std::cout << "Не удалось загрузить текстуру: " << path << std::endl;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

const char* CubeVertexShader = R"(#version 330 core
in vec3 coord;
in vec3 color;
in vec2 texCoord;
out vec3 vColor;
out vec2 vTexCoord;
uniform vec2 uAngles;
const float F = 1.7320508;
const float NEAR = 0.1;
const float FAR = 20.0;
void main() {
    vec3 p = coord;
    float cy = cos(uAngles.y), sy = sin(uAngles.y);
    p = vec3(cy * p.x + sy * p.z, p.y, -sy * p.x + cy * p.z);
    float cx = cos(uAngles.x), sx = sin(uAngles.x);
    p = vec3(p.x, cx * p.y - sx * p.z, sx * p.y + cx * p.z);
    vec3 v = p - vec3(0.0, 0.0, 3.0);
    gl_Position = vec4(F * v.x, F * v.y,
                       (FAR + NEAR) / (NEAR - FAR) * v.z + 2.0 * FAR * NEAR / (NEAR - FAR),
                       -v.z);
    vColor = color;
    vTexCoord = texCoord;
}
)";

const char* CubeFragmentShader = R"(#version 330 core
in vec3 vColor;
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D ourTexture;
uniform float uColorMix;
void main() {
    vec4 texColor = texture(ourTexture, vTexCoord);
    fragColor = mix(texColor, vec4(vColor, 1.0), uColorMix);
}
)";

GLuint CubeProgram = 0, CubeVBO = 0, CubeTexture = 0;
GLint  CubeAttrCoord = -1, CubeAttrColor = -1, CubeAttrTex = -1;
float  cubeColorMix = 0.5f;
const float CubeAngles[2] = { 0.45f, 0.60f };

const int CubeCorners[6][4][3] = {
    { {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1} },
    { { 1,-1,-1}, {-1,-1,-1}, {-1, 1,-1}, { 1, 1,-1} },
    { { 1,-1, 1}, { 1,-1,-1}, { 1, 1,-1}, { 1, 1, 1} },
    { {-1,-1,-1}, {-1,-1, 1}, {-1, 1, 1}, {-1, 1,-1} },
    { {-1, 1, 1}, { 1, 1, 1}, { 1, 1,-1}, {-1, 1,-1} },
    { {-1,-1,-1}, { 1,-1,-1}, { 1,-1, 1}, {-1,-1, 1} },
};

void InitScene2() {
    CubeProgram = CreateProgram(CubeVertexShader, CubeFragmentShader);
    if (!CubeProgram) return;
    CubeAttrCoord = GetAttrib(CubeProgram, "coord");
    CubeAttrColor = GetAttrib(CubeProgram, "color");
    CubeAttrTex = GetAttrib(CubeProgram, "texCoord");

    const float uv[4][2] = { {0,0}, {1,0}, {1,1}, {0,1} };
    const int order[6] = { 0, 1, 2,   0, 2, 3 };
    std::vector<Vertex> v;
    for (int f = 0; f < 6; ++f) {
        for (int k = 0; k < 6; ++k) {
            int i = order[k];
            float x = 0.5f * CubeCorners[f][i][0];
            float y = 0.5f * CubeCorners[f][i][1];
            float z = 0.5f * CubeCorners[f][i][2];
            v.push_back(MakeVertex(x, y, z, x + 0.5f, y + 0.5f, z + 0.5f, uv[i][0], uv[i][1]));
        }
    }
    CubeVBO = CreateVBO(v);
    CubeTexture = LoadTexture("texture1.png");
}

void UpdateScene2(float dt) {
    if (Pressed(sf::Keyboard::Scancode::Up))   cubeColorMix += 0.5f * dt;
    if (Pressed(sf::Keyboard::Scancode::Down)) cubeColorMix -= 0.5f * dt;
    cubeColorMix = Clamp(cubeColorMix, 0.0f, 1.0f);
}

void DrawScene2() {
    if (!CubeProgram) return;
    glUseProgram(CubeProgram);
    SetUniform2f(CubeProgram, "uAngles", CubeAngles[0], CubeAngles[1]);
    SetUniform1f(CubeProgram, "uColorMix", cubeColorMix);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, CubeTexture);
    glUniform1i(UniformLocation(CubeProgram, "ourTexture"), 0);

    EnableAttribs(CubeVBO, CubeAttrCoord, CubeAttrColor, CubeAttrTex);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    DisableAttribs(CubeAttrCoord, CubeAttrColor, CubeAttrTex);

    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void ReleaseScene2() {
    glDeleteProgram(CubeProgram);
    glDeleteBuffers(1, &CubeVBO);
    glDeleteTextures(1, &CubeTexture);
}

void KeyScene2(sf::Keyboard::Scancode key) { (void)key; }

// ============================================================================
// ЧАСТЬ C: куб с двумя текстурами (сцена 3)
// ============================================================================

const char* TwoTexturesFragmentShader = R"(#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D ourTexture1;
uniform sampler2D ourTexture2;
uniform float uMix;
void main() {
    fragColor = mix(texture(ourTexture1, vTexCoord),
                    texture(ourTexture2, vTexCoord), uMix);
}
)";

GLuint TwoTexturesProgram = 0, SecondTexture = 0;
GLint TwoTexturesAttrCoord = -1, TwoTexturesAttrTex = -1;
float textureMix = 0.5f;

void InitScene3() {
    TwoTexturesProgram = CreateProgram(CubeVertexShader, TwoTexturesFragmentShader);
    if (!TwoTexturesProgram) return;
    TwoTexturesAttrCoord = GetAttrib(TwoTexturesProgram, "coord");
    TwoTexturesAttrTex = GetAttrib(TwoTexturesProgram, "texCoord");
    // Геометрия и первая текстура уже созданы в InitScene2.
    SecondTexture = LoadTexture("texture2.png");
}

void UpdateScene3(float dt) {
    if (Pressed(sf::Keyboard::Scancode::Up))   textureMix += 0.5f * dt;
    if (Pressed(sf::Keyboard::Scancode::Down)) textureMix -= 0.5f * dt;
    textureMix = Clamp(textureMix, 0.0f, 1.0f);
}

void DrawScene3() {
    if (!TwoTexturesProgram) return;
    glUseProgram(TwoTexturesProgram);
    SetUniform2f(TwoTexturesProgram, "uAngles", CubeAngles[0], CubeAngles[1]);
    SetUniform1f(TwoTexturesProgram, "uMix", textureMix);

    // Как в лекции: sampler получает номер блока, а не ID текстуры.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, CubeTexture);
    glUniform1i(UniformLocation(TwoTexturesProgram, "ourTexture1"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, SecondTexture);
    glUniform1i(UniformLocation(TwoTexturesProgram, "ourTexture2"), 1);

    EnableAttribs(CubeVBO, TwoTexturesAttrCoord, -1, TwoTexturesAttrTex);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    DisableAttribs(TwoTexturesAttrCoord, -1, TwoTexturesAttrTex);

    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void ReleaseScene3() {
    glDeleteProgram(TwoTexturesProgram);
    glDeleteTextures(1, &SecondTexture);
    // Общие CubeVBO и CubeTexture освобождает ReleaseScene2.
}

void KeyScene3(sf::Keyboard::Scancode key) {
    if (key == sf::Keyboard::Scancode::Space) textureMix = 0.5f;
}

// ============================================================================
// ЧАСТЬ C: градиентный круг (сцена 4)
// ============================================================================

const char* CircleVertexShader = R"(#version 330 core
in vec3 coord;
in vec3 color;
out vec3 vColor;
uniform vec2 uScale;
void main() {
    gl_Position = vec4(coord.xy * uScale, coord.z, 1.0);
    vColor = color;
}
)";

GLuint CircleProgram = 0, CircleVBO = 0;
GLint CircleAttrCoord = -1, CircleAttrColor = -1;
const int CircleSegments = 360;
float circleScale[2] = { 1.0f, 1.0f };

// H в градусах, S и V в диапазоне [0, 1].
void HSVtoRGB(float hue, float saturation, float value, float& r, float& g, float& b) {
    hue = std::fmod(hue, 360.0f);
    if (hue < 0.0f) hue += 360.0f;
    const float chroma = value * saturation;
    const float x = chroma * (1.0f - std::fabs(std::fmod(hue / 60.0f, 2.0f) - 1.0f));
    const float m = value - chroma;
    if      (hue < 60.0f)  { r = chroma; g = x;      b = 0.0f; }
    else if (hue < 120.0f) { r = x;      g = chroma; b = 0.0f; }
    else if (hue < 180.0f) { r = 0.0f;   g = chroma; b = x; }
    else if (hue < 240.0f) { r = 0.0f;   g = x;      b = chroma; }
    else if (hue < 300.0f) { r = x;      g = 0.0f;   b = chroma; }
    else                  { r = chroma; g = 0.0f;   b = x; }
    r += m; g += m; b += m;
}

void InitScene4() {
    CircleProgram = CreateProgram(CircleVertexShader, TetraFragmentShader);
    if (!CircleProgram) return;
    CircleAttrCoord = GetAttrib(CircleProgram, "coord");
    CircleAttrColor = GetAttrib(CircleProgram, "color");

    const float pi = 3.14159265358979323846f;
    const float radius = 0.6f;
    std::vector<Vertex> vertices;
    vertices.reserve(CircleSegments + 2);
    vertices.push_back(MakeVertex(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f));
    for (int i = 0; i < CircleSegments; ++i) {
        const float hue = 360.0f * i / CircleSegments;
        const float angle = 2.0f * pi * i / CircleSegments;
        float r, g, b;
        HSVtoRGB(hue, 1.0f, 1.0f, r, g, b);
        vertices.push_back(MakeVertex(radius * std::cos(angle), radius * std::sin(angle),
                                      0.0f, r, g, b));
    }
    // Замыкаем веер точной копией первой вершины окружности.
    vertices.push_back(vertices[1]);
    CircleVBO = CreateVBO(vertices);
}

void UpdateScene4(float dt) {
    if (Pressed(sf::Keyboard::Scancode::Left))  circleScale[0] -= 0.7f * dt;
    if (Pressed(sf::Keyboard::Scancode::Right)) circleScale[0] += 0.7f * dt;
    if (Pressed(sf::Keyboard::Scancode::Down))  circleScale[1] -= 0.7f * dt;
    if (Pressed(sf::Keyboard::Scancode::Up))    circleScale[1] += 0.7f * dt;
    circleScale[0] = Clamp(circleScale[0], 0.1f, 1.6f);
    circleScale[1] = Clamp(circleScale[1], 0.1f, 1.6f);
}

void DrawScene4() {
    if (!CircleProgram) return;
    glUseProgram(CircleProgram);
    SetUniform2f(CircleProgram, "uScale", circleScale[0], circleScale[1]);
    EnableAttribs(CircleVBO, CircleAttrCoord, CircleAttrColor, -1);
    glDrawArrays(GL_TRIANGLE_FAN, 0, CircleSegments + 2);
    DisableAttribs(CircleAttrCoord, CircleAttrColor, -1);
    glUseProgram(0);
}

void ReleaseScene4() {
    glDeleteProgram(CircleProgram);
    glDeleteBuffers(1, &CircleVBO);
}

void KeyScene4(sf::Keyboard::Scancode key) {
    if (key == sf::Keyboard::Scancode::Space) circleScale[0] = circleScale[1] = 1.0f;
}

const int SCENE_COUNT = 4;
Scene scenes[SCENE_COUNT] = {
    { "1 - tetrahedron",
      "стрелки - по X и Y, PageUp/PageDown (или W/S) - по Z, R - вращение, Пробел - сброс",
      InitScene1, UpdateScene1, DrawScene1, ReleaseScene1, KeyScene1 },
    { "2 - cube: texture + color",
      "стрелки вверх/вниз - влияние цвета (0 - только текстура, 1 - только цвет)",
      InitScene2, UpdateScene2, DrawScene2, ReleaseScene2, KeyScene2 },
    { "3 - cube: two textures",
      "вверх/вниз - доля второй текстуры (0 - первая, 1 - вторая), Пробел - 50/50",
      InitScene3, UpdateScene3, DrawScene3, ReleaseScene3, KeyScene3 },
    { "4 - circle: hue gradient",
      "влево/вправо - масштаб по X, вниз/вверх - масштаб по Y, Пробел - сброс",
      InitScene4, UpdateScene4, DrawScene4, ReleaseScene4, KeyScene4 },
};

int   currentScene = 0;
GLuint VAO = 0;

void ShowScene(sf::Window& window) {
    window.setTitle(std::string("Lab | scene ") + scenes[currentScene].title);
    std::cout << "Сцена " << (currentScene + 1) << ". Клавиши: " << scenes[currentScene].help << std::endl;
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
    sf::Window window(sf::VideoMode({ 600, 600 }), "Lab", sf::Style::Default, sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    (void)window.setActive(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "Ошибка: glewInit не сработал" << std::endl;
        return 1;
    }
    glGetError();

    std::cout << "OpenGL:   " << glGetString(GL_VERSION) << "\n"
        << "GLSL:     " << glGetString(GL_SHADING_LANGUAGE_VERSION) << "\n"
        << "Renderer: " << glGetString(GL_RENDERER) << std::endl;
    sf::ContextSettings got = window.getSettings();
    if (got.majorVersion < 3 || (got.majorVersion == 3 && got.minorVersion < 3)) {
        std::cout << "Внимание: получен OpenGL " << got.majorVersion << "." << got.minorVersion
            << ", а для шейдеров #version 330 нужен 3.3 или выше" << std::endl;
    }

    UpdateViewport(600, 600);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glEnable(GL_DEPTH_TEST);

    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    for (int i = 0; i < SCENE_COUNT; ++i) {
        scenes[i].init();
    }
    checkOpenGLerror();

    std::cout << "Выбор сцены: 1, 2, 3, 4. Выход: Esc." << std::endl;
    ShowScene(window);

    sf::Clock clock;
    bool running = true;
    while (running) {
        float dt = clock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;

        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                running = false;
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                sf::Keyboard::Scancode code = key->scancode;
                if (code == sf::Keyboard::Scancode::Escape) {
                    running = false;
                }
                else if (code == sf::Keyboard::Scancode::Num1) { currentScene = 0; ShowScene(window); }
                else if (code == sf::Keyboard::Scancode::Num2) { currentScene = 1; ShowScene(window); }
                else if (code == sf::Keyboard::Scancode::Num3) { currentScene = 2; ShowScene(window); }
                else if (code == sf::Keyboard::Scancode::Num4) { currentScene = 3; ShowScene(window); }
                else {
                    scenes[currentScene].onKey(code);
                }
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                UpdateViewport((int)resized->size.x, (int)resized->size.y);
            }
        }

        scenes[currentScene].update(dt);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        scenes[currentScene].draw();
        checkOpenGLerror();
        window.display();
    }

    for (int i = 0; i < SCENE_COUNT; ++i) {
        scenes[i].release();
    }
    glDeleteVertexArrays(1, &VAO);
    window.close();
    return 0;
}
