#include <stdio.h>
#include <pthread.h>
#include <stdint.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define _POSIX_C_SOURCE 200809L
#define WALL '#'
#define PATH ' '
#define MAX_DIM 200000

static const int dx[] = {0, 1, 0, -1};
static const int dy[] = {-1, 0, 1, 0};

typedef struct { uint64_t s; } Rng;

static uint64_t splitmix64(uint64_t *x) {
    uint64_t z = (*x += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static void rng_seed(Rng *r, uint64_t seed, uint64_t stream) {
    uint64_t x = seed ^ (stream * 0xD1B54A32D192ED03ULL);
    r->s = splitmix64(&x);
}

static uint32_t rng_next(Rng *r) {
    return (uint32_t)(splitmix64(&r->s) >> 32);
}

static int rng_below(Rng *r, int n) {
    return (int)(((uint64_t)rng_next(r) * (uint64_t)n) >> 32);
}

typedef struct {
    int w, h;
    int gw, gh;
    char *grid;
    char *visited;
    uint64_t seed;
} Maze;

typedef struct {
    Maze *m;
    int band;
    int y0, y1;
} Job;

typedef struct {
    int x;
    int y;
} Cell;



static void *carve_band(void *arg) {
    Job *job = arg;
    Maze *m = job->m;
    int w = m->w, gw = m->gw;
    int y0 = job->y0, y1 = job->y1;
    int bh = y1 - y0;

    Rng rng;
    rng_seed(&rng, m->seed, (uint64_t) job->band + 1);

    Cell *stack = malloc(sizeof(Cell) * (size_t)w * bh);
    int sp = 0;

    Cell cur = {rng_below(&rng, w), y0 + rng_below(&rng, bh)};
    m->visited[cur.y * w + cur.x] = 1;
    m->grid[(2 * cur.y + 1) * gw + (2 * cur.x + 1)] = PATH;
    stack[sp++] = cur;

    while (sp > 0) {
        cur = stack[sp - 1];

        int order[4] = {0,1,2,3};
        for (int i = 3; i > 0; i--) {
            int j = rng_below(&rng, i + 1);
            int t = order[i]; order[i] = order[j]; order[j] = t;
        }
        int moved = 0;
        for (int i = 0; i < 4; i++) {
            int d = order[i];
            int nx = cur.x + dx[d], ny = cur.y + dy[d];

            if (nx < 0 || nx >= w || ny < y0 || ny >= y1) continue;
            if (m->visited[ny * w + nx]) continue;

            m->grid[(2 * cur.y + 1 + dy[d]) * gw + (2 * cur.x + 1 + dx[d])] = PATH;
            m->grid[(2 * ny + 1) * gw + (2 * nx + 1)] = PATH;
            m->visited[ny * w + nx] = 1;
            stack[sp++] = (Cell){ nx, ny };
            moved = 1;
            break;

        }
        if(!moved) sp--;
    }
    free(stack);
    return NULL;
}

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv) {
    int w = 20, h = 10;
    unsigned seed = (unsigned)time(NULL);

    if (argc > 1) w = atoi(argv[1]);
    if (argc > 2) h = atoi(argv[2]);
    if (argc > 3) seed = (unsigned)strtoul(argv[3], NULL, 10);

    if (w < 2 || h < 2 || w > MAX_DIM || h > MAX_DIM) {
        fprintf(stderr, "Invalid maze dimensions\n");
        return 1;
    }
    
    srand(seed);

    int gw = 2 * w + 1, gh = 2 * h + 1;
    char *grid = malloc((size_t)gw * gh);
    char *visited = calloc((size_t)gw * gh, 1);
    Cell *stack = malloc(sizeof(Cell) * (size_t)w * h);
    if (!grid || !visited || !stack) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    memset(grid, WALL, (size_t)gw * gh);

    Maze maze = {w, h, gw, gh, grid, visited, seed};
    Job job = {&maze, 0, 0, h};
    carve_band(&job);

    for (int y = 0; y < gh; y++) {
        for (int x = 0; x < gw; x++) {
            putchar(grid[y * gw + x]);
        }
        putchar('\n');
    }
}


