#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <cmath>
#include <cstddef>
#include <cstdio>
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

GLint GetAttrib(GLuint program, const char* name) {
    GLint location = glGetAttribLocation(program, name);
    if (location == -1) {
        std::cout << "Ошибка: не найден атрибут " << name << std::endl;
    }
    return location;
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

const float PI = 3.14159265358979f;

struct Vertex {
    GLfloat x, y, z;
    GLfloat nx, ny, nz;
    GLfloat u, v;
};

Vertex MakeVertex(float x, float y, float z, float nx, float ny, float nz, float u, float v) {
    Vertex vertex = { x, y, z, nx, ny, nz, u, v };
    return vertex;
}

// Материал объекта (значения задаёт часть 2)
struct Material {
    float ambient[3];
    float diffuse[3];
    float specular[3];
    float shininess;
};

enum LightType { LIGHT_POINT = 0, LIGHT_DIRECTIONAL = 1, LIGHT_SPOT = 2 };
const int LIGHT_COUNT = 3;

struct Light {
    int   type;
    int   enabled;
    float position[3];
    float direction[3];
    float color[3];
    float intensity;
    float attenuation[3];
    float cutoffCos;
    float exponent;
};

// ############################################################################
// ЧАСТЬ 1: СЦЕНА, ЗАГРУЗКА ОБЪЕКТОВ С НОРМАЛЯМИ, ТОЧЕЧНЫЙ И НАПРАВЛЕННЫЙ СВЕТ
// ############################################################################

// Реализации этих функций и строк - в частях 2 и 3
int      ObjectShadingModel(int objectIndex);
Material ObjectMaterial(int objectIndex);
void     InitSpotLight();
void     UpdateLights(float dt);
extern const char* ShadeGLSL;
extern const char* SpotGLSL;

GLuint CreateVBO(const std::vector<Vertex>& vertices) {
    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    checkOpenGLerror();
    return vbo;
}

void EnableAttribs(GLuint vbo, GLint coord, GLint normal, GLint texCoord) {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    if (coord >= 0) {
        glEnableVertexAttribArray(coord);
        glVertexAttribPointer(coord, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, x));
    }
    if (normal >= 0) {
        glEnableVertexAttribArray(normal);
        glVertexAttribPointer(normal, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, nx));
    }
    if (texCoord >= 0) {
        glEnableVertexAttribArray(texCoord);
        glVertexAttribPointer(texCoord, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, u));
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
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

struct Mesh {
    GLuint  vbo = 0;
    GLsizei count = 0;
    GLuint  texture = 0;
};

int ObjIndex(int i, int n) { return i == 0 ? -1 : (i < 0 ? n + i : i - 1); }

