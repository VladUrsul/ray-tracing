#include <math.h>
#include <stdlib.h>
#include "renderer.h"

#define SAMPLES    16
#define MAX_DEPTH   4

/* Light position matches the commented-out light sphere in scene.c */
static Vec3 light_pos = {-20.0f, 10.0f, 5.0f};

static float rand_float(void) {
    return (float)rand() / (float)RAND_MAX;
}

/* ------------------------------------------------------------------ */
/* SHADOW                                                               */
/* ------------------------------------------------------------------ */
static int is_in_shadow(Vec3 point, Scene *scene, Vec3 lpos) {
    Vec3 dir  = vec_sub(lpos, point);
    float dist = sqrtf(vec_dot(dir, dir));
    dir = vec_normalize(dir);

    Ray shadow_ray = {vec_add(point, vec_scale(dir, 0.002f)), dir};

    for (int i = 0; i < scene->sphere_count; i++) {
        if (scene->spheres[i].is_light) continue;
        float t;
        if (intersect_sphere(shadow_ray, scene->spheres[i], &t))
            if (t > 0.001f && t < dist)
                return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* SHADE  — shared by sphere hits and ground hits                       */
/* ------------------------------------------------------------------ */
static Vec3 shade(Vec3 hit_point, Vec3 normal, Vec3 ray_dir,
                  Vec3 base_color, Scene *scene, int depth);

/* ------------------------------------------------------------------ */
/* TRACE                                                                */
/* ------------------------------------------------------------------ */
static Vec3 trace_ray(Ray ray, Scene *scene, int depth) {
    if (depth <= 0)
        return (Vec3){0.0f, 0.0f, 0.0f};

    float closest_t = 1e9f;
    int   hit_index = -1;
    int   hit_ground = 0;

    /* --- test spheres --- */
    for (int i = 0; i < scene->sphere_count; i++) {
        float t;
        if (intersect_sphere(ray, scene->spheres[i], &t) && t < closest_t) {
            closest_t = t;
            hit_index = i;
            hit_ground = 0;
        }
    }

    /* --- test ground plane --- */
    if (scene->has_ground) {
        float t;
        if (intersect_plane(ray, scene->ground, &t) && t < closest_t) {
            closest_t = t;
            hit_ground = 1;
        }
    }

    /* --- miss: sky gradient --- */
    if (hit_index == -1 && !hit_ground) {
        float blend = 0.5f * (vec_normalize(ray.direction).y + 1.0f);
        Vec3 sky_top    = {0.3f, 0.5f, 0.9f};
        Vec3 sky_bottom = {0.8f, 0.85f, 1.0f};
        return vec_add(vec_scale(sky_bottom, blend),
                       vec_scale(sky_top,    1.0f - blend));
    }

    Vec3 hit_point = vec_add(ray.origin, vec_scale(ray.direction, closest_t));

    /* --- ground plane hit --- */
    if (hit_ground) {
        Vec3 normal = scene->ground.normal;
        /* checkerboard pattern */
        int cx = (int)floorf(hit_point.x);
        int cz = (int)floorf(hit_point.z);
        float checker = ((cx + cz) & 1) ? 0.8f : 0.3f;
        Vec3 base = {checker, checker, checker};
        return shade(hit_point, normal, ray.direction, base, scene, depth);
    }

    /* --- sphere hit --- */
    Sphere s = scene->spheres[hit_index];

    /* BUG FIX: was [s.center](http://s.center) — markdown link artifact */
    Vec3 normal = vec_normalize(vec_sub(hit_point, s.center));

    /* BUG FIX: was [s.is_light](http://s.is) — markdown link artifact */
    if (s.is_light)
        return (Vec3){6.0f, 6.0f, 6.0f};

    Vec3 base = {0.85f, 0.25f, 0.2f};   /* red-ish spheres */
    return shade(hit_point, normal, ray.direction, base, scene, depth);
}

static Vec3 shade(Vec3 hit_point, Vec3 normal, Vec3 ray_dir,
                  Vec3 base_color, Scene *scene, int depth)
{
    /* --- diffuse --- */
    Vec3 to_light = vec_normalize(vec_sub(light_pos, hit_point));
    float diff    = fmaxf(0.0f, vec_dot(normal, to_light));
    float shadow  = is_in_shadow(hit_point, scene, light_pos) ? 0.0f : 1.0f;
    diff *= shadow;

    /* --- specular (Blinn-Phong) ---
     *
     * BUG FIX (original code):
     *   reflect_dir = to_light - 2*(to_light·normal)*normal   ← reflects TO_LIGHT
     *   then compared reflect_dir with -ray_dir
     *   This is geometrically wrong and produces no visible highlight.
     *
     * CORRECT: reflect the incoming ray direction about the normal,
     *   then measure alignment with the direction back to the viewer.
     *
     *   R = ray_dir - 2*(ray_dir·normal)*normal
     *   spec = max(dot(R, -ray_dir), 0)^32
     *
     * (Using half-vector Blinn-Phong is more efficient, but kept Phong
     *  to stay close to the original intent.)
     */
    Vec3 view_dir   = vec_scale(ray_dir, -1.0f);
    Vec3 reflect    = vec_sub(ray_dir,
                              vec_scale(normal, 2.0f * vec_dot(ray_dir, normal)));
    reflect         = vec_normalize(reflect);
    float spec      = powf(fmaxf(0.0f, vec_dot(reflect, view_dir)), 32.0f);
    spec           *= shadow;

    /* --- ambient --- */
    Vec3 ambient  = {0.05f, 0.05f, 0.05f};
    Vec3 diffuse  = vec_scale(base_color, diff);
    Vec3 specular = {spec * 0.6f, spec * 0.6f, spec * 0.6f};

    Vec3 local = vec_add(ambient, vec_add(diffuse, specular));

    /* --- reflection --- */
    Ray reflected_ray = {
        vec_add(hit_point, vec_scale(normal, 0.002f)),
        reflect
    };
    Vec3 reflected_color = trace_ray(reflected_ray, scene, depth - 1);

    return vec_add(vec_scale(local, 0.75f),
                   vec_scale(reflected_color, 0.25f));
}

/* ------------------------------------------------------------------ */
/* RENDER ROWS  (used by MPI to render a band of scanlines)            */
/* ------------------------------------------------------------------ */
void render_rows(unsigned char *buf,
                 int width, int full_height,
                 int start_row, int end_row,
                 Scene *scene)
{
    float inv_w  = 1.0f / (float)width;
    float inv_h  = 1.0f / (float)full_height;  /* full_height keeps UVs correct */
    float aspect = (float)width * inv_h;

    for (int y = start_row; y < end_row; y++) {
        int local_y = y - start_row;            /* offset into buf */
        for (int x = 0; x < width; x++) {
            Vec3 color = {0.0f, 0.0f, 0.0f};

            for (int s = 0; s < SAMPLES; s++) {
                float u =  (2.0f * ((float)x + rand_float()) * inv_w  - 1.0f) * aspect;
                float v =  1.0f - 2.0f * ((float)y + rand_float()) * inv_h;

                Ray ray = {
                    .origin    = {0.0f, 0.0f, 0.0f},
                    .direction = vec_normalize((Vec3){u, v, -1.0f})
                };
                color = vec_add(color, trace_ray(ray, scene, MAX_DEPTH));
            }

            color = vec_scale(color, 1.0f / (float)SAMPLES);

            color.x = sqrtf(fminf(fmaxf(color.x, 0.0f), 1.0f));
            color.y = sqrtf(fminf(fmaxf(color.y, 0.0f), 1.0f));
            color.z = sqrtf(fminf(fmaxf(color.z, 0.0f), 1.0f));

            int idx      = (local_y * width + x) * 3;
            buf[idx]     = (unsigned char)(color.x * 255.0f);
            buf[idx + 1] = (unsigned char)(color.y * 255.0f);
            buf[idx + 2] = (unsigned char)(color.z * 255.0f);
        }
    }
}

/* ------------------------------------------------------------------ */
/* RENDER SCENE  (sequential entry point)                              */
/* ------------------------------------------------------------------ */
void render_scene(unsigned char *image, int width, int height, Scene *scene)
{
    float inv_w = 1.0f / (float)width;
    float inv_h = 1.0f / (float)height;
    float aspect = (float)width * inv_h;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            Vec3 color = {0.0f, 0.0f, 0.0f};

            for (int s = 0; s < SAMPLES; s++) {
                float u =  (2.0f * ((float)x + rand_float()) * inv_w  - 1.0f) * aspect;

                /* BUG FIX: PPM row 0 is the TOP of the image.
                 * Original code had v increasing downward (same direction as y),
                 * which flips the image vertically.
                 * Fix: invert v so that y=0 → v=+1 (top) and y=height-1 → v=-1 (bottom).
                 */
                float v =  1.0f - 2.0f * ((float)y + rand_float()) * inv_h;

                Ray ray = {
                    .origin    = {0.0f, 0.0f, 0.0f},
                    .direction = vec_normalize((Vec3){u, v, -1.0f})
                };
                color = vec_add(color, trace_ray(ray, scene, MAX_DEPTH));
            }

            color = vec_scale(color, 1.0f / (float)SAMPLES);

            /* simple gamma-2 correction */
            color.x = sqrtf(fminf(fmaxf(color.x, 0.0f), 1.0f));
            color.y = sqrtf(fminf(fmaxf(color.y, 0.0f), 1.0f));
            color.z = sqrtf(fminf(fmaxf(color.z, 0.0f), 1.0f));

            int idx        = (y * width + x) * 3;
            image[idx]     = (unsigned char)(color.x * 255.0f);
            image[idx + 1] = (unsigned char)(color.y * 255.0f);
            image[idx + 2] = (unsigned char)(color.z * 255.0f);
        }
    }
}