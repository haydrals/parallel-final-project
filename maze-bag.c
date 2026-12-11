#define _DEFAULT_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#include <unistd.h>
#endif

#define WALL '#'
#define PATH ' '
#define MAX_COUNT 10000000
#define MAX_DIM 20000

static const int DX[4] = {0, 1, 0, -1};
static const int DY[4] = {-1, 0, 1, 0};

typedef struct
{
    uint64_t s;
} Rng;

static uint64_t splitmix64(uint64_t *x)
{
    uint64_t z = (*x += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static void rng_seed(Rng *r, uint64_t seed, uint64_t stream)
{
    uint64_t x = seed ^ (stream * 0xD1B54A32D192ED03ULL);
    r->s = splitmix64(&x);
}

static uint32_t rng_next(Rng *r)
{
    return (uint32_t)(splitmix64(&r->s) >> 32);
}

static int rng_below(Rng *r, int n)
{
    return (int)(((uint64_t)rng_next(r) * (uint64_t)n) >> 32);
}

static uint64_t random_seed(void)
{
    uint64_t s = 0;
#ifndef _WIN32
    FILE *f = fopen("/dev/urandom", "rb");
    if (f)
    {
        size_t got = fread(&s, sizeof s, 1, f);
        fclose(f);
        if (got == 1)
            return s;
    }
#endif
    return (uint64_t)time(NULL) * 6364136223846793005ULL ^ (uint64_t)clock() ^ (uint64_t)(uintptr_t)&s;
}

typedef struct
{
    int w, h;
    int gw, gh;
    char *grid;
    char *visited;
    uint64_t seed;
} Maze;

typedef struct
{
    Maze *m;
    int band;
    int y0, y1;
} Job;

typedef struct
{
    int x, y;
} Cell;

static void *carve_band(void *arg)
{
    Job *job = arg;
    Maze *m = job->m;
    int w = m->w, gw = m->gw;
    int y0 = job->y0, y1 = job->y1;
    int bh = y1 - y0;

    Rng rng;
    rng_seed(&rng, m->seed, (uint64_t)job->band + 1);

    Cell *stack = malloc(sizeof(Cell) * (size_t)w * bh);
    if (!stack)
    {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
    int sp = 0;

    Cell cur = {rng_below(&rng, w), y0 + rng_below(&rng, bh)};
    m->visited[cur.y * w + cur.x] = 1;
    m->grid[(2 * cur.y + 1) * gw + (2 * cur.x + 1)] = PATH;
    stack[sp++] = cur;

    while (sp > 0)
    {
        cur = stack[sp - 1];

        int order[4] = {0, 1, 2, 3};
        for (int i = 3; i > 0; i--)
        {
            int j = rng_below(&rng, i + 1);
            int t = order[i];
            order[i] = order[j];
            order[j] = t;
        }

        int moved = 0;
        for (int i = 0; i < 4; i++)
        {
            int d = order[i];
            int nx = cur.x + DX[d], ny = cur.y + DY[d];

            if (nx < 0 || nx >= w || ny < y0 || ny >= y1)
                continue;
            if (m->visited[ny * w + nx])
                continue;

            m->grid[(2 * cur.y + 1 + DY[d]) * gw + (2 * cur.x + 1 + DX[d])] = PATH;
            m->grid[(2 * ny + 1) * gw + (2 * nx + 1)] = PATH;
            m->visited[ny * w + nx] = 1;
            stack[sp++] = (Cell){nx, ny};
            moved = 1;
            break;
        }
        if (!moved)
            sp--;
    }

    free(stack);
    return NULL;
}
static int generate_maze(Maze *m, Job *jobs, pthread_t *tid, int threads)
{
    memset(m->grid, WALL, (size_t)m->gw * m->gh);
    memset(m->visited, 0, (size_t)m->w * m->h);

    for (int b = 0; b < threads; b++)
    {
        jobs[b] = (Job){m, b, (int)((long)m->h * b / threads),
                        (int)((long)m->h * (b + 1) / threads)};
        if (pthread_create(&tid[b], NULL, carve_band, &jobs[b]) != 0)
            return -1;
    }
    for (int b = 0; b < threads; b++)
        pthread_join(tid[b], NULL);
    Rng stitch;
    rng_seed(&stitch, m->seed, 0);
    for (int b = 1; b < threads; b++) {
        int x = rng_below(&stitch, m->w);
        m->grid[(2 * jobs[b].y0) * m->gw + (2 * x + 1)] = PATH;
    }

    /* Entrance (top-left) and exit (bottom-right). */
    m->grid[1 * m->gw + 0] = PATH;
    m->grid[(m->gh - 2) * m->gw + (m->gw - 1)] = PATH;
    return 0;
}

static double now(void)
{
#ifdef _WIN32
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec * 1e-6;
#endif
}

static int cpu_count(void)
{
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return (int)si.dwNumberOfProcessors;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int)n : 1;
#endif
}

/* Ranges used when an argument is "-" (kept small so output stays readable). */
#define RAND_COUNT_MIN 1
#define RAND_COUNT_MAX 10
#define RAND_DIM_MIN 5
#define RAND_DIM_MAX 50

/* Parse an integer argument, or pick a random one in [lo, hi] if it is "-". */
static int arg_int(const char *arg, Rng *r, int lo, int hi)
{
    if (strcmp(arg, "-") == 0)
        return lo + rng_below(r, hi - lo + 1);
    return atoi(arg);
}

int main(int argc, char **argv)
{
    int count = 5, w = 20, h = 10;
    uint64_t seed = random_seed();
    int threads = cpu_count();

    /* Any argument given as "-" is picked at random. These picks use their own
       random seed, separate from the maze seed, so a fixed maze seed still works
       alongside random sizes. */
    Rng arg_rng;
    rng_seed(&arg_rng, random_seed(), 0x5EED);

    /* A width or height given as "-" is picked fresh for every maze in the bag,
       so each maze can have a different size. */
    int rand_w = argc > 2 && strcmp(argv[2], "-") == 0;
    int rand_h = argc > 3 && strcmp(argv[3], "-") == 0;

    if (argc > 1) count = arg_int(argv[1], &arg_rng, RAND_COUNT_MIN, RAND_COUNT_MAX);
    if (argc > 2 && !rand_w) w = atoi(argv[2]);
    if (argc > 3 && !rand_h) h = atoi(argv[3]);
    if (argc > 4 && strcmp(argv[4], "-") != 0) seed = strtoull(argv[4], NULL, 10);
    if (argc > 5) threads = arg_int(argv[5], &arg_rng, 1, cpu_count());

    if (count < 1 || count > MAX_COUNT || w < 2 || h < 2 ||
        w > MAX_DIM || h > MAX_DIM || threads < 1) {
        fprintf(stderr,
                "Usage: %s [count 1-%d|-] [width 2-%d|-] [height 2-%d|-] [seed|-] [threads>=1|-]\n",
                argv[0], MAX_COUNT, MAX_DIM, MAX_DIM);
        return 1;
    }
    if (!rand_h && threads > h) threads = h;

    char w_desc[32], h_desc[32];
    if (rand_w) snprintf(w_desc, sizeof w_desc, "random %d-%d", RAND_DIM_MIN, RAND_DIM_MAX);
    else snprintf(w_desc, sizeof w_desc, "%d", w);
    if (rand_h) snprintf(h_desc, sizeof h_desc, "random %d-%d", RAND_DIM_MIN, RAND_DIM_MAX);
    else snprintf(h_desc, sizeof h_desc, "%d", h);

    pthread_t *tid = malloc(sizeof(pthread_t) * (size_t)threads);
    Job *jobs = malloc(sizeof(Job) * (size_t)threads);
    if (!tid || !jobs) {
        fprintf(stderr, "Out of memory\n");
        return 1;
    }

    printf("Bag of %d maze%s, width %s, height %s, master seed %llu, up to %d thread%s\n",
           count, count == 1 ? "" : "s", w_desc, h_desc, (unsigned long long)seed,
           threads, threads == 1 ? "" : "s");

    double gen_time = 0.0;
    uint64_t seed_state = seed;

    for (int i = 0; i < count; i++) {
        /* Pick this maze's size. Fixed sizes stay the same for every maze. */
        Maze m;
        m.w = rand_w ? RAND_DIM_MIN + rng_below(&arg_rng, RAND_DIM_MAX - RAND_DIM_MIN + 1) : w;
        m.h = rand_h ? RAND_DIM_MIN + rng_below(&arg_rng, RAND_DIM_MAX - RAND_DIM_MIN + 1) : h;
        m.gw = 2 * m.w + 1;
        m.gh = 2 * m.h + 1;
        m.grid = malloc((size_t)m.gw * m.gh);
        m.visited = malloc((size_t)m.w * m.h);
        char *row = malloc((size_t)m.gw * 2 + 1);
        if (!m.grid || !m.visited || !row) {
            fprintf(stderr, "Out of memory\n");
            return 1;
        }

        int maze_threads = threads > m.h ? m.h : threads;
        m.seed = splitmix64(&seed_state);

        double t0 = now();
        if (generate_maze(&m, jobs, tid, maze_threads) != 0) {
            fprintf(stderr, "pthread_create failed\n");
            return 1;
        }
        gen_time += now() - t0;

        printf("\nMaze %d/%d (%dx%d cells)\n", i + 1, count, m.w, m.h);
        for (int y = 0; y < m.gh; y++) {
            char *p = row;
            for (int x = 0; x < m.gw; x++) {
                char c = m.grid[y * m.gw + x];
                *p++ = c; *p++ = c;
            }
            *p++ = '\n';
            fwrite(row, 1, (size_t)(p - row), stdout);
        }

        free(row);
        free(m.grid);
        free(m.visited);
    }

    fprintf(stderr, "generated %d maze%s on up to %d thread%s in %.3f ms (generation only)\n",
            count, count == 1 ? "" : "s", threads, threads == 1 ? "" : "s",
            gen_time * 1e3);

    free(tid);
    free(jobs);
    return 0;
}
