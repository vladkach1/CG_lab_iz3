#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <ctime>
#include <cmath>

#include "camera.h"
#include "shaders.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const int NUM_LANTERNS = 12;
const int NUM_BALLOONS = 15;
const int NUM_CLOUDS = 8;
const int NUM_TREES = 5;

glm::vec3 lanternPositions[NUM_LANTERNS] = {
    {800, 200, 800}, {-800, 200, 800}, {800, 200, -800}, {-800, 200, -800},
    {1200, 200, 0}, {-1200, 200, 0}, {0, 200, 1200}, {0, 200, -1200},
    {1800, 200, 1800}, {-1800, 200, -1800},
    {2500, 200, 800}, {-2500, 200, -800}
};

glm::vec3 balloonPos[NUM_BALLOONS];
glm::vec3 balloonColors[NUM_BALLOONS];
bool balloonActive[NUM_BALLOONS];
glm::vec3 cloudPos[NUM_CLOUDS];
glm::vec3 treePositions[NUM_TREES];

struct Vertex {
    glm::vec3 position;
    glm::vec2 texCoords;
    glm::vec3 normal;
    glm::vec3 tangent;
    float type;
};

struct GameObject {
    unsigned int vao;
    unsigned int texture;
    unsigned int normalMap;
    int vertexCount;
};

unsigned int load_texture(const char* path) {
    unsigned int id;
    glGenTextures(1, &id);
    int w, h, ch;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path, &w, &h, &ch, 0);
    if (data) {
        GLenum fmt = (ch == 4) ? GL_RGBA : GL_RGB;
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);
    }
    return id;
}

void computeTangents(std::vector<Vertex>& out) {
    for (size_t i = 0; i < out.size(); i += 3) {
        if (i + 2 >= out.size()) break;
        glm::vec3& v0 = out[i].position;
        glm::vec3& v1 = out[i + 1].position;
        glm::vec3& v2 = out[i + 2].position;
        glm::vec2& uv0 = out[i].texCoords;
        glm::vec2& uv1 = out[i + 1].texCoords;
        glm::vec2& uv2 = out[i + 2].texCoords;
        glm::vec3 edge1 = v1 - v0;
        glm::vec3 edge2 = v2 - v0;
        glm::vec2 deltaUV1 = uv1 - uv0;
        glm::vec2 deltaUV2 = uv2 - uv0;
        float f = 1.0f / (deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y);
        glm::vec3 tangent;
        tangent.x = f * (deltaUV2.y * edge1.x - deltaUV1.y * edge2.x);
        tangent.y = f * (deltaUV2.y * edge1.y - deltaUV1.y * edge2.y);
        tangent.z = f * (deltaUV2.y * edge1.z - deltaUV1.y * edge2.z);
        out[i].tangent = out[i + 1].tangent = out[i + 2].tangent = glm::normalize(tangent);
    }
}

void load_obj(const std::string& path, std::vector<Vertex>& out) {
    std::vector<glm::vec3> positions;
    std::vector<glm::vec2> texcoords;
    std::vector<glm::vec3> normals;
    std::ifstream file(path);
    std::string line;

    if (!file.is_open()) {
        std::cerr << "Failed to open OBJ file: " << path << std::endl;
        return;
    }

    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            glm::vec3 pos;
            iss >> pos.x >> pos.y >> pos.z;
            positions.push_back(pos);
        }
        else if (prefix == "vt") {
            glm::vec2 uv;
            iss >> uv.x >> uv.y;
            texcoords.push_back(uv);
        }
        else if (prefix == "vn") {
            glm::vec3 norm;
            iss >> norm.x >> norm.y >> norm.z;
            normals.push_back(norm);
        }
        else if (prefix == "f") {
            std::string v1, v2, v3;
            iss >> v1 >> v2 >> v3;

            // Функция для парсинга вершин
            auto parse_vertex = [&](const std::string& vertex_str) -> Vertex {
                Vertex vertex;
                vertex.position = glm::vec3(0);
                vertex.texCoords = glm::vec2(0);
                vertex.normal = glm::vec3(0, 1, 0);
                vertex.tangent = glm::vec3(0);
                vertex.type = 0.0f;

                // Парсим индексы
                std::stringstream ss(vertex_str);
                std::string token;
                std::vector<int> indices;

                while (std::getline(ss, token, '/')) {
                    if (!token.empty()) {
                        indices.push_back(std::stoi(token) - 1); // OBJ индексы начинаются с 1
                    }
                    else {
                        indices.push_back(-1);
                    }
                }

                // Позиция
                if (indices.size() > 0 && indices[0] >= 0 && indices[0] < positions.size()) {
                    vertex.position = positions[indices[0]];
                }

                // Текстурные координаты
                if (indices.size() > 1 && indices[1] >= 0 && indices[1] < texcoords.size()) {
                    vertex.texCoords = texcoords[indices[1]];
                }

                // Нормали
                if (indices.size() > 2 && indices[2] >= 0 && indices[2] < normals.size()) {
                    vertex.normal = normals[indices[2]];
                }

                return vertex;
                };

            // Добавляем треугольник
            out.push_back(parse_vertex(v1));
            out.push_back(parse_vertex(v2));
            out.push_back(parse_vertex(v3));
        }
    }

    computeTangents(out);
}

