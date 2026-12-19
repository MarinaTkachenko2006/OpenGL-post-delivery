#include "scene.h"
#include "shaders.h"
#include "gl_utils.h"

#include <SFML/Window/Keyboard.hpp>
#include <SFML/Graphics/Image.hpp>
#include <iostream>
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <random>
#include <fstream>
#include <algorithm>

static float meshHeightY(const Mesh& mesh) {
    float minY = 1e30f, maxY = -1e30f;
    for (const auto& sm : mesh.submeshes)
        for (const auto& v : sm.vertices) {
            if (v.y < minY) minY = v.y;
            if (v.y > maxY) maxY = v.y;
        }
    return (maxY > minY) ? (maxY - minY) : 0.0f;
}

static float meshRadiusXZ(const Mesh& mesh) {
    float maxR = 0.0f;
    for (const auto& sm : mesh.submeshes)
        for (const auto& v : sm.vertices) {
            float r = std::sqrt(v.x * v.x + v.z * v.z);
            if (r > maxR) maxR = r;
        }
    return maxR;
}

static void ensureTerrainFiles() {
    const std::string hmPath = "models/obj1/heightmap.png";
    const std::string txPath = "models/obj1/texture.jpg";

    std::ifstream fHm(hmPath);
    if (!fHm.good()) {
        sf::Image hm;
        const int N = 256;
        hm.resize({ (unsigned)N, (unsigned)N }, sf::Color(0, 0, 0));

        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                float u = (float)x / (N - 1);
                float v = (float)y / (N - 1);
                float h = 0.5f;
                h += 0.25f * std::sin(u * 6.283f * 2.0f) * std::cos(v * 6.283f * 2.0f);
                h += 0.15f * std::sin(u * 6.283f * 5.0f + 1.3f) * std::cos(v * 6.283f * 3.0f);
                h += 0.10f * std::sin((u + v) * 6.283f * 4.0f);
                h = std::clamp(h, 0.0f, 1.0f);
                unsigned char c = (unsigned char)(h * 255.0f);
                hm.setPixel({ (unsigned)x, (unsigned)y }, sf::Color(c, c, c));
            }
        hm.saveToFile(hmPath);
        std::cout << "[TERRAIN] создан heightmap: " << hmPath << "\n";
    }

    std::ifstream fTx(txPath);
    if (!fTx.good()) {
        sf::Image tx;
        const int N = 128;
        tx.resize({ (unsigned)N, (unsigned)N }, sf::Color(60, 120, 40));

        std::mt19937 rng(777);
        std::uniform_int_distribution<int> d(-25, 25);
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                int g = 90 + d(rng);
                int r = 40 + d(rng) / 3;
                int b = 40 + d(rng) / 3;
                tx.setPixel({ (unsigned)x, (unsigned)y },
                    sf::Color((unsigned char)std::clamp(r, 0, 255),
                        (unsigned char)std::clamp(g, 0, 255),
                        (unsigned char)std::clamp(b, 0, 255)));
            }
        tx.saveToFile(txPath);
        std::cout << "[TERRAIN] создана текстура: " << txPath << "\n";
    }
}

