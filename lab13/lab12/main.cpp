#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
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
        std::cout << "Предупреждение: uniform " << name << " не найден в шейдере" << std::endl;
    }
    return location;
}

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

const float PI = 3.14159265358979f;

// ЭТАП 1: загрузка модели из OBJ

struct Mesh {
    GLuint  vbo = 0;
    GLsizei count = 0;
    GLuint  texture = 0;
};

bool ParseOBJ(const char* path, std::vector<Vertex>& out) {
    std::ifstream file(path);
    if (!file) return false;
    
    std::vector<float> pos, uv;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string tag;
        in >> tag;
        if (tag == "v") {
            float x, y, z;
            in >> x >> y >> z;
            pos.insert(pos.end(), { x, y, z });
        }
        else if (tag == "vt") {
            float u, v;
            in >> u >> v;
            uv.insert(uv.end(), { u, v });
        }
        else if (tag == "f") {
            std::vector<Vertex> face;
            std::string token;
            while (in >> token) {
                int vi = 0, ti = 0;
                size_t s1 = token.find('/');
                vi = std::stoi(token.substr(0, s1));
                if (s1 != std::string::npos) {
                    size_t s2 = token.find('/', s1 + 1);
                    std::string t = token.substr(s1 + 1, s2 == std::string::npos ? s2 : s2 - s1 - 1);
                    if (!t.empty()) ti = std::stoi(t);
                }
                int nv = (int)pos.size() / 3, nt = (int)uv.size() / 2;
                vi = vi < 0 ? nv + vi : vi - 1;
                ti = ti < 0 ? nt + ti : ti - 1;
                if (vi < 0 || vi >= nv || ti >= nt) return false;

                Vertex vert = MakeVertex(pos[3 * vi], pos[3 * vi + 1], pos[3 * vi + 2], 1.0f, 1.0f, 1.0f);
                if (ti >= 0) { vert.u = uv[2 * ti]; vert.v = uv[2 * ti + 1]; }
                face.push_back(vert);
            }
            for (size_t k = 1; k + 1 < face.size(); ++k) {
                out.push_back(face[0]);
                out.push_back(face[k]);
                out.push_back(face[k + 1]);
            }
        }
    }
    return !out.empty();
}

void NormalizeModel(std::vector<Vertex>& v) {
    float mn[3] = { v[0].x, v[0].y, v[0].z }, mx[3] = { v[0].x, v[0].y, v[0].z };
    for (size_t i = 0; i < v.size(); ++i) {
        float p[3] = { v[i].x, v[i].y, v[i].z };
        for (int k = 0; k < 3; ++k) {
            if (p[k] < mn[k]) mn[k] = p[k];
            if (p[k] > mx[k]) mx[k] = p[k];
        }
    }
    float c[3] = { (mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2 };
    float radius = 0.0f;
    for (size_t i = 0; i < v.size(); ++i) {
        float dx = v[i].x - c[0], dy = v[i].y - c[1], dz = v[i].z - c[2];
        float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > radius) radius = d;
    }
    for (size_t i = 0; i < v.size(); ++i) {
        v[i].x = (v[i].x - c[0]) / radius;
        v[i].y = (v[i].y - c[1]) / radius;
        v[i].z = (v[i].z - c[2]) / radius;
    }
}

Mesh LoadMesh(const char* objPath, const char* texturePath) {
    Mesh mesh;
    std::vector<Vertex> vertices;
    if (!ParseOBJ(objPath, vertices)) {
        std::cout << "Не удалось загрузить модель: " << objPath << std::endl;
        return mesh;
    }
    NormalizeModel(vertices);
    mesh.count = (GLsizei)vertices.size();
    mesh.vbo = CreateVBO(vertices);
    mesh.texture = LoadTexture(texturePath);
    std::cout << "Модель " << objPath << ": вершин " << mesh.count
        << ", треугольников " << mesh.count / 3 << std::endl;
    return mesh;
}

// ЭТАП 2: солнечная система из одной модели

struct Mat4 { float m[16]; };

Mat4 Identity() {
    Mat4 r = { { 1,0,0,0,  0,1,0,0,  0,0,1,0,  0,0,0,1 } };
    return r;
}

Mat4 Mul(const Mat4& a, const Mat4& b) {          // a * b: сначала применяется b
    Mat4 r;
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    return r;
}

