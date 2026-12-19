#include "math_utils.h"
#include <cmath>

Mat4 mat4Identity() {
    Mat4 r{};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

Mat4 mat4Translate(float x, float y, float z) {
    Mat4 r = mat4Identity();
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

Mat4 mat4Scale(float s) {
    Mat4 r = mat4Identity();
    r.m[0] = s; r.m[5] = s; r.m[10] = s;
    return r;
}

Mat4 mat4Mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            r.m[col * 4 + row] = sum;
        }
    return r;
}

Mat4 mat4Perspective(float fovY, float aspect, float zNear, float zFar) {
    Mat4 r{};
    float f = 1.0f / std::tan(fovY * 0.5f);
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (zFar + zNear) / (zNear - zFar);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
    return r;
}

Mat4 mat4LookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    Vec3 f = { target.x - eye.x, target.y - eye.y, target.z - eye.z };
    float fl = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
    if (fl > 1e-8f) { f.x /= fl; f.y /= fl; f.z /= fl; }

    Vec3 s = { f.y * up.z - f.z * up.y,
               f.z * up.x - f.x * up.z,
               f.x * up.y - f.y * up.x };
    float sl = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
    if (sl > 1e-8f) { s.x /= sl; s.y /= sl; s.z /= sl; }

    Vec3 u = { s.y * f.z - s.z * f.y,
               s.z * f.x - s.x * f.z,
               s.x * f.y - s.y * f.x };

    Mat4 r = mat4Identity();
    r.m[0] = s.x; r.m[1] = u.x; r.m[2] = -f.x; r.m[3] = 0;
    r.m[4] = s.y; r.m[5] = u.y; r.m[6] = -f.y; r.m[7] = 0;
    r.m[8] = s.z; r.m[9] = u.z; r.m[10] = -f.z; r.m[11] = 0;
    r.m[12] = -(s.x * eye.x + s.y * eye.y + s.z * eye.z);
    r.m[13] = -(u.x * eye.x + u.y * eye.y + u.z * eye.z);
    r.m[14] = (f.x * eye.x + f.y * eye.y + f.z * eye.z);
    r.m[15] = 1.0f;
    return r;
}

Mat3 mat3FromMat4(const Mat4& a) {
    Mat3 r{};
    r.m[0] = a.m[0]; r.m[1] = a.m[1]; r.m[2] = a.m[2];
    r.m[3] = a.m[4]; r.m[4] = a.m[5]; r.m[5] = a.m[6];
    r.m[6] = a.m[8]; r.m[7] = a.m[9]; r.m[8] = a.m[10];
    return r;
}

Mat3 mat3InverseTranspose(const Mat3& a) {
    float a00 = a.m[0], a10 = a.m[1], a20 = a.m[2];
    float a01 = a.m[3], a11 = a.m[4], a21 = a.m[5];
    float a02 = a.m[6], a12 = a.m[7], a22 = a.m[8];

    float det = a00 * (a11 * a22 - a21 * a12)
        - a01 * (a10 * a22 - a20 * a12)
        + a02 * (a10 * a21 - a20 * a11);
    if (std::fabs(det) < 1e-8f) return a;
    float inv = 1.0f / det;

    float i00 = (a11 * a22 - a21 * a12) * inv;
    float i01 = (a02 * a21 - a01 * a22) * inv;
    float i02 = (a01 * a12 - a02 * a11) * inv;
    float i10 = (a20 * a12 - a10 * a22) * inv;
    float i11 = (a00 * a22 - a02 * a20) * inv;
    float i12 = (a02 * a10 - a00 * a12) * inv;
    float i20 = (a10 * a21 - a20 * a11) * inv;
    float i21 = (a01 * a20 - a00 * a21) * inv;
    float i22 = (a00 * a11 - a01 * a10) * inv;

    Mat3 r{};
    r.m[0] = i00; r.m[1] = i01; r.m[2] = i02;
    r.m[3] = i10; r.m[4] = i11; r.m[5] = i12;
    r.m[6] = i20; r.m[7] = i21; r.m[8] = i22;
    return r;
}

void makeRotY(float angleRad, float out[9]) {
    float c = std::cos(angleRad);
    float s = std::sin(angleRad);
    out[0] = c;   out[1] = 0.0f; out[2] = s;
    out[3] = 0.0f; out[4] = 1.0f; out[5] = 0.0f;
    out[6] = -s;   out[7] = 0.0f; out[8] = c;
}

Vec3 rotateYVec(const Vec3& v, float angleRad) {
    float c = std::cos(angleRad);
    float s = std::sin(angleRad);
    Vec3 r;
    r.x = c * v.x + s * v.z;
    r.y = v.y;
    r.z = -s * v.x + c * v.z;
    return r;
}