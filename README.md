# Implementarea și Paralelizarea Algoritmului de Ray Casting cu Distribuție Statică a Rândurilor folosind MPI_Gatherv

---

## Cuprins

1. [Descriere](#1-descriere)
2. [Arhitectura proiectului](#2-arhitectura-proiectului)
3. [Algoritmul Ray Casting](#3-algoritmul-ray-casting)
4. [Paralelizarea cu MPI](#4-paralelizarea-cu-mpi)
5. [Rezultat vizual](#5-rezultat-vizual)
6. [Rezultate benchmark](#6-rezultate-benchmark)
7. [Cerințe sistem](#7-cerințe-sistem)
8. [Rulare locală](#8-rulare-locală)

---

## 1. Descriere

Proiectul implementează un renderer de imagini bazat pe algoritmul **Ray Casting** (cu reflecții recursive — Whitted Ray Tracing), paralelizat folosind biblioteca **Open MPI**. Fiecare proces MPI randează exclusiv banda sa de rânduri din imagine, iar la final rezultatele sunt asamblate pe procesul rank 0 prin `MPI_Gatherv`.

Scopul principal este demonstrarea scalabilității computației distribuite pentru sarcini de randare grafică, comparând performanța variantei secvențiale față de cea paralelă cu număr variabil de procese MPI (`-np 1, 2, 4, 6`).

---

## 2. Arhitectura proiectului

```
raytracing-mpi/
├── Makefile
├── run_tests.sh                  # script principal de benchmark
│
├── data/
│   └── outputs/
│       ├── seq/output.ppm        # imagine generată secvențial
│       └── mpi/output.ppm        # imagine generată cu MPI
│
├── results/
│   ├── timings.csv               # timpii măsurați
│   └── plots/performance.png     # grafic comparativ
│
├── include/
│   ├── ray.h
│   ├── sphere.h
│   ├── scene.h
│   └── renderer.h
│
├── src/
│   ├── common/
│   │   ├── ray.c
│   │   ├── sphere.c
│   │   ├── scene.c
│   │   └── renderer.c            # render_scene() + render_rows()
│   ├── sequential/
│   │   └── main_seq.c
│   └── mpi/
│       └── main_mpi.c
│
└── scripts/
    ├── benchmark.py              # benchmarker Python standalone
    └── plot.py                   # generare grafice matplotlib
```

---

## 3. Algoritmul Ray Casting

Pentru fiecare pixel `(x, y)` al imaginii cu rezoluția **1920 × 1080**:

1. Se calculează coordonatele UV normalizate în spațiul camerei:
   ```
   u = (2 * (x + jitter) / width  - 1) * aspect_ratio
   v =  1 - 2 * (y + jitter) / height
   ```

2. Se emite o rază din originea camerei în direcția `(u, v, -1)` normalizată.

3. Raza este testată pentru intersecție cu toate obiectele scenei:
   - **Sfere** — formula analitică a intersecției rază–sferă
   - **Planul de bază (ground)** — cu pattern checkerboard procedural

4. La intersecție, se aplică modelul de iluminare **Blinn-Phong**:
   - Componentă ambientală
   - Componentă difuză (Lambert)
   - Componentă speculară
   - Umbre dure (`shadow ray` spre lumină)

5. Se lansează recursiv o rază reflectată (până la `MAX_DEPTH = 4`).

6. Procesul se repetă de **16 ori per pixel** cu jitter aleator (anti-aliasing MSAA), rezultatele fiind mediate.

7. Se aplică corecție gamma (gamma-2: `sqrt(color)`).

**Scena conține:** 3 sfere reflectante, un plan de bază cu tablă de șah, o sursă de lumină punctuală și un fundal gradient de cer.

---

## 4. Paralelizarea cu MPI

### Strategia de distribuție statică

Înainte de randare, fiecare rank MPI primește un interval fix de rânduri:

```
rank 0  →  rândurile [0,        rows_per_proc)
rank 1  →  rândurile [rows_per_proc, 2*rows_per_proc)
...
rank N-1 → rândurile [start, HEIGHT)   ← preia și restul
```

Calculul se face o singură dată la inițializare:

```c
int rows_per_proc = HEIGHT / size;
int start_row     = rank * rows_per_proc;
int end_row       = (rank == size - 1) ? HEIGHT : start_row + rows_per_proc;
```

### Randarea parțială — `render_rows()`

Funcția `render_rows()` primește `full_height = HEIGHT` pentru a calcula corect coordonatele UV globale, dar scrie rezultatele într-un buffer local de dimensiune `width × local_height × 3` bytes:

```c
// y = rând global → UV corect
float v = 1.0f - 2.0f * ((float)y + rand_float()) * inv_h;

// local_y = offset în buffer-ul local
int idx = (local_y * width + x) * 3;
```

Fiecare rank alocă doar **O(1/N)** din memoria totală a imaginii.

### Asamblarea cu MPI_Gatherv

```
Rank 0:  [band_0] ←─────────────────────────────────┐
Rank 1:  [band_1] ──────────────────────────────────►│ MPI_Gatherv
Rank 2:  [band_2] ──────────────────────────────────►│
Rank 3:  [band_3] ──────────────────────────────────►┘
                                               [full image → output.ppm]
```

`MPI_Gatherv` permite benzi de dimensiuni diferite (ultimul rank poate avea rânduri în plus), specificând `recvcounts[]` și `displs[]` individual per rank.

### Măsurarea timpului

```c
double start_time = MPI_Wtime();
render_rows(...);
double end_time   = MPI_Wtime();

// Raportăm cel mai lent rank (bottleneck real)
MPI_Reduce(&end_time, &max_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
```

---

## 5. Rezultat vizual

![Imagine randată](data/outputs/seq/output.png)

*Figura 1 — Scenă randată la rezoluția 1920×1080, 16 samples/pixel, MAX_DEPTH=4*

---

## 6. Rezultate benchmark

| Configurație     | Timp (s) | Speedup | Eficiență paralelă |
|------------------|----------|---------|--------------------|
| Secvențial       | 17.090   | 1.00x   | 100%               |
| MPI -np 1        | 18.347   | 0.93x   | 93%                |
| MPI -np 2        | 13.5923  | 1.23x   | 61%                |
| MPI -np 4        | 7.905    | 2.16x   | 54%                |
| MPI -np 6        | 5.634    | 3.03x   | 51%                |


![Grafic performanță](results/plots/performance.png)

*Figura 2 — Timp de randare, speedup și eficiență paralelă în funcție de numărul de procese MPI*

### Observații

- **Eficiența scade** cu creșterea `-np` din cauza overhead-ului `MPI_Gatherv` și a congestiei de memorie RAM pe aceeași mașină fizică.
- **MPI -np 1 ≈ 100% eficiență** prin definiție: un singur proces face toată munca, speedup = 1x.
- Rezultatele optime pe o mașină locală se obțin la `-np = nproc` (numărul real de core-uri fizice).
- Pentru scalabilitate reală, MPI este eficient pe **clustere HPC** cu noduri fizice separate.

---

## 7. Cerințe sistem

| Dependință       | Versiune minimă | Instalare (Ubuntu/Debian)                    |
|------------------|-----------------|----------------------------------------------|
| GCC              | 9+              | `sudo apt install gcc`                       |
| Open MPI         | 4.0+            | `sudo apt install openmpi-bin libopenmpi-dev`|
| Python 3         | 3.8+            | `sudo apt install python3`                   |
| matplotlib       | 3.0+            | `pip3 install matplotlib`                    |
| numpy            | 1.18+           | `pip3 install numpy`                         |
| make             | orice           | `sudo apt install make`                      |

---

## 8. Rulare locală

### Clonare și configurare

```bash
git clone https://github.com/VladUrsul/ray-tracing.git
cd raytracing-mpi
mkdir -p bin data/outputs/seq data/outputs/mpi results/plots
```

### Compilare

```bash
make
```

Produce două binare:
- `bin/seq` — varianta secvențială
- `bin/mpi` — varianta MPI

### Rulare separată

```bash
# Secvențial
./bin/seq
# → data/outputs/seq/output.ppm

# MPI cu 4 procese
mpirun -np 4 ./bin/mpi
# → data/outputs/mpi/output.ppm
```

### Benchmark complet (recomandat)

```bash
chmod +x run_tests.sh
./run_tests.sh
```

Scriptul execută automat:
1. `make` — compilare
2. Rulări secvențiale (3 repetări, se reține mediana)
3. Rulări MPI cu `-np 1, 2, 4, 6` (3 repetări fiecare)
4. Scriere `results/timings.csv`
5. Generare `results/plots/performance.png`
6. Afișare tabel sumar cu speedup în terminal

### Benchmark Python standalone (opțional)

```bash
# Rulare cu parametri personalizați
python3 scripts/benchmark.py --runs 5 --procs 1,2,4,8

# Doar secvențial
python3 scripts/benchmark.py --seq-only

# Doar MPI
python3 scripts/benchmark.py --mpi-only --procs 2,4
```

### Vizualizare imagine PPM

```bash
# cu eog (GNOME)
eog data/outputs/seq/output.ppm

# cu display (ImageMagick)
display data/outputs/seq/output.ppm

# conversie la PNG
convert data/outputs/seq/output.ppm data/outputs/seq/output.png
```

### Curățare

```bash
make clean
```

---

## Note tehnice

- Scena este definită procedural în `src/common/scene.c` — nu există fișiere `.cfg` de input.
- Imaginile sunt salvate în format **PPM (Portable Pixmap)**, format text simplu fără dependințe externe.
- Funcția `rand()` folosește un generator global per-proces; pentru reproductibilitate, seed-ul nu este fixat.
- Flag-ul `--oversubscribe` în `mpirun` permite rularea cu mai multe procese decât core-uri fizice disponibile (util pe VM-uri).