bool ParseOBJ(const char* path, std::vector<Vertex>& out) {
    std::ifstream file(path);
    if (!file) return false;

    std::vector<float> pos, uv, nrm;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string tag;
        in >> tag;
        if (tag == "v") {
            float x, y, z; in >> x >> y >> z;
            pos.insert(pos.end(), { x, y, z });
        }
        else if (tag == "vt") {
            float u, v; in >> u >> v;
            uv.insert(uv.end(), { u, v });
        }
        else if (tag == "vn") {
            float x, y, z; in >> x >> y >> z;
            nrm.insert(nrm.end(), { x, y, z });
        }
        else if (tag == "f") {
            std::vector<Vertex> face;
            std::vector<bool> hasNormal;
            std::string token;
            while (in >> token) {
                int idx[3] = { 0, 0, 0 };
                size_t start = 0;
                for (int k = 0; k < 3; ++k) {
                    size_t end = token.find('/', start);
                    std::string part = token.substr(start, end == std::string::npos ? end : end - start);
                    if (!part.empty()) idx[k] = std::stoi(part);
                    if (end == std::string::npos) break;
                    start = end + 1;
                }
                int vi = ObjIndex(idx[0], (int)pos.size() / 3);
                int ti = ObjIndex(idx[1], (int)uv.size() / 2);
                int ni = ObjIndex(idx[2], (int)nrm.size() / 3);
                if (vi < 0 || vi >= (int)pos.size() / 3 || ti >= (int)uv.size() / 2 || ni >= (int)nrm.size() / 3) return false;

                Vertex vert = MakeVertex(pos[3 * vi], pos[3 * vi + 1], pos[3 * vi + 2], 0, 0, 0, 0, 0);
                if (ti >= 0) { vert.u = uv[2 * ti]; vert.v = uv[2 * ti + 1]; }
                if (ni >= 0) { vert.nx = nrm[3 * ni]; vert.ny = nrm[3 * ni + 1]; vert.nz = nrm[3 * ni + 2]; }
                face.push_back(vert);
                hasNormal.push_back(ni >= 0);
            }
            if (face.size() < 3) continue;

            // нет нормалей в файле: нормаль грани = векторное произведение двух её рёбер
            float ax = face[1].x - face[0].x, ay = face[1].y - face[0].y, az = face[1].z - face[0].z;
            float bx = face[2].x - face[0].x, by = face[2].y - face[0].y, bz = face[2].z - face[0].z;
            float fx = ay * bz - az * by, fy = az * bx - ax * bz, fz = ax * by - ay * bx;
            float len = std::sqrt(fx * fx + fy * fy + fz * fz);
            if (len > 0.0f) { fx /= len; fy /= len; fz /= len; }
            for (size_t k = 0; k < face.size(); ++k) {
                if (!hasNormal[k]) { face[k].nx = fx; face[k].ny = fy; face[k].nz = fz; }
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

Mesh LoadMesh(const char* objPath, const char* texturePath) {
    Mesh mesh;
    std::vector<Vertex> vertices;
    if (!ParseOBJ(objPath, vertices)) {
        std::cout << "Не удалось загрузить модель: " << objPath << std::endl;
        return mesh;
    }
    mesh.count = (GLsizei)vertices.size();
    mesh.vbo = CreateVBO(vertices);
    mesh.texture = LoadTexture(texturePath);
    std::cout << "Модель " << objPath << ": треугольников " << mesh.count / 3 << std::endl;
    return mesh;
}

// --- Матрицы и камера (из лабы 13) ---

struct Mat4 { float m[16]; };

Mat4 Identity() {
    Mat4 r = { { 1,0,0,0,  0,1,0,0,  0,0,1,0,  0,0,0,1 } };
    return r;
}

Mat4 Mul(const Mat4& a, const Mat4& b) {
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
    float yaw;
    float pitch;
};
Camera camera = { { 0.0f, 5.0f, 14.0f }, -PI / 2, -0.34f };   // старт: смотрит на колонну

bool Pressed(sf::Keyboard::Scancode key) {
    return sf::Keyboard::isKeyPressed(key);
}

Vec3 CameraForward() {
    return { std::cos(camera.pitch) * std::cos(camera.yaw),
             std::sin(camera.pitch),
             std::cos(camera.pitch) * std::sin(camera.yaw) };
}

void CameraUpdate(float dt) {
    const float speed = 6.0f, turn = 1.5f;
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



enum MeshId { MESH_GROUND, MESH_COLUMN, MESH_DONUT, MESH_TREE, MESH_CRATE, MESH_COUNT };

const char* MeshFiles[MESH_COUNT][2] = {
    { "ground.obj", "ground.png" },
    { "column.obj", "column.png" },
    { "donut.obj",  "donut.png"  },
    { "tree.obj",   "tree.png"   },
    { "crate.obj",  "crate.png"  },
};
Mesh meshes[MESH_COUNT];

// Один экземпляр модели на сцене: какая модель, где стоит, поворот и размер
struct SceneObject {
    int   mesh;
    float x, y, z;
    float rotY;
    float scale;
};

const SceneObject Objects[] = {
    { MESH_GROUND,  0.0f, 0.0f,   0.0f, 0.0f, 1.0f },
    { MESH_COLUMN,  0.0f, 0.0f,   0.0f, 0.0f, 1.0f },
    { MESH_DONUT,   0.0f, 2.29f,  0.0f, 0.0f, 0.7f },
    { MESH_TREE,   -5.0f, 0.0f,  -3.0f, 0.0f, 1.0f },
    { MESH_TREE,    5.5f, 0.0f,  -4.5f, 0.0f, 1.3f },
    { MESH_TREE,   -6.0f, 0.0f,   3.0f, 0.0f, 0.9f },
    { MESH_CRATE,   3.0f, 0.0f,   2.5f, 0.4f, 1.0f },
    { MESH_CRATE,   3.9f, 0.0f,   3.5f, 1.0f, 0.8f },
};
const int OBJECT_COUNT = sizeof(Objects) / sizeof(Objects[0]);

Light lights[LIGHT_COUNT];
const float AmbientLight[3] = { 0.12f, 0.12f, 0.16f };   // общий фоновый свет ночи

void InitLights() {
    Light point = { LIGHT_POINT, 1, { 2.0f, 3.5f, 1.5f }, { 0, -1, 0 }, { 1.0f, 0.85f, 0.6f }, 1.6f,
                    { 1.0f, 0.09f, 0.032f }, 0.0f, 0.0f };

    Light moon = { LIGHT_DIRECTIONAL, 1, { 0, 0, 0 }, { -0.3f, -1.0f, -0.4f }, { 0.45f, 0.55f, 0.9f }, 0.5f,
                   { 1.0f, 0.0f, 0.0f }, 0.0f, 0.0f };

    Light spot = { LIGHT_SPOT, 0, { 0, 5, 0 }, { 0, -1, 0 }, { 1, 1, 1 }, 1.0f,
                   { 1.0f, 0.09f, 0.032f }, 0.9f, 8.0f };
    lights[0] = point;
    lights[1] = moon;
    lights[2] = spot;
    InitSpotLight();
}

const char* VertexShaderSource = R"(#version 330 core
in vec3 coord;
in vec3 normal;
in vec2 texCoord;
out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vTexCoord;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
void main() {
    vec4 world = uModel * vec4(coord, 1.0);
    vWorldPos = world.xyz;
    vNormal = mat3(transpose(inverse(uModel))) * normal;   // нормаль в мировых координатах
    vTexCoord = texCoord;
    gl_Position = uProj * uView * world;
}
)";

const char* FragHeaderGLSL = R"(#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vTexCoord;
out vec4 fragColor;
struct Light {
    int type;            // 0 - точечный, 1 - направленный, 2 - прожектор
    int enabled;
    vec3 position;
    vec3 direction;
    vec3 color;          // цвет, уже умноженный на интенсивность
    vec3 attenuation;
    float cutoffCos;
    float exponent;
};
struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};
uniform Light uLights[3];
uniform Material uMaterial;
uniform int uShadingModel;
uniform vec3 uViewPos;
uniform vec3 uAmbient;
uniform sampler2D ourTexture;
)";

const char* LightVectorGLSL = R"(
// Вектор из точки P на источник (L) и затухание (att). false, если источник выключен
bool LightVector(Light l, vec3 P, out vec3 L, out float att) {
    L = vec3(0.0, 1.0, 0.0);
    att = 0.0;
    if (l.enabled == 0) return false;
    if (l.type == 1) {                       // направленный: лучи параллельны, затухания нет
        L = normalize(-l.direction);
        att = 1.0;
        return true;
    }
    vec3 d = l.position - P;                 // точечный и прожектор
    float dist = length(d);
    L = d / dist;
    att = 1.0 / (l.attenuation.x + l.attenuation.y * dist + l.attenuation.z * dist * dist);
    if (l.type == 2) att *= SpotFactor(l, L);
    return true;
}
)";