static Mesh generateTerrain(const std::string& heightmapPath,
    const std::string& texturePath,
    int gridN, float worldSize, float maxHeight)
{
    Mesh mesh;
    sf::Image hm;
    if (!hm.loadFromFile(heightmapPath)) {
        std::cerr << "[TERRAIN] не загружена heightmap: " << heightmapPath << "\n";
        return mesh;
    }
    hm.flipVertically();

    auto sz = hm.getSize();
    float sx = (float)(sz.x - 1);
    float sy = (float)(sz.y - 1);

    auto sampleHeight = [&](float u, float v) -> float {
        float fx = u * sx, fy = v * sy;
        int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
        int x1 = std::min(x0 + 1, (int)sz.x - 1);
        int y1 = std::min(y0 + 1, (int)sz.y - 1);
        float tx = fx - x0, ty = fy - y0;
        float h00 = hm.getPixel({ (unsigned)x0, (unsigned)y0 }).r / 255.0f;
        float h10 = hm.getPixel({ (unsigned)x1, (unsigned)y0 }).r / 255.0f;
        float h01 = hm.getPixel({ (unsigned)x0, (unsigned)y1 }).r / 255.0f;
        float h11 = hm.getPixel({ (unsigned)x1, (unsigned)y1 }).r / 255.0f;
        float h0 = h00 * (1 - tx) + h10 * tx;
        float h1 = h01 * (1 - tx) + h11 * tx;
        return (h0 * (1 - ty) + h1 * ty) * maxHeight;
        };

    std::vector<Vertex> grid;
    grid.reserve((size_t)gridN * gridN);
    for (int j = 0; j < gridN; ++j)
        for (int i = 0; i < gridN; ++i) {
            float u = (float)i / (gridN - 1);
            float v = (float)j / (gridN - 1);
            Vertex vert{};
            vert.x = (u - 0.5f) * worldSize;
            vert.y = sampleHeight(u, v);
            vert.z = (v - 0.5f) * worldSize;
            vert.u = u * 4.0f;
            vert.v = v * 4.0f;
            grid.push_back(vert);
        }

    std::vector<unsigned> idx;
    idx.reserve((size_t)(gridN - 1) * (gridN - 1) * 6);
    for (int j = 0; j < gridN - 1; ++j)
        for (int i = 0; i < gridN - 1; ++i) {
            unsigned a = j * gridN + i;
            unsigned b = a + 1;
            unsigned c = a + gridN;
            unsigned d = c + 1;
            idx.push_back(a); idx.push_back(c); idx.push_back(b);
            idx.push_back(b); idx.push_back(c); idx.push_back(d);
        }

    SubMesh sm;
    sm.materialName = "terrain";
    sm.texture = loadTextureFromFile(texturePath);
    sm.vertices.reserve(idx.size());
    for (size_t k = 0; k < idx.size(); ++k)
        sm.vertices.push_back(grid[idx[k]]);

    for (size_t k = 0; k + 2 < sm.vertices.size(); k += 3) {
        Vertex& A = sm.vertices[k];
        Vertex& B = sm.vertices[k + 1];
        Vertex& C = sm.vertices[k + 2];
        float ux = B.x - A.x, uy = B.y - A.y, uz = B.z - A.z;
        float vx = C.x - A.x, vy = C.y - A.y, vz = C.z - A.z;
        float nx = uy * vz - uz * vy;
        float ny = uz * vx - ux * vz;
        float nz = ux * vy - uy * vx;
        float l = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (l > 1e-8f) { nx /= l; ny /= l; nz /= l; }
        A.nx = B.nx = C.nx = nx;
        A.ny = B.ny = C.ny = ny;
        A.nz = B.nz = C.nz = nz;
    }

    mesh.submeshes.push_back(std::move(sm));

    Vec3 minV = { 1e9f, 1e9f, 1e9f };
    Vec3 maxV = { -1e9f, -1e9f, -1e9f };
    for (const auto& s : mesh.submeshes)
        for (const auto& v : s.vertices) {
            minV.x = std::min(minV.x, v.x); maxV.x = std::max(maxV.x, v.x);
            minV.y = std::min(minV.y, v.y); maxV.y = std::max(maxV.y, v.y);
            minV.z = std::min(minV.z, v.z); maxV.z = std::max(maxV.z, v.z);
        }
    mesh.center = { (minV.x + maxV.x) * 0.5f,
                    (minV.y + maxV.y) * 0.5f,
                    (minV.z + maxV.z) * 0.5f };
    mesh.extent = std::max({ maxV.x - minV.x,
                             maxV.y - minV.y,
                             maxV.z - minV.z });

    std::cout << "[TERRAIN] сгенерирован: grid=" << gridN
        << ", worldSize=" << worldSize
        << ", maxHeight=" << maxHeight
        << ", extent=" << mesh.extent << "\n";
    return mesh;
}