Mat4 Translate(float x, float y, float z) {
    Mat4 r = Identity();
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

Mat4 Scale(float s) {
    Mat4 r = Identity();
    r.m[0] = r.m[5] = r.m[10] = s;
    return r;
}

Mat4 RotateX(float a) {
    Mat4 r = Identity();
    r.m[5] = std::cos(a);  r.m[6] = std::sin(a);
    r.m[9] = -std::sin(a); r.m[10] = std::cos(a);
    return r;
}

Mat4 RotateY(float a) {
    Mat4 r = Identity();
    r.m[0] = std::cos(a);  r.m[2] = -std::sin(a);
    r.m[8] = std::sin(a);  r.m[10] = std::cos(a);
    return r;
}

Mat4 Perspective(float fov, float aspect, float zNear, float zFar) {
    float f = 1.0f / std::tan(fov / 2.0f);
    Mat4 r = { { 0,0,0,0,  0,0,0,0,  0,0,0,0,  0,0,0,0 } };
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (zFar + zNear) / (zNear - zFar);
    r.m[11] = -1.0f;
    r.m[14] = 2.0f * zFar * zNear / (zNear - zFar);
    return r;
}

const char* VertexShaderSource = R"(#version 330 core
in vec3 coord;
in vec2 texCoord;
out vec2 vTexCoord;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
void main() {
    gl_Position = uProj * uView * uModel * vec4(coord, 1.0);
    vTexCoord = texCoord;
}
)";

const char* FragmentShaderSource = R"(#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D ourTexture;
void main() {
    fragColor = texture(ourTexture, vTexCoord);
}
)";

struct Body {
    float radius;        // размер (множитель масштаба)
    float orbitRadius;   // радиус круговой орбиты (0 - тело в центре)
    float orbitSpeed;    // скорость обращения по орбите, рад/с
    float spinSpeed;     // скорость вращения вокруг своей оси, рад/с
    float phase;         // начальный угол на орбите
};

const Body Bodies[] = {
    { 2.0f,  0.0f, 0.0f, 0.3f, 0.0f },   // центр: самый большой
    { 0.5f,  4.5f, 0.9f, 2.0f, 0.0f },
    { 0.8f,  7.0f, 0.6f, 1.5f, 1.2f },
    { 0.6f,  9.5f, 0.45f, 2.5f, 2.4f },
    { 1.1f, 12.5f, 0.3f, 1.0f, 3.6f },
    { 0.7f, 15.5f, 0.2f, 1.8f, 5.0f },
};
const int BODY_COUNT = sizeof(Bodies) / sizeof(Bodies[0]);
const float AxisTilt = 0.5f;   // наклон оси вращения, чтобы вращение было видно


Mat4 BodyModel(const Body& b, float time) {
    float a = b.phase + b.orbitSpeed * time;
    Mat4 m = Scale(b.radius);
    m = Mul(RotateY(b.spinSpeed * time), m);
    m = Mul(RotateX(AxisTilt), m);
    m = Mul(Translate(b.orbitRadius * std::cos(a), 0.0f, b.orbitRadius * std::sin(a)), m);
    return m;
}

GLuint SpProgram = 0;
GLint SpAttrCoord = -1, SpAttrTex = -1;
GLint SpModel = -1, SpView = -1, SpProj = -1, SpTexture = -1;

void InitSolarSystem() {
    SpProgram = CreateProgram(VertexShaderSource, FragmentShaderSource);
    if (!SpProgram) return;
    SpAttrCoord = GetAttrib(SpProgram, "coord");
    SpAttrTex = GetAttrib(SpProgram, "texCoord");
    SpModel = UniformLocation(SpProgram, "uModel");
    SpView = UniformLocation(SpProgram, "uView");
    SpProj = UniformLocation(SpProgram, "uProj");
    SpTexture = UniformLocation(SpProgram, "ourTexture");
}

void DrawSolarSystem(const Mesh& mesh, const Mat4& view, const Mat4& proj, float time) {
    if (!SpProgram || mesh.count == 0) return;
    glUseProgram(SpProgram);
    glUniformMatrix4fv(SpView, 1, GL_FALSE, view.m);
    glUniformMatrix4fv(SpProj, 1, GL_FALSE, proj.m);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mesh.texture);
    glUniform1i(SpTexture, 0);

    EnableAttribs(mesh.vbo, SpAttrCoord, -1, SpAttrTex);
    for (int i = 0; i < BODY_COUNT; ++i) {
        Mat4 model = BodyModel(Bodies[i], time);
        glUniformMatrix4fv(SpModel, 1, GL_FALSE, model.m);
        glDrawArrays(GL_TRIANGLES, 0, mesh.count);
    }
    DisableAttribs(SpAttrCoord, -1, SpAttrTex);

    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

// ЭТАП 3 (третий человек): камера

struct Vec3 { float x, y, z; };

