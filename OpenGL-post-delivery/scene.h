#pragma once
#include <GL/glew.h>
#include <vector>
#include "math3d.h"
#include "math_utils.h"
#include "objloader.h"

enum ObjId {
    OBJ_FIELD = 0,
    OBJ_TREE,
    OBJ_SHIP,
    OBJ_TARGET,
    OBJ_DECO5,
    OBJ_DECO6,
    OBJ_LAMP,
    OBJ_DECO9,
    OBJ_COUNT
};

struct Placed {
    Vec3 pos;
    float scale;
    float radius;
};

class Scene {
public:
    Scene();
    ~Scene();

    void init();
    void update(float dt);
    void draw(int width, int height, float timeSec);
    void release();

private:
    GLuint program = 0;
    GLuint fallbackTexture = 0;
    GLuint whiteTexture = 0;   // <-- добавлено

    Mesh meshes[OBJ_COUNT];
    float baseScale[OBJ_COUNT];

    Mesh terrainWorld;

    Vec3 lightDir;

    Vec3 shipPos;
    Vec3 shipVel;

    std::vector<Placed> targets;
    std::vector<Placed> decos5;
    std::vector<Placed> decos6;
    std::vector<Placed> decos9;
    std::vector<Vec3>   lamps;

    void initShader();
    void generateObjects();

    void drawMesh(const Mesh& mesh, const Mat4& model, const Mat4& viewProj,
        const Vec3& eye, const Vec3& tint,
        int targetMode, float timeSec,
        const Vec3& targetCenter = Vec3(0, 0, 0),
        float targetRadius = 1.0f,
        int effect = 0,
        float objHeight = 1.0f);

    void updateShip(float dt);

    float meshMinY(const Mesh& mesh) const;
    float obstacleTopAt(float x, float z) const;
};