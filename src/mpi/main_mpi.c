#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>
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

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    Scene scene;
    init_scene(&scene);

    /* Divide rows as evenly as possible; last rank absorbs the remainder */
    int rows_per_proc = HEIGHT / size;
    int start_row     = rank * rows_per_proc;
    int end_row       = (rank == size - 1) ? HEIGHT : start_row + rows_per_proc;
    int local_height  = end_row - start_row;

    /* Each rank allocates only its band — O(1/N) memory per rank */
    unsigned char *local_image = malloc((size_t)WIDTH * local_height * 3);
    if (!local_image) {
        fprintf(stderr, "rank %d: malloc failed\n", rank);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    double start_time = MPI_Wtime();

    /*
     * Each rank renders ONLY its assigned rows.
     * render_rows() receives full_height=HEIGHT so UV v-coordinates
     * are computed as y/HEIGHT, preserving correct aspect ratio and
     * perspective across all ranks — no visual seams at band boundaries.
     */
    render_rows(local_image, WIDTH, HEIGHT, start_row, end_row, &scene);

    double end_time = MPI_Wtime();

    /* --- Gatherv: assemble bands on rank 0 in order --- */
    unsigned char *final_image = NULL;
    int *recvcounts = NULL;
    int *displs     = NULL;

    if (rank == 0) {
        final_image = malloc((size_t)WIDTH * HEIGHT * 3);
        recvcounts  = malloc(size * sizeof(int));
        displs      = malloc(size * sizeof(int));

        int offset = 0;
        for (int i = 0; i < size; i++) {
            int rows      = (i == size - 1) ? HEIGHT - i * rows_per_proc
                                            : rows_per_proc;
            recvcounts[i] = rows * WIDTH * 3;
            displs[i]     = offset;
            offset       += recvcounts[i];
        }
    }

    MPI_Gatherv(
        local_image,          /* send: this rank's band only            */
        local_height * WIDTH * 3,
        MPI_UNSIGNED_CHAR,
        final_image,          /* recv: full image, rank 0 only          */
        recvcounts,
        displs,
        MPI_UNSIGNED_CHAR,
        0,
        MPI_COMM_WORLD
    );

    if (rank == 0) {
        /* Report the slowest rank's time (true wall-clock bottleneck) */
        double max_time;
        MPI_Reduce(&end_time, &max_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
        printf("MPI render time: %f seconds (%d ranks)\n",
               max_time - start_time, size);
        save_ppm("data/outputs/mpi/output.ppm", final_image);
        free(final_image);
        free(recvcounts);
        free(displs);
    } else {
        double max_time;
        MPI_Reduce(&end_time, &max_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    }

    free(local_image);
    MPI_Finalize();
    return 0;
}