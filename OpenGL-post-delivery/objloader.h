#pragma once
#include <GL/glew.h>
#include <string>
#include <vector>
#include <unordered_map>
#include "math3d.h"

struct Vertex {
    GLfloat x, y, z;
    GLfloat u, v;
    GLfloat nx, ny, nz;
};

struct SubMesh {
    std::vector<Vertex> vertices;
    std::string materialName;
    GLuint texture = 0;
    GLuint lightmap = 0;      // <-- добавлено
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLsizei count = 0;
};

struct Mesh {
    std::vector<SubMesh> submeshes;
    Vec3 center;
    float extent = 0;
};

struct MaterialInfo {
    std::string diffuseMap;
};

std::unordered_map<std::string, MaterialInfo>
loadMTL(const std::string& filename);

Mesh loadOBJ(const std::string& filename,
    const std::string& baseDir = "");

GLuint loadTextureFromFile(const std::string& path);
GLuint loadLightmapFromFile(const std::string& path);   // <-- добавлено
void setupSubMesh(SubMesh& sm);
void releaseMesh(Mesh& mesh);