static Mesh bakeMesh(const Mesh& src, const Mat4& model) {
    Mesh out = src;
    for (auto& sm : out.submeshes)
        for (auto& v : sm.vertices) {
            Vec3 p = { v.x, v.y, v.z };
            Vec3 r;
            r.x = model.m[0] * p.x + model.m[4] * p.y + model.m[8] * p.z + model.m[12];
            r.y = model.m[1] * p.x + model.m[5] * p.y + model.m[9] * p.z + model.m[13];
            r.z = model.m[2] * p.x + model.m[6] * p.y + model.m[10] * p.z + model.m[14];
            v.x = r.x; v.y = r.y; v.z = r.z;
        }
    return out;
}

static bool terrainHeightAt(const Mesh& terrain, float x, float z, float& outY) {
    float bestY = -1e30f;
    bool found = false;
    for (const auto& sm : terrain.submeshes) {
        const auto& v = sm.vertices;
        for (size_t i = 0; i + 2 < v.size(); i += 3) {
            const Vertex& a = v[i];
            const Vertex& b = v[i + 1];
            const Vertex& c = v[i + 2];
            float denom = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
            if (std::fabs(denom) < 1e-8f) continue;
            float w1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / denom;
            float w2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / denom;
            float w3 = 1.0f - w1 - w2;
            if (w1 < 0.0f || w2 < 0.0f || w3 < 0.0f) continue;
            float y = w1 * a.y + w2 * b.y + w3 * c.y;
            if (y > bestY) { bestY = y; found = true; }
        }
    }
    if (found) { outY = bestY; return true; }
    return false;
}

Scene::Scene() {
    lightDir = Vec3(0.4f, 1.0f, 0.6f);

    baseScale[OBJ_FIELD] = 1.0f;
    baseScale[OBJ_TREE] = 0.1f;
    baseScale[OBJ_SHIP] = 0.1f;
    baseScale[OBJ_TARGET] = 1.0f;
    baseScale[OBJ_DECO5] = 1.0f;
    baseScale[OBJ_DECO6] = 1.0f;
    baseScale[OBJ_LAMP] = 1.0f;
    baseScale[OBJ_DECO9] = 1.0f;

    shipPos = Vec3(0.0f, 6.0f, 0.0f);
    shipVel = Vec3(0.0f, 0.0f, 0.0f);
}

Scene::~Scene() {
    release();
}

float Scene::meshMinY(const Mesh& mesh) const {
    float minY = 1e30f;
    for (const auto& sm : mesh.submeshes)
        for (const auto& v : sm.vertices)
            if (v.y < minY) minY = v.y;
    return (minY < 1e29f) ? minY : 0.0f;
}

void Scene::initShader() {
    GLuint vShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vShader, 1, &VERTEX_SHADER_SRC, NULL);
    glCompileShader(vShader);
    ShaderLog(vShader);

    GLuint fShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fShader, 1, &FRAGMENT_SHADER_SRC, NULL);
    glCompileShader(fShader);
    ShaderLog(fShader);

    program = glCreateProgram();
    glAttachShader(program, vShader);
    glAttachShader(program, fShader);
    glLinkProgram(program);

    int link_ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &link_ok);
    if (!link_ok) {
        int len = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &len);
        if (len > 1) {
            std::vector<char> log(len);
            glGetProgramInfoLog(program, len, nullptr, log.data());
            std::cerr << "Program link log: " << log.data() << std::endl;
        }
        std::exit(1);
    }
    checkOpenGLerror();
}

void Scene::init() {
    initShader();

    ensureTerrainFiles();

    meshes[OBJ_FIELD] = generateTerrain(
        "models/obj1/heightmap.png",
        "models/obj1/texture.jpg",
        192, 20.0f, 3.0f);
    for (auto& sm : meshes[OBJ_FIELD].submeshes)
        setupSubMesh(sm);

    const char* paths[OBJ_COUNT] = {
        nullptr,
        "models/obj2/model.obj",
        "models/obj3/model.obj",
        "models/obj4/model.obj",
        "models/obj5/model.obj",
        "models/obj6/model.obj",
        "models/obj7/model.obj",
        "models/obj9/model.obj"
    };
    const char* dirs[OBJ_COUNT] = {
        nullptr,
        "models/obj2", "models/obj3",
        "models/obj4", "models/obj5", "models/obj6", "models/obj7",
        "models/obj9"
    };

    for (int i = 1; i < OBJ_COUNT; ++i) {
        meshes[i] = loadOBJ(paths[i], dirs[i]);
        for (auto& sm : meshes[i].submeshes)
            setupSubMesh(sm);
    }

    fallbackTexture = createCheckerTexture();
    whiteTexture = createWhiteTexture();     // <-- добавлено

    {
        float s = baseScale[OBJ_FIELD];
        float lift = -meshMinY(meshes[OBJ_FIELD]) * s;
        Mat4 terrainModel = mat4Mul(mat4Translate(0.0f, lift, 0.0f),
            mat4Scale(s));
        terrainWorld = bakeMesh(meshes[OBJ_FIELD], terrainModel);
    }

    generateObjects();

    glEnable(GL_DEPTH_TEST);
    checkOpenGLerror();
}

