#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "renderer.h"
#include "scene.h"

#define WIDTH  1920
#define HEIGHT 1080

static void save_ppm(const char *filename, unsigned char *image) {
    FILE *f = fopen(filename, "w");
    if (!f) { perror(filename); return; }
    fprintf(f, "P3\n%d %d\n255\n", WIDTH, HEIGHT);
    for (int i = 0; i < WIDTH * HEIGHT * 3; i++)
        fprintf(f, "%d ", image[i]);
    fclose(f);
}

int main(void) {
    unsigned char *image = malloc(WIDTH * HEIGHT * 3);

    Scene scene;
    init_scene(&scene);

    clock_t start = clock();
    render_scene(image, WIDTH, HEIGHT, &scene);
    clock_t end   = clock();

    double time_spent = (double)(end - start) / CLOCKS_PER_SEC;
    printf("Sequential render time: %f seconds\n", time_spent);

    save_ppm("data/outputs/seq/output.ppm", image);
    free(image);
    return 0;
}