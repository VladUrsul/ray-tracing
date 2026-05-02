#ifndef SCENE_H
#define SCENE_H

#include "sphere.h"
#include "plane.h"

#define MAX_SPHERES 10

typedef struct {
    Sphere spheres[MAX_SPHERES];
    int sphere_count;

    Plane ground;
    int has_ground;
} Scene;

void init_scene(Scene *scene);

#endif