void Scene::generateObjects() {
    std::mt19937 rng(12345);
    std::uniform_real_distribution<float> dist(-9.0f, 9.0f);
    std::uniform_real_distribution<float> distScale(0.7f, 1.3f);

    const float FIELD_HALF = 9.0f;
    const float MARGIN = 0.3f;
    const int   MAX_TRIES = 1000;

    std::vector<Placed> placed;
    placed.reserve(40);

    auto groundY = [&](float x, float z) -> float {
        float y = 0.0f;
        if (terrainHeightAt(terrainWorld, x, z, y)) return y;
        return 0.0f;
        };

    {
        float treeScale = baseScale[OBJ_TREE];
        float treeR = 0.5f * meshes[OBJ_TREE].extent * treeScale;
        float y = groundY(0.0f, 0.0f);
        placed.push_back({ Vec3(0.0f, y, 0.0f), treeScale, treeR });
    }

    auto tryPlace = [&](const Mesh& mesh, float baseSc,
        std::vector<Placed>& out) -> bool
        {
            for (int attempt = 0; attempt < MAX_TRIES; ++attempt) {
                float x = dist(rng);
                float z = dist(rng);
                float s = baseSc * distScale(rng);
                float r = 0.5f * mesh.extent * s;

                if (x - r < -FIELD_HALF || x + r > FIELD_HALF ||
                    z - r < -FIELD_HALF || z + r > FIELD_HALF)
                    continue;

                float y;
                if (!terrainHeightAt(terrainWorld, x, z, y))
                    continue;

                bool ok = true;
                for (const auto& o : placed) {
                    float dx = x - o.pos.x;
                    float dz = z - o.pos.z;
                    float need = r + o.radius + MARGIN;
                    if (dx * dx + dz * dz < need * need) { ok = false; break; }
                }
                if (!ok) continue;

                Placed pl{ Vec3(x, y, z), s, r };
                placed.push_back(pl);
                out.push_back(pl);
                return true;
            }
            return false;
        };

    const int N = 5;

    targets.clear();
    for (int i = 0; i < N; ++i)
        if (!tryPlace(meshes[OBJ_TARGET], baseScale[OBJ_TARGET], targets))
            std::cerr << "WARN: cannot place target " << i << "\n";

    decos5.clear();
    for (int i = 0; i < N; ++i)
        if (!tryPlace(meshes[OBJ_DECO5], baseScale[OBJ_DECO5], decos5))
            std::cerr << "WARN: cannot place deco5 " << i << "\n";

    decos6.clear();
    for (int i = 0; i < N; ++i)
        if (!tryPlace(meshes[OBJ_DECO6], baseScale[OBJ_DECO6], decos6))
            std::cerr << "WARN: cannot place deco6 " << i << "\n";

    decos9.clear();
    for (int i = 0; i < N; ++i)
        if (!tryPlace(meshes[OBJ_DECO9], baseScale[OBJ_DECO9], decos9))
            std::cerr << "WARN: cannot place deco9 " << i << "\n";

    lamps.clear();
    const int LAMP_COUNT = 4;
    for (int i = 0; i < LAMP_COUNT; ++i) {
        bool placedOk = false;
        for (int attempt = 0; attempt < MAX_TRIES && !placedOk; ++attempt) {
            float x = dist(rng);
            float z = dist(rng);
            float lr = 0.5f * meshes[OBJ_LAMP].extent * baseScale[OBJ_LAMP];

            if (x - lr < -FIELD_HALF || x + lr > FIELD_HALF ||
                z - lr < -FIELD_HALF || z + lr > FIELD_HALF)
                continue;

            float y;
            if (!terrainHeightAt(terrainWorld, x, z, y))
                continue;

            bool ok = true;
            for (const auto& o : placed) {
                float dx = x - o.pos.x;
                float dz = z - o.pos.z;
                float need = lr + o.radius + MARGIN;
                if (dx * dx + dz * dz < need * need) { ok = false; break; }
            }
            if (!ok) continue;

            lamps.push_back(Vec3(x, y + 0.5f, z));
            placed.push_back({ Vec3(x, y, z), baseScale[OBJ_LAMP], lr });
            placedOk = true;
        }
        if (!placedOk)
            std::cerr << "WARN: cannot place lamp " << i << "\n";
    }
}

