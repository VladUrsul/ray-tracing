#ifndef RAY_H
#define RAY_H

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    Vec3 origin;
    Vec3 direction;
} Ray;

// vector utils
Vec3 vec_add(Vec3 a, Vec3 b);
Vec3 vec_sub(Vec3 a, Vec3 b);
Vec3 vec_scale(Vec3 v, float s);
float vec_dot(Vec3 a, Vec3 b);
Vec3 vec_normalize(Vec3 v);

#endif