void generateTerrain(std::vector<Vertex>& out, const char* heightmapPath) {
    int width, height, channels;
    unsigned char* data = stbi_load(heightmapPath, &width, &height, &channels, 1);
    if (!data) {
        float size = 10000.0f;
        int gridSize = 200;
        float step = size / gridSize;
        for (int z = 0; z < gridSize; z++) {
            for (int x = 0; x < gridSize; x++) {
                glm::vec3 v1(-size / 2 + x * step, 0, -size / 2 + z * step);
                glm::vec3 v2(-size / 2 + (x + 1) * step, 0, -size / 2 + z * step);
                glm::vec3 v3(-size / 2 + x * step, 0, -size / 2 + (z + 1) * step);
                glm::vec3 v4(-size / 2 + (x + 1) * step, 0, -size / 2 + (z + 1) * step);

                out.push_back({ v1, glm::vec2(x / (float)gridSize, z / (float)gridSize) * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
                out.push_back({ v2, glm::vec2((x + 1) / (float)gridSize, z / (float)gridSize) * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
                out.push_back({ v3, glm::vec2(x / (float)gridSize, (z + 1) / (float)gridSize) * 10.0f, {0,1,0}, {0,0,0}, 0.0f });

                out.push_back({ v2, glm::vec2((x + 1) / (float)gridSize, z / (float)gridSize) * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
                out.push_back({ v4, glm::vec2((x + 1) / (float)gridSize, (z + 1) / (float)gridSize) * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
                out.push_back({ v3, glm::vec2(x / (float)gridSize, (z + 1) / (float)gridSize) * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
            }
        }
        computeTangents(out);
        return;
    }

    float size = 10000.0f;
    float maxHeight = 400.0f;
    std::vector<std::vector<glm::vec3>> posMap(height, std::vector<glm::vec3>(width));
    for (int z = 0; z < height; z++) {
        for (int x = 0; x < width; x++) {
            float h = (float)data[z * width + x] / 255.0f;
            posMap[z][x] = glm::vec3((x / (float)width - 0.5f) * size, h * maxHeight, (z / (float)height - 0.5f) * size);
        }
    }
    for (int z = 0; z < height - 1; z++) {
        for (int x = 0; x < width - 1; x++) {
            glm::vec2 uv0(x / (float)width, z / (float)height);
            glm::vec2 uv1(x / (float)width, (z + 1) / (float)height);
            glm::vec2 uv2((x + 1) / (float)width, z / (float)height);
            glm::vec2 uv3((x + 1) / (float)width, (z + 1) / (float)height);
            out.push_back({ posMap[z][x], uv0 * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
            out.push_back({ posMap[z + 1][x], uv1 * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
            out.push_back({ posMap[z][x + 1], uv2 * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
            out.push_back({ posMap[z][x + 1], uv2 * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
            out.push_back({ posMap[z + 1][x], uv1 * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
            out.push_back({ posMap[z + 1][x + 1], uv3 * 10.0f, {0,1,0}, {0,0,0}, 0.0f });
        }
    }
    computeTangents(out);
    stbi_image_free(data);
}

void generateSphere(std::vector<Vertex>& out, float radius, int sectors, int stacks, float type = 0.0f) {
    std::vector<Vertex> raw;
    for (int i = 0; i <= stacks; ++i) {
        float stackAngle = M_PI / 2 - (float)i / stacks * M_PI;
        float xy = radius * cosf(stackAngle);
        float z = radius * sinf(stackAngle);
        for (int j = 0; j <= sectors; ++j) {
            float sectorAngle = (float)j / sectors * 2 * M_PI;
            glm::vec3 pos(xy * cosf(sectorAngle), z, xy * sinf(sectorAngle));
            raw.push_back({ pos, glm::vec2((float)j / sectors, (float)i / stacks), glm::normalize(pos), {0,0,0}, type });
        }
    }
    std::vector<Vertex> tris;
    for (int i = 0; i < stacks; ++i) {
        int k1 = i * (sectors + 1);
        int k2 = k1 + sectors + 1;
        for (int j = 0; j < sectors; ++j, ++k1, ++k2) {
            if (i != 0) {
                tris.push_back(raw[k1]);
                tris.push_back(raw[k2]);
                tris.push_back(raw[k1 + 1]);
            }
            if (i != (stacks - 1)) {
                tris.push_back(raw[k1 + 1]);
                tris.push_back(raw[k2]);
                tris.push_back(raw[k2 + 1]);
            }
        }
    }
    computeTangents(tris);
    out.insert(out.end(), tris.begin(), tris.end());
}

void generateCylinder(std::vector<Vertex>& out, float radius, float height, int segments, float type = 0.0f) {
    for (int i = 0; i < segments; i++) {
        float angle1 = 2.0f * M_PI * i / segments;
        float angle2 = 2.0f * M_PI * (i + 1) / segments;

        glm::vec3 p1(radius * cos(angle1), -height / 2, radius * sin(angle1));
        glm::vec3 p2(radius * cos(angle2), -height / 2, radius * sin(angle2));
        glm::vec3 p3(radius * cos(angle1), height / 2, radius * sin(angle1));
        glm::vec3 p4(radius * cos(angle2), height / 2, radius * sin(angle2));

        glm::vec3 n1 = glm::normalize(glm::vec3(cos(angle1), 0, sin(angle1)));
        glm::vec3 n2 = glm::normalize(glm::vec3(cos(angle2), 0, sin(angle2)));

        out.push_back({ p1, glm::vec2(i / (float)segments, 0), n1, {0,0,0}, type });
        out.push_back({ p2, glm::vec2((i + 1) / (float)segments, 0), n2, {0,0,0}, type });
        out.push_back({ p3, glm::vec2(i / (float)segments, 1), n1, {0,0,0}, type });

        out.push_back({ p2, glm::vec2((i + 1) / (float)segments, 0), n2, {0,0,0}, type });
        out.push_back({ p4, glm::vec2((i + 1) / (float)segments, 1), n2, {0,0,0}, type });
        out.push_back({ p3, glm::vec2(i / (float)segments, 1), n1, {0,0,0}, type });
    }
    computeTangents(out);
}

void generateCloudGeometry(std::vector<Vertex>& out) {
    float rs[] = { 1.0f, 0.7f, 0.7f, 0.6f, 0.6f };
    glm::vec3 offs[] = { {0,0,0}, {1.1,0,0}, {-1.1,0,0}, {0,0,0.8}, {0,0,-0.8} };
    for (int i = 0; i < 5; i++) {
        std::vector<Vertex> sphere;
        generateSphere(sphere, rs[i], 12, 12, 0.0f);
        for (auto& v : sphere) {
            v.position += offs[i];
            out.push_back(v);
        }
    }
    computeTangents(out);
}

void generateLantern(std::vector<Vertex>& out) {
    float r = 4.0f;
    float h = 100.0f;
    std::vector<Vertex> body;
    for (int i = 0; i < 20; i++) {
        float a = 2.0f * M_PI * i / 20.0f;
        float na = 2.0f * M_PI * (i + 1) / 20.0f;
        glm::vec3 n(cos(a), 0, sin(a));
        body.push_back({ {cos(a) * r, 0, sin(a) * r}, {0,0}, n, {0,0,0}, 0.0f });
        body.push_back({ {cos(na) * r, 0, sin(na) * r}, {1,0}, n, {0,0,0}, 0.0f });
        body.push_back({ {cos(a) * r, h, sin(a) * r}, {0,1}, n, {0,0,0}, 0.0f });
        body.push_back({ {cos(na) * r, 0, sin(na) * r}, {1,0}, n, {0,0,0}, 0.0f });
        body.push_back({ {cos(na) * r, h, sin(na) * r}, {1,1}, n, {0,0,0}, 0.0f });
        body.push_back({ {cos(a) * r, h, sin(a) * r}, {0,1}, n, {0,0,0}, 0.0f });
    }
    computeTangents(body);
    out.insert(out.end(), body.begin(), body.end());
    std::vector<Vertex> bulb;
    generateSphere(bulb, 10.0f, 12, 12, 1.0f);
    for (auto& v : bulb) {
        v.position.y += h;
        out.push_back(v);
    }
}

void generateChristmasTree(std::vector<Vertex>& out) {
    generateCylinder(out, 3.0f, 30.0f, 8, 0.0f);

    float heights[] = { 30, 70, 110, 150, 190 };
    float radii[] = { 80, 70, 60, 50, 40 };
    for (int tier = 0; tier < 5; tier++) {
        float h = 40.0f;
        float r1 = radii[tier];
        int segments = 16;

        for (int i = 0; i < segments; i++) {
            float a1 = 2.0f * M_PI * i / segments;
            float a2 = 2.0f * M_PI * (i + 1) / segments;

            glm::vec3 p1(r1 * cos(a1), heights[tier], r1 * sin(a1));
            glm::vec3 p2(r1 * cos(a2), heights[tier], r1 * sin(a2));
            glm::vec3 p3(0, heights[tier] + h, 0);

            glm::vec3 n1 = glm::normalize(glm::vec3(cos(a1), 0.3f, sin(a1)));
            glm::vec3 n2 = glm::normalize(glm::vec3(cos(a2), 0.3f, sin(a2)));
            glm::vec3 n3 = glm::normalize((n1 + n2) * 0.5f);

            out.push_back({ p1, glm::vec2(i / (float)segments, 0), n1, {0,0,0}, 0.0f });
            out.push_back({ p2, glm::vec2((i + 1) / (float)segments, 0), n2, {0,0,0}, 0.0f });
            out.push_back({ p3, glm::vec2(i / (float)segments + 0.5f / segments, 1), n3, {0,0,0}, 0.0f });
        }
    }
    computeTangents(out);
}

void generateAirship(std::vector<Vertex>& out) {
    float rx = 120.0f;
    float ry = 40.0f;
    float rz = 40.0f;
    int sectors = 24;
    int stacks = 16;

    std::vector<Vertex> hull;
    for (int i = 0; i <= stacks; ++i) {
        float stackAngle = M_PI / 2 - (float)i / stacks * M_PI;
        float y = ry * sinf(stackAngle);
        float xz = cosf(stackAngle);

        for (int j = 0; j <= sectors; ++j) {
            float sectorAngle = (float)j / sectors * 2 * M_PI;
            glm::vec3 pos(rx * xz * cosf(sectorAngle), y, rz * xz * sinf(sectorAngle));
            glm::vec3 normal = glm::normalize(glm::vec3(pos.x / rx / rx, pos.y / ry / ry, pos.z / rz / rz));
            hull.push_back({ pos, glm::vec2((float)j / sectors, (float)i / stacks), normal, {0,0,0}, 0.0f });
        }
    }

    std::vector<Vertex> tris;
    for (int i = 0; i < stacks; ++i) {
        int k1 = i * (sectors + 1);
        int k2 = k1 + sectors + 1;
        for (int j = 0; j < sectors; ++j, ++k1, ++k2) {
            if (i != 0) {
                tris.push_back(hull[k1]);
                tris.push_back(hull[k2]);
                tris.push_back(hull[k1 + 1]);
            }
            if (i != (stacks - 1)) {
                tris.push_back(hull[k1 + 1]);
                tris.push_back(hull[k2]);
                tris.push_back(hull[k2 + 1]);
            }
        }
    }
    computeTangents(tris);
    out.insert(out.end(), tris.begin(), tris.end());

    float cabinHeight = 25.0f;
    float cabinWidth = 20.0f;
    float cabinDepth = 15.0f;
    glm::vec3 cabinPos(0, -ry + 10.0f, 0);

    glm::vec3 vertices[] = {
        {cabinPos.x - cabinWidth, cabinPos.y, cabinPos.z - cabinDepth},
        {cabinPos.x + cabinWidth, cabinPos.y, cabinPos.z - cabinDepth},
        {cabinPos.x - cabinWidth, cabinPos.y + cabinHeight, cabinPos.z - cabinDepth},
        {cabinPos.x + cabinWidth, cabinPos.y + cabinHeight, cabinPos.z - cabinDepth},
        {cabinPos.x - cabinWidth, cabinPos.y, cabinPos.z + cabinDepth},
        {cabinPos.x + cabinWidth, cabinPos.y, cabinPos.z + cabinDepth},
        {cabinPos.x - cabinWidth, cabinPos.y + cabinHeight, cabinPos.z + cabinDepth},
        {cabinPos.x + cabinWidth, cabinPos.y + cabinHeight, cabinPos.z + cabinDepth}
    };

    int indices[] = {
        0,1,2, 1,3,2,
        4,6,5, 5,6,7,
        0,4,1, 1,4,5,
        2,3,6, 3,7,6,
        0,2,4, 2,6,4,
        1,5,3, 3,5,7
    };

    for (int i = 0; i < 36; i++) {
        glm::vec3 pos = vertices[indices[i]];
        glm::vec3 normal;
        if (i < 6) normal = { 0,0,-1 };
        else if (i < 12) normal = { 0,0,1 };
        else if (i < 18) normal = { 0,-1,0 };
        else if (i < 24) normal = { 0,1,0 };
        else if (i < 30) normal = { -1,0,0 };
        else normal = { 1,0,0 };

        out.push_back({ pos, glm::vec2(0,0), normal, {0,0,0}, 0.0f });
    }

    computeTangents(out);
}

GameObject create_obj(std::string type, std::string png, std::string nmap = "", glm::vec3* instPos = nullptr, int instCount = 0, float sType = 0.0f) {
    std::vector<Vertex> v;
    if (type == "GEN_LANTERN") generateLantern(v);
    else if (type == "GEN_SPHERE") generateSphere(v, 1.0f, 24, 24, sType);
    else if (type == "GEN_TERRAIN") generateTerrain(v, "heightmap.jpg");
    else if (type == "GEN_CLOUD") generateCloudGeometry(v);
    else if (type == "GEN_TREE") generateChristmasTree(v);
    else if (type == "GEN_AIRSHIP") generateAirship(v);
    else if (type == "GEN_CYLINDER") generateCylinder(v, 1.0f, 2.0f, 16, sType);
    else load_obj(type, v);

    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), 0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoords));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, type));

    if (instPos) {
        unsigned int ivbo;
        glGenBuffers(1, &ivbo);
        glBindBuffer(GL_ARRAY_BUFFER, ivbo);
        glBufferData(GL_ARRAY_BUFFER, instCount * sizeof(glm::vec3), instPos, GL_STATIC_DRAW);
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), 0);
        glVertexAttribDivisor(5, 1);
    }
    return { vao, (png != "" ? load_texture(png.c_str()) : 0), (nmap != "" ? load_texture(nmap.c_str()) : 0), (int)v.size() };
}

int main() {
    srand(static_cast<unsigned int>(time(0)));

    for (int i = 0; i < NUM_BALLOONS; i++) {
        balloonPos[i] = glm::vec3(rand() % 6000 - 3000, 350 + rand() % 400, rand() % 6000 - 3000);
        balloonColors[i] = glm::vec3((rand() % 100) / 100.f, (rand() % 100) / 100.f, (rand() % 100) / 100.f);
        balloonActive[i] = true;
    }

    for (int i = 0; i < NUM_CLOUDS; i++) {
        cloudPos[i] = glm::vec3(rand() % 8000 - 4000, 1100 + rand() % 700, rand() % 8000 - 4000);
    }

    for (int i = 0; i < NUM_TREES; i++) {
        treePositions[i] = glm::vec3(rand() % 4000 - 2000, 0, rand() % 4000 - 2000);
    }

    if (!glfwInit()) return -1;
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Christmas Airship", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    GLenum err = glewInit();
    if (err != GLEW_OK) {
        std::cerr << "GLEW Error: " << glewGetErrorString(err) << std::endl;
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    unsigned int prog = CreateShaderProgram();
    glUseProgram(prog);

    GameObject field = create_obj("GEN_TERRAIN", "field_texture.png");
    GameObject airship = create_obj("GEN_AIRSHIP", "airship_texture.png", "airship_normal.png");
    GameObject tree = create_obj("GEN_TREE", "tree_texture.png");
    GameObject lantern = create_obj("GEN_LANTERN", "", "", lanternPositions, NUM_LANTERNS);
    GameObject glowSphere = create_obj("GEN_SPHERE", "", "", nullptr, 0, 1.0f);
    GameObject clouds = create_obj("GEN_CLOUD", "", "", cloudPos, NUM_CLOUDS);
    GameObject balloonObj = create_obj("GEN_SPHERE", "", "", nullptr, 0, 1.0f);

    Camera cam;
    cam.pitch = -25.0f;
    cam.yaw = 180.0f;
    cam.distance = 800.0f;

    glm::vec3 airshipPos(0, 600, 0);
    float airshipSpeed = 500.0f;
    float lastFrame = 0.0f;

    bool spotlightOn = false;
    bool fPressed = false;
    bool isAimMode = false;
    bool cPressed = false;

    int mLoc = glGetUniformLocation(prog, "m");
    int vLoc = glGetUniformLocation(prog, "v");
    int pLoc = glGetUniformLocation(prog, "pr");
    int uTexLoc = glGetUniformLocation(prog, "useTexture");
    int lDirLoc = glGetUniformLocation(prog, "lightDir");
    int lpLoc = glGetUniformLocation(prog, "lanternPos");
    int iLoc = glGetUniformLocation(prog, "isInstanced");
    int cLoc = glGetUniformLocation(prog, "baseColor");
    int tLoc = glGetUniformLocation(prog, "time");
    int iclLoc = glGetUniformLocation(prog, "isCloud");
    int nmLoc = glGetUniformLocation(prog, "useNormalMap");
    int spotlightOnLoc = glGetUniformLocation(prog, "spotlightOn");
    int spotlightPosLoc = glGetUniformLocation(prog, "spotlightPos");
    int spotlightDirLoc = glGetUniformLocation(prog, "spotlightDir");

    glUniform1i(glGetUniformLocation(prog, "t"), 0);
    glUniform1i(glGetUniformLocation(prog, "nm"), 1);

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = static_cast<float>(glfwGetTime());
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // Управление прожектором (клавиша F)
        if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS && !fPressed) {
            spotlightOn = !spotlightOn;
            fPressed = true;
            std::cout << "Spotlight: " << (spotlightOn ? "ON" : "OFF") << std::endl;
        }
        if (glfwGetKey(window, GLFW_KEY_F) == GLFW_RELEASE) fPressed = false;

        // Переключение режима камеры (клавиша C)
        if (glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS && !cPressed) {
            isAimMode = !isAimMode;
            cPressed = true;
            cam.pitch = isAimMode ? -10.0f : -25.0f;
            std::cout << "Camera mode: " << (isAimMode ? "aiming" : "overview") << std::endl;
        }
        if (glfwGetKey(window, GLFW_KEY_C) == GLFW_RELEASE) cPressed = false;

        float moveSpeed = airshipSpeed * deltaTime;
        glm::vec3 camForward = cam.GetForward();
        glm::vec3 flatForward = glm::normalize(glm::vec3(camForward.x, 0, camForward.z));
        glm::vec3 flatRight = glm::normalize(glm::cross(flatForward, glm::vec3(0, 1, 0)));

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) airshipPos += flatForward * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) airshipPos -= flatForward * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) airshipPos -= flatRight * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) airshipPos += flatRight * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) airshipPos.y += moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) airshipPos.y -= moveSpeed;

        if (airshipPos.y < 300) airshipPos.y = 300;
        if (airshipPos.y > 1200) airshipPos.y = 1200;

        // Позиция и направление прожектора
        glm::vec3 spotlightPos = airshipPos;
        glm::vec3 spotlightDir;
        if (isAimMode) {
            spotlightDir = cam.GetForward();
        }
        else {
            spotlightDir = -cam.GetForward(); // В режиме обзора светит вперед по направлению движения
        }

        float lookSpeed = 80.0f * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) cam.pitch += lookSpeed;
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) cam.pitch -= lookSpeed;
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) cam.yaw += lookSpeed;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) cam.yaw -= lookSpeed;

        if (cam.pitch > 89.0f) cam.pitch = 89.0f;
        if (cam.pitch < -89.0f) cam.pitch = -89.0f;

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glClearColor(0.02f, 0.03f, 0.08f, 1.0f);

        glm::mat4 projection = glm::perspective(glm::radians(60.0f), 1280.0f / 720.0f, 1.0f, 30000.0f);
        glm::mat4 view = isAimMode ? cam.GetViewAim(airshipPos) : cam.GetView(airshipPos);

        glUniformMatrix4fv(pLoc, 1, 0, glm::value_ptr(projection));
        glUniformMatrix4fv(vLoc, 1, 0, glm::value_ptr(view));

        glm::vec3 sunDir = glm::normalize(glm::vec3(0.3f, 0.5f, 0.4f));
        glUniform3f(lDirLoc, sunDir.x, sunDir.y, sunDir.z);
        glUniform3fv(lpLoc, NUM_LANTERNS, glm::value_ptr(lanternPositions[0]));
        glUniform1f(tLoc, currentFrame);

        // Передача параметров прожектора
        glUniform1i(spotlightOnLoc, spotlightOn ? 1 : 0);
        glUniform3fv(spotlightPosLoc, 1, glm::value_ptr(spotlightPos));
        glUniform3fv(spotlightDirLoc, 1, glm::value_ptr(spotlightDir));

        glUniform1i(iclLoc, 0);
        glUniform1i(iLoc, 0);
        glUniform1i(uTexLoc, 1);
        glUniform1i(nmLoc, 0);
        glUniformMatrix4fv(mLoc, 1, 0, glm::value_ptr(glm::mat4(1.0f)));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, field.texture);
        glBindVertexArray(field.vao);
        glDrawArrays(GL_TRIANGLES, 0, field.vertexCount);

        glUniformMatrix4fv(mLoc, 1, 0, glm::value_ptr(glm::scale(glm::translate(glm::mat4(1.0f), { 0, 0, 0 }), { 2.f, 2.f, 2.f })));
        glBindTexture(GL_TEXTURE_2D, tree.texture);
        glBindVertexArray(tree.vao);
        glDrawArrays(GL_TRIANGLES, 0, tree.vertexCount);

        glUniform1i(iLoc, 1);
        glUniform1i(uTexLoc, 0);
        glUniform3f(cLoc, 1.0f, 0.95f, 0.6f);
        glUniformMatrix4fv(mLoc, 1, 0, glm::value_ptr(glm::mat4(1.0f)));
        glBindVertexArray(lantern.vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, lantern.vertexCount, NUM_LANTERNS);

        glUniform1i(iLoc, 0);
        glBindVertexArray(glowSphere.vao);
        for (int i = 0; i < NUM_BALLOONS; i++) {
            if (balloonActive[i]) {
                glUniform3fv(cLoc, 1, glm::value_ptr(balloonColors[i]));
                glUniformMatrix4fv(mLoc, 1, 0, glm::value_ptr(glm::scale(glm::translate(glm::mat4(1.0f), balloonPos[i]), { 40.f, 40.f, 40.f })));
                glDrawArrays(GL_TRIANGLES, 0, glowSphere.vertexCount);
            }
        }

        glUniform1i(iclLoc, 1);
        glUniform1i(iLoc, 1);
        glUniform3f(cLoc, 0.2f, 0.2f, 0.25f);
        glUniformMatrix4fv(mLoc, 1, 0, glm::value_ptr(glm::scale(glm::mat4(1.0f), { 400.f, 200.f, 400.f })));
        glBindVertexArray(clouds.vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, clouds.vertexCount, NUM_CLOUDS);

        glUniform1i(iclLoc, 0);
        glUniform1i(iLoc, 0);
        glUniform1i(uTexLoc, 1);
        glUniform1i(nmLoc, 1);
        glm::mat4 airshipTransform = glm::scale(
            glm::rotate(
                glm::translate(glm::mat4(1.0f), airshipPos),
                glm::radians(cam.yaw + 90.0f),
                { 0,1,0 }
            ),
            { 1.5f, 1.5f, 1.5f }
        );
        glUniformMatrix4fv(mLoc, 1, 0, glm::value_ptr(airshipTransform));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, airship.texture);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, airship.normalMap);
        glBindVertexArray(airship.vao);
        glDrawArrays(GL_TRIANGLES, 0, airship.vertexCount);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}