float Scene::obstacleTopAt(float x, float z) const {
    float base = 0.0f;
    terrainHeightAt(terrainWorld, x, z, base);
    float top = base;

    auto consider = [&](const Vec3& pos, float radiusXZ, float height) {
        float dx = x - pos.x;
        float dz = z - pos.z;
        if (dx * dx + dz * dz <= radiusXZ * radiusXZ) {
            float objTop = pos.y + height;
            if (objTop > top) top = objTop;
        }
        };

    {
        float treeScale = baseScale[OBJ_TREE];
        float treeR = meshRadiusXZ(meshes[OBJ_TREE]) * treeScale;
        float treeH = meshHeightY(meshes[OBJ_TREE]) * treeScale;
        float treeY = 0.0f;
        terrainHeightAt(terrainWorld, 0.0f, 0.0f, treeY);
        consider(Vec3(0.0f, treeY, 0.0f), treeR, treeH);
    }
    for (const auto& t : targets) {
        float h = meshHeightY(meshes[OBJ_TARGET]) * t.scale;
        consider(t.pos, t.radius, h);
    }
    for (const auto& d : decos5) {
        float h = meshHeightY(meshes[OBJ_DECO5]) * d.scale;
        consider(d.pos, d.radius, h);
    }
    for (const auto& d : decos6) {
        float h = meshHeightY(meshes[OBJ_DECO6]) * d.scale;
        consider(d.pos, d.radius, h);
    }
    for (const auto& d : decos9) {
        float h = meshHeightY(meshes[OBJ_DECO9]) * d.scale;
        consider(d.pos, d.radius, h);
    }
    for (const auto& lp : lamps) {
        float gy = 0.0f;
        terrainHeightAt(terrainWorld, lp.x, lp.z, gy);
        float lr = meshRadiusXZ(meshes[OBJ_LAMP]) * baseScale[OBJ_LAMP];
        float lh = meshHeightY(meshes[OBJ_LAMP]) * baseScale[OBJ_LAMP];
        consider(Vec3(lp.x, gy, lp.z), lr, lh);
    }

    return top;
}

