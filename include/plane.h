#ifndef PLANE_H
#define PLANE_H

#include "ray.h"

typedef struct {
    Vec3 point;
    Vec3 normal;
} Plane;

int intersect_plane(Ray ray, Plane plane, float *t);

#endif