const char* FragMainGLSL = R"(
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);
    vec3 tex = texture(ourTexture, vTexCoord).rgb;

    vec3 color = uAmbient * uMaterial.ambient * tex;      // фоновый свет
    for (int i = 0; i < 3; ++i) {
        vec3 L;
        float att;
        if (LightVector(uLights[i], vWorldPos, L, att)) {
            color += Shade(uShadingModel, N, L, V, uLights[i].color * att, tex);
        }
    }
    fragColor = vec4(color, 1.0);
}
)";

std::string BuildFragmentShader() {
    return std::string(FragHeaderGLSL) + SpotGLSL + LightVectorGLSL + ShadeGLSL + FragMainGLSL;
}

GLuint SceneProgram = 0;
GLint LocCoord = -1, LocNormal = -1, LocTex = -1;
GLint LocModel = -1, LocView = -1, LocProj = -1, LocViewPos = -1, LocAmbient = -1, LocTexture = -1;

void InitScene() {
    std::string frag = BuildFragmentShader();
    SceneProgram = CreateProgram(VertexShaderSource, frag.c_str());
    if (SceneProgram) {
        LocCoord = GetAttrib(SceneProgram, "coord");
        LocNormal = GetAttrib(SceneProgram, "normal");
        LocTex = GetAttrib(SceneProgram, "texCoord");
        LocModel = UniformLocation(SceneProgram, "uModel");
        LocView = UniformLocation(SceneProgram, "uView");
        LocProj = UniformLocation(SceneProgram, "uProj");
        LocViewPos = UniformLocation(SceneProgram, "uViewPos");
        LocAmbient = UniformLocation(SceneProgram, "uAmbient");
        LocTexture = UniformLocation(SceneProgram, "ourTexture");
    }
    for (int i = 0; i < MESH_COUNT; ++i) {
        meshes[i] = LoadMesh(MeshFiles[i][0], MeshFiles[i][1]);   // каждая модель грузится один раз
    }
    InitLights();
}