void Scene::updateShip(float dt) {
    const float ACCEL = 6.0f;
    const float DAMP = 3.0f;
    const float MAXV = 4.0f;
    const float CLEARANCE = 0.5f;
    const float FIELD_HALF = 9.0f;

    Vec3 input(0, 0, 0);
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A))        input.x -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D))        input.x += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W))        input.z -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S))        input.z += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))       input.y += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))     input.y -= 1.0f;

    shipVel.x += input.x * ACCEL * dt;
    shipVel.y += input.y * ACCEL * dt;
    shipVel.z += input.z * ACCEL * dt;

    float damp = std::exp(-DAMP * dt);
    shipVel.x *= damp; shipVel.y *= damp; shipVel.z *= damp;

    float vl = std::sqrt(shipVel.x * shipVel.x + shipVel.y * shipVel.y + shipVel.z * shipVel.z);
    if (vl > MAXV) {
        float k = MAXV / vl;
        shipVel.x *= k; shipVel.y *= k; shipVel.z *= k;
    }

    // Горизонталь: границы поля + проверка препятствия
    float newX = shipPos.x + shipVel.x * dt;
    float newZ = shipPos.z + shipVel.z * dt;

    if (newX < -FIELD_HALF) { newX = -FIELD_HALF; shipVel.x = 0.0f; }
    if (newX > FIELD_HALF) { newX = FIELD_HALF; shipVel.x = 0.0f; }
    if (newZ < -FIELD_HALF) { newZ = -FIELD_HALF; shipVel.z = 0.0f; }
    if (newZ > FIELD_HALF) { newZ = FIELD_HALF; shipVel.z = 0.0f; }

    float needY = obstacleTopAt(newX, newZ) + CLEARANCE;
    if (shipPos.y >= needY) {
        shipPos.x = newX;
        shipPos.z = newZ;
    }
    else {
        shipVel.x = 0.0f;
        shipVel.z = 0.0f;
    }

    // Вертикаль: не провалиться сквозь объект
    float newY = shipPos.y + shipVel.y * dt;
    float floorY = obstacleTopAt(shipPos.x, shipPos.z) + CLEARANCE;
    if (newY < floorY) {
        newY = floorY;
        if (shipVel.y < 0.0f) shipVel.y = 0.0f;
    }
    shipPos.y = newY;
}

void Scene::update(float dt) {
    updateShip(dt);
}

void Scene::drawMesh(const Mesh& mesh, const Mat4& model, const Mat4& viewProj,
    const Vec3& eye, const Vec3& tint,
    int targetMode, float timeSec,
    const Vec3& targetCenter, float targetRadius,
    int effect, float objHeight)
{
    Mat3 normalMat = mat3InverseTranspose(mat3FromMat4(model));

    glUniformMatrix4fv(glGetUniformLocation(program, "transform.model"), 1, GL_FALSE, model.m);
    glUniformMatrix4fv(glGetUniformLocation(program, "transform.viewProjection"), 1, GL_FALSE, viewProj.m);
    glUniformMatrix3fv(glGetUniformLocation(program, "transform.normal"), 1, GL_FALSE, normalMat.m);
    glUniform3f(glGetUniformLocation(program, "transform.viewPosition"), eye.x, eye.y, eye.z);

    glUniform4f(glGetUniformLocation(program, "light.position"), lightDir.x, lightDir.y, lightDir.z, 0.0f);
    glUniform4f(glGetUniformLocation(program, "light.ambient"), 0.35f, 0.35f, 0.40f, 1.0f);
    glUniform4f(glGetUniformLocation(program, "light.diffuse"), 0.90f, 0.90f, 0.90f, 1.0f);
    glUniform4f(glGetUniformLocation(program, "light.specular"), 0.80f, 0.80f, 0.80f, 1.0f);

    glUniform4f(glGetUniformLocation(program, "material.ambient"),
        tint.x * 0.5f, tint.y * 0.5f, tint.z * 0.5f, 1.0f);
    glUniform4f(glGetUniformLocation(program, "material.diffuse"),
        tint.x, tint.y, tint.z, 1.0f);
    glUniform4f(glGetUniformLocation(program, "material.specular"), 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform4f(glGetUniformLocation(program, "material.emission"), 0.0f, 0.0f, 0.0f, 1.0f);
    glUniform1f(glGetUniformLocation(program, "material.shininess"), 64.0f);

    glUniform1i(glGetUniformLocation(program, "uTargetMode"), targetMode);
    glUniform1f(glGetUniformLocation(program, "uTime"), timeSec);
    glUniform3f(glGetUniformLocation(program, "uTargetCenter"),
        targetCenter.x, targetCenter.y, targetCenter.z);
    glUniform1f(glGetUniformLocation(program, "uTargetRadius"), targetRadius);

    glUniform1i(glGetUniformLocation(program, "uEffect"), effect);
    glUniform1f(glGetUniformLocation(program, "uObjHeight"), objHeight);

    int lampCount = (int)lamps.size();
    if (lampCount > 8) lampCount = 8;
    glUniform1i(glGetUniformLocation(program, "uPointLightCount"), lampCount);
    for (int i = 0; i < lampCount; ++i) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "pointLights[%d].position", i);
        glUniform4f(glGetUniformLocation(program, buf),
            lamps[i].x, lamps[i].y, lamps[i].z, 1.0f);
        std::snprintf(buf, sizeof(buf), "pointLights[%d].ambient", i);
        glUniform4f(glGetUniformLocation(program, buf), 0.15f, 0.10f, 0.05f, 1.0f);
        std::snprintf(buf, sizeof(buf), "pointLights[%d].diffuse", i);
        glUniform4f(glGetUniformLocation(program, buf), 1.0f, 0.7f, 0.3f, 1.0f);
        std::snprintf(buf, sizeof(buf), "pointLights[%d].specular", i);
        glUniform4f(glGetUniformLocation(program, buf), 1.0f, 1.0f, 1.0f, 1.0f);
        std::snprintf(buf, sizeof(buf), "pointLights[%d].attenuation", i);
        glUniform3f(glGetUniformLocation(program, buf), 1.0f, 0.22f, 0.20f);
    }

    for (const SubMesh& sm : mesh.submeshes) {
        if (sm.count == 0) continue;

        // diffuse — unit 0
        glActiveTexture(GL_TEXTURE0);
        if (sm.texture != 0) glBindTexture(GL_TEXTURE_2D, sm.texture);
        else                 glBindTexture(GL_TEXTURE_2D, fallbackTexture);
        glUniform1i(glGetUniformLocation(program, "material.texture"), 0);

        // lightmap — unit 1
        glActiveTexture(GL_TEXTURE1);
        if (sm.lightmap != 0) glBindTexture(GL_TEXTURE_2D, sm.lightmap);
        else                  glBindTexture(GL_TEXTURE_2D, whiteTexture);
        glUniform1i(glGetUniformLocation(program, "uLightmap"), 1);

        glBindVertexArray(sm.VAO);
        glDrawArrays(GL_TRIANGLES, 0, sm.count);
        glBindVertexArray(0);
    }
}

