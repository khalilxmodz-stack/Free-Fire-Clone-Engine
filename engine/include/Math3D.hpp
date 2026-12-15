#pragma once
#include <algorithm>
#include <cmath>

namespace ff {
constexpr float kPi = 3.14159265358979323846f;
inline float Radians(float degrees) { return degrees * (kPi / 180.0f); }

struct Vec3 {
    float x{0}, y{0}, z{0};
    Vec3() = default;
    Vec3(float px, float py, float pz) : x(px), y(py), z(pz) {}
    Vec3 operator+(const Vec3& r) const { return {x+r.x, y+r.y, z+r.z}; }
    Vec3 operator-(const Vec3& r) const { return {x-r.x, y-r.y, z-r.z}; }
    Vec3 operator*(float s) const { return {x*s, y*s, z*s}; }
};

inline float Dot(const Vec3& a, const Vec3& b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline float Length(const Vec3& v) { return std::sqrt(Dot(v,v)); }
inline Vec3 Normalize(const Vec3& v) {
    const float n = Length(v);
    return n > 0.00001f ? v*(1.0f/n) : Vec3{};
}
inline float Clamp(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

struct Mat4 {
    float v[16]{};
    static Mat4 Identity() {
        Mat4 r;
        r.v[0]=r.v[5]=r.v[10]=r.v[15]=1.0f;
        return r;
    }
};
inline Mat4 Multiply(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int c=0;c<4;++c) for (int row=0;row<4;++row)
        for (int k=0;k<4;++k) r.v[c*4+row] += a.v[k*4+row]*b.v[c*4+k];
    return r;
}
inline Mat4 Translation(float x,float y,float z) {
    Mat4 r=Mat4::Identity(); r.v[12]=x; r.v[13]=y; r.v[14]=z; return r;
}
inline Mat4 Scaling(float x,float y,float z) {
    Mat4 r=Mat4::Identity(); r.v[0]=x; r.v[5]=y; r.v[10]=z; return r;
}
inline Mat4 RotationY(float a) {
    Mat4 r=Mat4::Identity(); const float c=std::cos(a), s=std::sin(a);
    r.v[0]=c; r.v[2]=-s; r.v[8]=s; r.v[10]=c; return r;
}
inline Mat4 Perspective(float fovY,float aspect,float nearZ,float farZ) {
    Mat4 r;
    const float f=1.0f/std::tan(fovY*0.5f);
    r.v[0]=f/std::max(aspect,0.001f); r.v[5]=f;
    r.v[10]=(farZ+nearZ)/(nearZ-farZ); r.v[11]=-1.0f;
    r.v[14]=(2.0f*farZ*nearZ)/(nearZ-farZ);
    return r;
}
inline Mat4 LookAt(const Vec3& eye,const Vec3& center,const Vec3& up) {
    const Vec3 f=Normalize(center-eye), s=Normalize(Cross(f,up)), u=Cross(s,f);
    Mat4 r=Mat4::Identity();
    r.v[0]=s.x; r.v[1]=u.x; r.v[2]=-f.x;
    r.v[4]=s.y; r.v[5]=u.y; r.v[6]=-f.y;
    r.v[8]=s.z; r.v[9]=u.z; r.v[10]=-f.z;
    r.v[12]=-Dot(s,eye); r.v[13]=-Dot(u,eye); r.v[14]=Dot(f,eye);
    return r;
}
} // namespace ff
