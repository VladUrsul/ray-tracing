MPICC  = mpicc
CC     = gcc
CFLAGS = -O2 -Iinclude
LIBS   = -lm

SRC_COMMON = src/common/ray.c \
             src/common/sphere.c \
             src/common/plane.c \
             src/common/scene.c \
             src/common/renderer.c

all: seq mpi

seq:
	$(CC) $(CFLAGS) $(SRC_COMMON) src/sequential/main_seq.c -o bin/seq $(LIBS)

mpi:
	$(MPICC) $(CFLAGS) $(SRC_COMMON) src/mpi/main_mpi.c -o bin/mpi $(LIBS)

clean:
	rm -f bin/seq bin/mpi