// Поля структур в uniform'ах могут быть выброшены компилятором, если не используются,
// поэтому тут адрес ищется без предупреждений (glUniform с адресом -1 ничего не делает)
GLint Loc(const char* format, int i, const char* field) {
    char name[96];
    std::snprintf(name, sizeof(name), format, i, field);
    return glGetUniformLocation(SceneProgram, name);
}

void UploadLights() {
    for (int i = 0; i < LIGHT_COUNT; ++i) {
        const Light& l = lights[i];
        glUniform1i(Loc("uLights[%d].%s", i, "type"), l.type);
        glUniform1i(Loc("uLights[%d].%s", i, "enabled"), l.enabled);
        glUniform3fv(Loc("uLights[%d].%s", i, "position"), 1, l.position);
        glUniform3fv(Loc("uLights[%d].%s", i, "direction"), 1, l.direction);
        glUniform3f(Loc("uLights[%d].%s", i, "color"), l.color[0] * l.intensity, l.color[1] * l.intensity, l.color[2] * l.intensity);
        glUniform3fv(Loc("uLights[%d].%s", i, "attenuation"), 1, l.attenuation);
        glUniform1f(Loc("uLights[%d].%s", i, "cutoffCos"), l.cutoffCos);
        glUniform1f(Loc("uLights[%d].%s", i, "exponent"), l.exponent);
    }
}

void UploadMaterial(const Material& m, int shadingModel) {
    glUniform3fv(glGetUniformLocation(SceneProgram, "uMaterial.ambient"), 1, m.ambient);
    glUniform3fv(glGetUniformLocation(SceneProgram, "uMaterial.diffuse"), 1, m.diffuse);
    glUniform3fv(glGetUniformLocation(SceneProgram, "uMaterial.specular"), 1, m.specular);
    glUniform1f(glGetUniformLocation(SceneProgram, "uMaterial.shininess"), m.shininess);
    glUniform1i(glGetUniformLocation(SceneProgram, "uShadingModel"), shadingModel);
}

