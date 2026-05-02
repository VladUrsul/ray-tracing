#include "scene.h"

void init_scene(Scene *scene) {
    scene->has_ground = 1;
    scene->ground = (Plane){
        .point  = {0.0f, -1.5f, 0.0f},
        .normal = {0.0f,  1.0f, 0.0f}
    };

    scene->sphere_count = 3;

    /* BUG FIX: was starting at index 1, leaving spheres[0] uninitialised */
    scene->spheres[0] = (Sphere){{ 3.0f, 0.0f, -10.0f}, 1.0f, 0};
    scene->spheres[1] = (Sphere){{ 0.0f, 0.0f, -8.0f},  1.0f, 0};
    scene->spheres[2] = (Sphere){{-3.0f, 0.0f, -12.0f}, 1.0f, 0};

    // Uncomment to add an area light sphere:
    scene->sphere_count = 4;
    scene->spheres[3] = (Sphere){{-20.0f, -10.0f, 5.0f}, 1.3f, 1};
}