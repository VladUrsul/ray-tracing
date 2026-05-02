#include <math.h>
#include "ray.h"

Vec3 vec_add(Vec3 a, Vec3 b) {
    return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 vec_sub(Vec3 a, Vec3 b) {
    return (Vec3){a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 vec_scale(Vec3 v, float s) {
    return (Vec3){v.x * s, v.y * s, v.z * s};
}

float vec_dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 vec_normalize(Vec3 v) {
    float len = sqrtf(vec_dot(v, v));
    if (len < 1e-8f) return (Vec3){0, 0, 0};
    return vec_scale(v, 1.0f / len);
}