#include <math.h>
#include "plane.h"

int intersect_plane(Ray ray, Plane plane, float *t) {
    float denom = vec_dot(plane.normal, ray.direction);

    if (fabs(denom) < 1e-6)
        return 0;

    Vec3 p0l0 = vec_sub(plane.point, ray.origin);

    *t = vec_dot(p0l0, plane.normal) / denom;

    return (*t > 0.001f);
}