#ifndef SPHERE_H
#define SPHERE_H

#include "ray.h"

typedef struct {
    Vec3 center;
    float radius;
    int is_light;
} Sphere;

int intersect_sphere(Ray ray, Sphere sphere, float *t);

#endif