void DrawScene(const Mat4& view, const Mat4& proj, Vec3 viewPos) {
    if (!SceneProgram) return;
    glUseProgram(SceneProgram);
    glUniformMatrix4fv(LocView, 1, GL_FALSE, view.m);
    glUniformMatrix4fv(LocProj, 1, GL_FALSE, proj.m);
    glUniform3f(LocViewPos, viewPos.x, viewPos.y, viewPos.z);
    glUniform3fv(LocAmbient, 1, AmbientLight);
    UploadLights();

    glActiveTexture(GL_TEXTURE0);
    glUniform1i(LocTexture, 0);
    for (int i = 0; i < OBJECT_COUNT; ++i) {
        const SceneObject& o = Objects[i];
        const Mesh& mesh = meshes[o.mesh];
        if (mesh.count == 0) continue;

        Mat4 model = Mul(Translate(o.x, o.y, o.z), Mul(RotateY(o.rotY), Scale(o.scale)));
        glUniformMatrix4fv(LocModel, 1, GL_FALSE, model.m);
        UploadMaterial(ObjectMaterial(i), ObjectShadingModel(i));

        glBindTexture(GL_TEXTURE_2D, mesh.texture);
        EnableAttribs(mesh.vbo, LocCoord, LocNormal, LocTex);
        glDrawArrays(GL_TRIANGLES, 0, mesh.count);
        DisableAttribs(LocCoord, LocNormal, LocTex);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void ReleaseScene() {
    glDeleteProgram(SceneProgram);
    for (int i = 0; i < MESH_COUNT; ++i) {
        glDeleteBuffers(1, &meshes[i].vbo);
        glDeleteTextures(1, &meshes[i].texture);
    }
}


// ############################################################################
// ЧАСТЬ 2: МОДЕЛИ ОСВЕЩЕНИЯ
// ############################################################################

enum ShadingModel { SHADE_PHONG = 0, SHADE_TOON = 1, SHADE_GOOCH = 2 };

struct ObjectLook {
    int      model;
    Material material;
};

const ObjectLook Looks[] = {
    { SHADE_PHONG, { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.04f, 0.04f, 0.04f },  8.0f } },
    { SHADE_PHONG, { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.70f, 0.70f, 0.70f }, 64.0f } },
    { SHADE_TOON,  { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.90f, 0.90f, 0.90f }, 40.0f } },
    { SHADE_PHONG, { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.08f, 0.08f, 0.08f }, 10.0f } },
    { SHADE_TOON,  { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.00f, 0.00f, 0.00f }, 16.0f } }, 
    { SHADE_GOOCH, { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.25f, 0.25f, 0.25f }, 16.0f } },
    { SHADE_PHONG, { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.35f, 0.35f, 0.35f }, 32.0f } }, 
    { SHADE_GOOCH, { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.50f, 0.50f, 0.50f }, 32.0f } },
};
static_assert((int)(sizeof(Looks) / sizeof(Looks[0])) == OBJECT_COUNT, "Looks: строк должно быть столько же, сколько объектов в Objects");

int ObjectShadingModel(int objectIndex) {
    return Looks[objectIndex].model;
}

Material ObjectMaterial(int objectIndex) {
    return Looks[objectIndex].material;
}

const char* ShadeGLSL = R"(
vec3 ShadePhong(vec3 N, vec3 L, vec3 V, vec3 lightColor, vec3 tex) {
    float NdotL = max(dot(N, L), 0.0);
    vec3 diffuse = tex * uMaterial.diffuse * NdotL;
    vec3 R = reflect(-L, N);
    float spec = 0.0;
    if (NdotL > 0.0) spec = pow(max(dot(R, V), 0.0), uMaterial.shininess);
    return (diffuse + uMaterial.specular * spec) * lightColor;
}