void Scene::draw(int width, int height, float timeSec) {
    glUseProgram(program);

    const float DEG = 3.14159265f / 180.0f;

    Vec3 eye = { shipPos.x + 0.0f,
                    shipPos.y + 3.5f,
                    shipPos.z + 5.0f };
    Vec3 target = { shipPos.x, shipPos.y, shipPos.z };
    Vec3 up = { 0.0f, 1.0f, 0.0f };

    Mat4 view = mat4LookAt(eye, target, up);

    float aspect = (height > 0) ? (float)width / (float)height : 1.0f;
    Mat4 proj = mat4Perspective(45.0f * DEG, aspect, 0.1f, 300.0f);
    Mat4 viewProj = mat4Mul(proj, view);

    {
        float l = std::sqrt(lightDir.x * lightDir.x + lightDir.y * lightDir.y + lightDir.z * lightDir.z);
        if (l > 1e-8f) { lightDir.x /= l; lightDir.y /= l; lightDir.z /= l; }
    }

    const Vec3 tintField = Vec3(0.55f, 0.80f, 0.45f);
    const Vec3 tintTree = Vec3(0.30f, 0.65f, 0.30f);
    const Vec3 tintShip = Vec3(0.85f, 0.85f, 0.95f);
    const Vec3 tintTarget = Vec3(0.90f, 0.90f, 0.90f);
    const Vec3 tintDeco5 = Vec3(0.70f, 0.55f, 0.35f);
    const Vec3 tintDeco6 = Vec3(0.50f, 0.50f, 0.55f);
    const Vec3 tintLamp = Vec3(0.90f, 0.80f, 0.40f);
    const Vec3 tintDeco9 = Vec3(0.65f, 0.45f, 0.60f);

    // terrain
    {
        float s = baseScale[OBJ_FIELD];
        float lift = -meshMinY(meshes[OBJ_FIELD]) * s;
        Mat4 m = mat4Mul(mat4Translate(0.0f, lift, 0.0f), mat4Scale(s));
        drawMesh(meshes[OBJ_FIELD], m, viewProj, eye, tintField, 0, timeSec);
    }
    // ёлка
    {
        float s = baseScale[OBJ_TREE];
        float lift = -meshMinY(meshes[OBJ_TREE]) * s;
        float treeY = 0.0f;
        if (!terrainHeightAt(terrainWorld, 0.0f, 0.0f, treeY)) treeY = 0.0f;

        float height = meshHeightY(meshes[OBJ_TREE]) * s;
        Mat4 m = mat4Mul(mat4Translate(0.0f, treeY + lift, 0.0f), mat4Scale(s));
        drawMesh(meshes[OBJ_TREE], m, viewProj, eye, tintTree, 0, timeSec,
            Vec3(0, 0, 0), 1.0f, /*effect*/ 1, height);
    }
    // дирижабль
    {
        Mat4 m = mat4Mul(mat4Translate(shipPos.x, shipPos.y, shipPos.z),
            mat4Scale(baseScale[OBJ_SHIP]));
        drawMesh(meshes[OBJ_SHIP], m, viewProj, eye, tintShip, 0, timeSec,
            Vec3(0, 0, 0), 1.0f, /*effect*/ 2, 1.0f);
    }
    // цели obj4
    for (const auto& t : targets) {
        float lift = -meshMinY(meshes[OBJ_TARGET]) * t.scale;
        float halfH = 0.5f * meshes[OBJ_TARGET].extent * t.scale;
        Mat4 m = mat4Mul(mat4Translate(t.pos.x, t.pos.y + lift, t.pos.z),
            mat4Scale(t.scale));
        Vec3 center = { t.pos.x, t.pos.y + lift + halfH, t.pos.z };
        float radius = std::max(halfH, 0.05f);
        drawMesh(meshes[OBJ_TARGET], m, viewProj, eye, tintTarget, 1, timeSec,
            center, radius);
    }
    // декорации obj5 (с lightmap)
    for (const auto& d : decos5) {
        float lift = -meshMinY(meshes[OBJ_DECO5]) * d.scale;
        Mat4 m = mat4Mul(mat4Translate(d.pos.x, d.pos.y + lift, d.pos.z),
            mat4Scale(d.scale));
        drawMesh(meshes[OBJ_DECO5], m, viewProj, eye, tintDeco5, 0, timeSec);
    }
    // декорации obj6
    for (const auto& d : decos6) {
        float lift = -meshMinY(meshes[OBJ_DECO6]) * d.scale;
        Mat4 m = mat4Mul(mat4Translate(d.pos.x, d.pos.y + lift, d.pos.z),
            mat4Scale(d.scale));
        drawMesh(meshes[OBJ_DECO6], m, viewProj, eye, tintDeco6, 0, timeSec);
    }
    // декорации obj9
    for (const auto& d : decos9) {
        float lift = -meshMinY(meshes[OBJ_DECO9]) * d.scale;
        Mat4 m = mat4Mul(mat4Translate(d.pos.x, d.pos.y + lift, d.pos.z),
            mat4Scale(d.scale));
        drawMesh(meshes[OBJ_DECO9], m, viewProj, eye, tintDeco9, 0, timeSec);
    }
    // фонари obj7
    for (const auto& lp : lamps) {
        float s = baseScale[OBJ_LAMP];
        float lift = -meshMinY(meshes[OBJ_LAMP]) * s;
        float gy = 0.0f;
        if (!terrainHeightAt(terrainWorld, lp.x, lp.z, gy)) gy = 0.0f;
        Mat4 m = mat4Mul(mat4Translate(lp.x, gy + lift, lp.z), mat4Scale(s));
        drawMesh(meshes[OBJ_LAMP], m, viewProj, eye, tintLamp, 0, timeSec);
    }

    glUseProgram(0);
    checkOpenGLerror();
}

void Scene::release() {
    if (program) {
        glDeleteProgram(program);
        program = 0;
    }
    for (int i = 0; i < OBJ_COUNT; ++i)
        releaseMesh(meshes[i]);
    if (fallbackTexture) {
        glDeleteTextures(1, &fallbackTexture);
        fallbackTexture = 0;
    }
    if (whiteTexture) {
        glDeleteTextures(1, &whiteTexture);
        whiteTexture = 0;
    }
}