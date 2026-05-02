#include <math.h>
#include "sphere.h"

int intersect_sphere(Ray ray, Sphere sphere, float *t) {
    Vec3 oc = vec_sub(ray.origin, sphere.center);
    float a = vec_dot(ray.direction, ray.direction);
    float b = 2.0f * vec_dot(oc, ray.direction);
    float c = vec_dot(oc, oc) - sphere.radius * sphere.radius;
    float discriminant = b * b - 4 * a * c;
    if (discriminant < 0)
        return 0;
    float t0 = (-b - sqrtf(discriminant)) / (2.0f * a);
    float t1 = (-b + sqrtf(discriminant)) / (2.0f * a);
    *t = (t0 > 0.001f) ? t0 : t1;
    return (*t > 0.001f);
}