vec3 ShadeToon(vec3 N, vec3 L, vec3 V, vec3 lightColor, vec3 tex) {
    float NdotL = dot(N, L);
    float level = 0.0;
    if (NdotL > 0.5)      level = 1.3;
    else if (NdotL > 0.2) level = 1.0;
    else if (NdotL > 0.0) level = 0.3;
    vec3 color = tex * uMaterial.diffuse * level;
    float spec = 0.0;
    if (NdotL > 0.0) spec = pow(max(dot(reflect(-L, N), V), 0.0), uMaterial.shininess);
    color += uMaterial.specular * step(0.5, spec);
    return color * lightColor;
}

vec3 ShadeGooch(vec3 N, vec3 L, vec3 V, vec3 lightColor, vec3 tex) {
    vec3 surface = tex * uMaterial.diffuse;
    vec3 kCool = min(vec3(0.0, 0.0, 0.4) + 0.2 * surface, 1.0);
    vec3 kWarm = min(vec3(0.4, 0.4, 0.0) + 0.6 * surface, 1.0);
    float t = (1.0 + dot(N, L)) * 0.5;
    vec3 kFinal = mix(kCool, kWarm, t);
    float spec = pow(max(dot(reflect(-L, N), V), 0.0), uMaterial.shininess);
    return min(kFinal + uMaterial.specular * spec, 1.0) * lightColor;
}

vec3 Shade(int model, vec3 N, vec3 L, vec3 V, vec3 lightColor, vec3 tex) {
    if (model == 1) return ShadeToon(N, L, V, lightColor, tex);
    if (model == 2) return ShadeGooch(N, L, V, lightColor, tex);
    return ShadePhong(N, L, V, lightColor, tex);
}
)";

// ############################################################################
// ЧАСТЬ 3: ПРОЖЕКТОР И УПРАВЛЕНИЕ СВЕТОМ (ЗАГЛУШКА, ЗАМЕНИТЬ)
// ############################################################################

// Задаёт параметры прожектора: lights[2]
void InitSpotLight() {
    // ЗАГЛУШКА: прожектор остаётся выключенным
}

// Вызывается каждый кадр: сюда управление источниками с клавиатуры
void UpdateLights(float dt) {
    (void)dt;
}

// ЗАГЛУШКА: возвращает 0 (прожектор ничего не освещает).
// Нужно: 0 вне конуса и плавный коэффициент внутри (слайды 25-26 лекции)
const char* SpotGLSL = R"(
float SpotFactor(Light l, vec3 L) {
    return 0.0;
}
)";

// ============================================================================
// Окно и главный цикл (общее)
// ============================================================================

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
    sf::Window window(sf::VideoMode({ 800, 800 }), "Lab 14 - lighting", sf::Style::Default, sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    (void)window.setActive(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "Ошибка: glewInit не сработал" << std::endl;
        return 1;
    }
    glGetError();

    UpdateViewport(800, 800);
    glClearColor(0.02f, 0.03f, 0.06f, 1.0f);
    glEnable(GL_DEPTH_TEST);

    GLuint VAO = 0;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    InitScene();
    checkOpenGLerror();

    std::cout << "Управление: стрелки - поворот камеры, W/S - вперёд/назад, A/D - влево/вправо, "
        << "Space/LShift - вверх/вниз, 1 - точечный свет вкл/выкл, 2 - направленный вкл/выкл, Esc - выход" << std::endl;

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
                if (key->scancode == sf::Keyboard::Scancode::Escape) running = false;
                else if (key->scancode == sf::Keyboard::Scancode::Num1) lights[0].enabled = !lights[0].enabled;   // часть 1
                else if (key->scancode == sf::Keyboard::Scancode::Num2) lights[1].enabled = !lights[1].enabled;   // часть 1
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                UpdateViewport((int)resized->size.x, (int)resized->size.y);
            }
        }

        CameraUpdate(dt);      // часть 1 (камера из лабы 13)
        UpdateLights(dt);      // часть 3

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        DrawScene(CameraView(), CameraProj(1.0f), camera.pos);
        checkOpenGLerror();
        window.display();
    }

    ReleaseScene();
    glDeleteVertexArrays(1, &VAO);
    window.close();
    return 0;
}