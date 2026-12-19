#pragma once
#include "math3d.h"

struct Mat4 { float m[16]; };
struct Mat3 { float m[9]; };

Mat4 mat4Identity();
Mat4 mat4Translate(float x, float y, float z);
Mat4 mat4Scale(float s);
Mat4 mat4Mul(const Mat4& a, const Mat4& b);

Mat4 mat4Perspective(float fovY, float aspect, float zNear, float zFar);
Mat4 mat4LookAt(const Vec3& eye, const Vec3& target, const Vec3& up);

Mat3 mat3FromMat4(const Mat4& a);
Mat3 mat3InverseTranspose(const Mat3& a);

// Поворот вокруг Y
void makeRotY(float angleRad, float out[9]);
Vec3 rotateYVec(const Vec3& v, float angleRad);