Vec3 Cross(Vec3 a, Vec3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 Normalize(Vec3 a) { float l = std::sqrt(Dot(a, a)); return { a.x / l, a.y / l, a.z / l }; }

Mat4 LookAt(Vec3 eye, Vec3 center, Vec3 up) {
    Vec3 f = Normalize({ center.x - eye.x, center.y - eye.y, center.z - eye.z });
    Vec3 s = Normalize(Cross(f, up));
    Vec3 u = Cross(s, f);
    Mat4 r = Identity();
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -Dot(s, eye); r.m[13] = -Dot(u, eye); r.m[14] = Dot(f, eye);
    return r;
}

struct Camera {
    Vec3  pos;
    float yaw;     // поворот по горизонтали (-PI/2 - смотрит вдоль -Z)
    float pitch;   // поворот по вертикали
};
Camera camera = { { 0.0f, 14.0f, 32.0f }, -PI / 2, -0.41f };

bool Pressed(sf::Keyboard::Scancode key) {
    return sf::Keyboard::isKeyPressed(key);
}

Vec3 CameraForward() {
    return { std::cos(camera.pitch) * std::cos(camera.yaw),
             std::sin(camera.pitch),
             std::cos(camera.pitch) * std::sin(camera.yaw) };
}

void CameraUpdate(float dt) {
    const float speed = 10.0f, turn = 1.5f;
    if (Pressed(sf::Keyboard::Scancode::Left))  camera.yaw -= turn * dt;
    if (Pressed(sf::Keyboard::Scancode::Right)) camera.yaw += turn * dt;
    if (Pressed(sf::Keyboard::Scancode::Up))    camera.pitch += turn * dt;
    if (Pressed(sf::Keyboard::Scancode::Down))  camera.pitch -= turn * dt;
    if (camera.pitch > 1.55f)  camera.pitch = 1.55f;     // не больше ~89 градусов, иначе камера переворачивается
    if (camera.pitch < -1.55f) camera.pitch = -1.55f;

    Vec3 f = CameraForward();
    Vec3 right = Normalize(Cross(f, { 0.0f, 1.0f, 0.0f }));
    float d = speed * dt;
    if (Pressed(sf::Keyboard::Scancode::W)) { camera.pos.x += f.x * d; camera.pos.y += f.y * d; camera.pos.z += f.z * d; }
    if (Pressed(sf::Keyboard::Scancode::S)) { camera.pos.x -= f.x * d; camera.pos.y -= f.y * d; camera.pos.z -= f.z * d; }
    if (Pressed(sf::Keyboard::Scancode::D)) { camera.pos.x += right.x * d; camera.pos.z += right.z * d; }
    if (Pressed(sf::Keyboard::Scancode::A)) { camera.pos.x -= right.x * d; camera.pos.z -= right.z * d; }
    if (Pressed(sf::Keyboard::Scancode::Space))  camera.pos.y += d;
    if (Pressed(sf::Keyboard::Scancode::LShift)) camera.pos.y -= d;
}

Mat4 CameraView() {
    Vec3 f = CameraForward();
    Vec3 target = { camera.pos.x + f.x, camera.pos.y + f.y, camera.pos.z + f.z };
    return LookAt(camera.pos, target, { 0.0f, 1.0f, 0.0f });
}

Mat4 CameraProj(float aspect) {
    return Perspective(PI / 3, aspect, 0.1f, 200.0f);   // угол обзора 60 градусов
}

// Окно и главный цикл

void UpdateViewport(int w, int h) {
    int side = w < h ? w : h;
    glViewport((w - side) / 2, (h - side) / 2, side, side);   // область квадратная, поэтому aspect = 1
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    sf::Window window(sf::VideoMode({ 800, 800 }), "Lab 13 - solar system", sf::Style::Default, sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    (void)window.setActive(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "Ошибка: glewInit не сработал" << std::endl;
        return 1;
    }
    glGetError();

    UpdateViewport(800, 800);
    glClearColor(0.0f, 0.0f, 0.05f, 1.0f);
    glEnable(GL_DEPTH_TEST);

    GLuint VAO = 0;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    Mesh mesh = LoadMesh("donut.obj", "donut.png");   // этап 1: модель грузится один раз
    InitSolarSystem();                                // этап 2
    checkOpenGLerror();

    std::cout << "Управление: стрелки - поворот камеры, W/S - вперёд/назад, A/D - влево/вправо, "
        << "Space/LShift - вверх/вниз, Esc - выход" << std::endl;

    sf::Clock clock;
    float time = 0.0f;
    bool running = true;
    while (running) {
        float dt = clock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;
        time += dt;

        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                running = false;
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->scancode == sf::Keyboard::Scancode::Escape) running = false;
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                UpdateViewport((int)resized->size.x, (int)resized->size.y);
            }
        }

        CameraUpdate(dt);                                              // этап 3

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        DrawSolarSystem(mesh, CameraView(), CameraProj(1.0f), time);   // этап 2 + камера этапа 3
        checkOpenGLerror();
        window.display();
    }

    glDeleteProgram(SpProgram);
    glDeleteBuffers(1, &mesh.vbo);
    glDeleteTextures(1, &mesh.texture);
    glDeleteVertexArrays(1, &VAO);
    window.close();
    return 0;
}