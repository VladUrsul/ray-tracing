#ifndef RENDERER_H
#define RENDERER_H

#include "scene.h"

void render_scene(unsigned char *image, int width, int height, Scene *scene);
void render_rows(unsigned char *image, int width, int full_height, int start_row, int end_row, Scene *scene);

#endif