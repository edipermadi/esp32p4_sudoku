/**
 * @file saver_cloth_core.c
 * @ingroup saver_cloth_core
 * @brief A sudoku grid as cloth blowing in the wind, for the screen saver, without LVGL (drawn by
 *        ui_saver_cloth.c).
 *
 * Verlet: p' = p + (p - p_old) CLOTH_DAMP + a h^2. A spring between p and q of rest length L is put back by
 * moving both along d = q - p; Jakobsen's trick (2001) skips the square root: near rest, L / |d| is about
 * 2 L^2 / (d.d + L^2), so each end moves d (1/2 - L^2 / (d.d + L^2)) (all of it onto the free end when the other
 * is pinned).
 *
 * The wind on a particle: C ((w - v) . n) n, with n the cloth's unit normal there and v its speed, so a bit of
 * cloth edge-on to the air feels nothing and one moving with the wind feels less.
 */
#include "saver_cloth_core.h"
#include <math.h>
#include <stdlib.h>

#define NN              (CLOTH_N * CLOTH_N)   /**< particles */
#define REST            ((float)CLOTH_CELL / CLOTH_SUB)    /**< a thread's length between particles, px */
#define LEFT            ((CLOTH_W - 9 * CLOTH_CELL) / 2.0f) /**< the cloth's left edge at rest, px */
#define H               (1.0f / (CLOTH_FPS * CLOTH_SUBSTEPS))   /**< a step, s */
#define GRAVITY         1400.0f               /**< px/s^2 (a slow, floaty silk) */
#define CLOTH_DAMP      0.996f                /**< of the speed kept each step (the air's drag besides the wind's) */
#define WIND            520.0f                /**< the wind's top speed, px/s */
#define WIND_C          2.2f                  /**< how hard the air pushes the cloth, per s */
#define TURB            0.45f                 /**< how much the gusts rolling over the cloth vary the wind */
#define EXIT_DRAG       6.0f                  /**< the air's drag on the cloth blowing away, per s */
#define WIND_RISE       5.0f                  /**< the wind's rise from calm at a run's start, s */
#define THREAD_K        1.5f                  /**< the threads: over 1 overshoots (over-relaxation), so the passes settle sooner */
#define SHEAR_K         0.5f                  /**< how stiff the diagonals are, 0..1 */
#define BEND_K          0.05f                 /**< and the threads two apart */
#define PINS            4                     /**< the top edge's box corners */
#define LET_GO          15                    /**< frames between one pin letting go and the next */
#define PIN_SQUEEZE     0.94f                 /**< the pins' spread, of the top edge's length (it drapes between) */

/** @brief A particle: where it is, where it was a step ago, and the cloth's unit normal there. */
typedef struct {
    float x, y, z;                        /**< now, px */
    float ox, oy, oz;                     /**< a step ago, px */
    float nx, ny, nz;                     /**< the normal (towards the viewer when the front shows) */
} node_t;

/** @brief A particle as it shows. */
typedef struct {
    float x, y, light;                    /**< px, px, as cloth_node() gives it */
} view_t;

static node_t *s_n;                       /**< the particles, row by row (NULL: no memory taken) */
static view_t *s_v;                       /**< how they show */
static float s_w[NN];                     /**< each particle's inverse mass: 1 free, 0 pinned */
static float s_pin[PINS][3];              /**< where each pin holds, px */
static bool s_held[PINS];                 /**< each pin still holding */
static uint8_t s_order[PINS];             /**< the order the pins let go in */
static float s_phase[6];                  /**< the wind's random phases */
static int s_frame;                       /**< frames since the start */
static float s_exit;                      /**< how far into blowing away, 0 (hanging) .. 1 */
static float s_side;                      /**< which way the cloth is blown off at the end: -1 or 1 */
static uint32_t s_rng = 1;                /**< xorshift32 state (never 0) */

/**
 * @brief The next random number (xorshift32).
 * @return it
 */
static uint32_t rnd(void)
{
    uint32_t x = s_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng = x;
    return x;
}

/**
 * @brief A random number in [0, 1).
 * @return it
 */
static float rnd_f(void)
{
    return (float)(rnd() >> 8) / 16777216.0f;
}

static bool view(void);

/**
 * @brief A pin's particle.
 * @param[in] k  the pin, 0..PINS-1
 * @return its index (in the top row, at a box corner)
 */
static int pin_node(int k)
{
    return k * 3 * CLOTH_SUB;
}

/* (documented in saver_cloth_core.h) */
bool cloth_start(uint32_t seed)
{
    if (!s_n) {
        s_n = malloc(NN * sizeof(*s_n));
        s_v = malloc(NN * sizeof(*s_v));
        if (!s_n || !s_v) {
            cloth_free();
            return false;
        }
    }
    s_rng = seed ? seed : 0x9E3779B9u;
    for (int j = 0; j < CLOTH_N; j++) {
        for (int i = 0; i < CLOTH_N; i++) {
            node_t *p = &s_n[j * CLOTH_N + i];
            p->x = p->ox = CLOTH_W / 2.0f + (LEFT + i * REST - CLOTH_W / 2.0f) * PIN_SQUEEZE;  /* (slack: it drapes) */
            p->y = p->oy = CLOTH_TOP + j * REST;
            p->z = p->oz = 0;
            p->nx = p->ny = 0;
            p->nz = -1;
            s_w[j * CLOTH_N + i] = 1;
        }
    }
    for (int k = 0; k < PINS; k++) {
        const node_t *p = &s_n[pin_node(k)];
        s_pin[k][0] = p->x;
        s_pin[k][1] = p->y;
        s_pin[k][2] = p->z;
        s_held[k] = true;
        s_w[pin_node(k)] = 0;
        s_order[k] = (uint8_t)k;
    }
    for (int k = PINS - 1; k > 0; k--) {          /* (Fisher-Yates: the order they let go in) */
        int r = (int)(rnd() % (uint32_t)(k + 1));
        uint8_t t = s_order[k];
        s_order[k] = s_order[r];
        s_order[r] = t;
    }
    for (int k = 0; k < 6; k++) {
        s_phase[k] = rnd_f() * 6.2831853f;
    }
    s_side = rnd() & 1 ? 1.0f : -1.0f;
    s_frame = 0;
    view();
    return true;
}

/* (documented in saver_cloth_core.h) */
void cloth_free(void)
{
    free(s_n);
    free(s_v);
    s_n = NULL;
    s_v = NULL;
}

/**
 * @brief The wind now.
 * @param[in] t  the time since the start, s
 * @param[out] w  gets its velocity, px/s
 */
static void wind(float t, float w[3])
{
    const float *ph = s_phase;
    float rise = t < WIND_RISE ? t / WIND_RISE : 1.0f;
    float gust = 0.7f + 0.2f * sinf(0.31f * t + ph[0]) + 0.13f * sinf(0.73f * t + ph[1]) +
                 0.09f * sinf(1.9f * t + ph[2]);
    float turn = 0.7f * sinf(0.047f * t + ph[3]) + 0.3f * sinf(0.13f * t + ph[4]);
    float after = (float)(s_frame - CLOTH_RUN) / CLOTH_FPS;    /* (s since the pins started letting go) */
    float lift = 0.1f;
    s_exit = 0;
    if (after > 0) {
        float u = after < 3 ? after / 3 : 1.0f;
        s_exit = u;
        turn += (s_side * 1.4f - turn) * u;       /* (it swings to blow the cloth off one side, lifting it) */
        gust += (0.55f - gust) * u;               /* (steady, so it drifts off rather than shoots) */
        lift += 0.7f * u;
    }
    float s = WIND * gust * rise;
    w[0] = s * sinf(turn);
    w[1] = -lift * s;
    w[2] = -s * cosf(turn);                       /* (towards the viewer: the cloth billows out) */
}

/** @brief Each particle's unit normal, from the threads either side of it. */
static void normals(void)
{
    for (int j = 0; j < CLOTH_N; j++) {
        int j0 = j > 0 ? j - 1 : j, j1 = j < CLOTH_N - 1 ? j + 1 : j;
        for (int i = 0; i < CLOTH_N; i++) {
            int i0 = i > 0 ? i - 1 : i, i1 = i < CLOTH_N - 1 ? i + 1 : i;
            const node_t *a = &s_n[j * CLOTH_N + i0], *b = &s_n[j * CLOTH_N + i1];
            const node_t *c = &s_n[j0 * CLOTH_N + i], *d = &s_n[j1 * CLOTH_N + i];
            float tx = b->x - a->x, ty = b->y - a->y, tz = b->z - a->z;    /* (across) */
            float ux = d->x - c->x, uy = d->y - c->y, uz = d->z - c->z;    /* (down) */
            float nx = uy * tz - uz * ty, ny = uz * tx - ux * tz, nz = ux * ty - uy * tx;  /* (down x across) */
            float l = sqrtf(nx * nx + ny * ny + nz * nz);
            node_t *p = &s_n[j * CLOTH_N + i];
            if (l > 1e-6f) {
                p->nx = nx / l;
                p->ny = ny / l;
                p->nz = nz / l;
            }
        }
    }
}

/**
 * @brief Puts a spring back towards its length (Jakobsen's square-root-free step).
 * @param[in] a  one end
 * @param[in] b  the other
 * @param[in] rest2  its length squared, px^2
 * @param[in] k  how stiff, 0..1
 */
static void spring(int a, int b, float rest2, float k)
{
    float wa = s_w[a], wb = s_w[b], ws = wa + wb;
    if (ws == 0) {
        return;
    }
    node_t *p = &s_n[a], *q = &s_n[b];
    float dx = q->x - p->x, dy = q->y - p->y, dz = q->z - p->z;
    float c = k * 2 * (0.5f - rest2 / (dx * dx + dy * dy + dz * dz + rest2)) / ws;
    float ca = c * wa, cb = c * wb;
    p->x += dx * ca;
    p->y += dy * ca;
    p->z += dz * ca;
    q->x -= dx * cb;
    q->y -= dy * cb;
    q->z -= dz * cb;
}

/** @brief One relaxation pass over every spring. */
static void relax(void)
{
    const float r2 = REST * REST, d2 = 2 * REST * REST, b2 = 4 * REST * REST;
    for (int j = 0; j < CLOTH_N; j++) {
        for (int i = 0; i < CLOTH_N; i++) {
            int a = j * CLOTH_N + i;
            if (i + 1 < CLOTH_N) {
                spring(a, a + 1, r2, THREAD_K);
            }
            if (j + 1 < CLOTH_N) {
                spring(a, a + CLOTH_N, r2, THREAD_K);
                if (i + 1 < CLOTH_N) {
                    spring(a, a + CLOTH_N + 1, d2, SHEAR_K);
                    spring(a + 1, a + CLOTH_N, d2, SHEAR_K);
                }
            }
            if (i + 2 < CLOTH_N) {
                spring(a, a + 2, b2, BEND_K);
            }
            if (j + 2 < CLOTH_N) {
                spring(a, a + 2 * CLOTH_N, b2, BEND_K);
            }
        }
    }
}

/** @brief The tethers: no particle further from a holding pin than it is at rest. */
static void tether(void)
{
    for (int k = 0; k < PINS; k++) {
        if (!s_held[k]) {
            continue;
        }
        int pi = pin_node(k);
        for (int j = 0; j < CLOTH_N; j++) {
            for (int i = 0; i < CLOTH_N; i++) {
                float rx = (float)(i - pi) * REST, ry = (float)j * REST;
                float rest2 = rx * rx + ry * ry;
                node_t *p = &s_n[j * CLOTH_N + i];
                float dx = p->x - s_pin[k][0], dy = p->y - s_pin[k][1], dz = p->z - s_pin[k][2];
                float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 > rest2 * 1.0004f) {
                    float u = sqrtf(rest2 / d2);
                    p->x = s_pin[k][0] + dx * u;
                    p->y = s_pin[k][1] + dy * u;
                    p->z = s_pin[k][2] + dz * u;
                }
            }
        }
    }
}

/** @brief One Verlet step: the forces, the move, the springs and tethers. */
static void step(float t)
{
    float w[3];
    wind(t, w);
    normals();
    for (int k = 0; k < NN; k++) {
        node_t *p = &s_n[k];
        if (s_w[k] == 0) {
            continue;
        }
        float vx = (p->x - p->ox) / H, vy = (p->y - p->oy) / H, vz = (p->z - p->oz) / H;
        float gust = 1 + TURB * sinf(0.011f * p->x + 0.007f * p->y - 2.3f * t + s_phase[5]); /* (gusts rolling over) */
        float push = WIND_C * ((w[0] * gust - vx) * p->nx + (w[1] * gust - vy) * p->ny + (w[2] * gust - vz) * p->nz);
        float ax = push * p->nx, ay = GRAVITY + push * p->ny, az = push * p->nz;
        if (s_exit > 0) {                         /* (blowing away, crumpled: the air drags it every way) */
            float d = EXIT_DRAG * s_exit;
            ax += d * (w[0] - vx);
            ay += d * (w[1] - vy);
            az += d * (w[2] - vz);
        }
        float x = p->x, y = p->y, z = p->z;
        p->x += (x - p->ox) * CLOTH_DAMP + ax * H * H;
        p->y += (y - p->oy) * CLOTH_DAMP + ay * H * H;
        p->z += (z - p->oz) * CLOTH_DAMP + az * H * H;
        p->ox = x;
        p->oy = y;
        p->oz = z;
    }
    for (int it = 0; it < CLOTH_ITERS; it++) {
        relax();
    }
    tether();
}

/**
 * @brief Works out how every particle shows: the perspective, and the light on the side that faces the viewer.
 * @return true if any of the cloth is still on the screen
 */
static bool view(void)
{
    static const float LX = -0.36f, LY = -0.46f, LZ = -0.81f;  /* (towards the light: up, left, in front) */
    const float mid = CLOTH_W / 2.0f;
    bool on = false;
    for (int k = 0; k < NN; k++) {
        const node_t *p = &s_n[k];
        float z = p->z > -0.8f * CLOTH_EYE ? p->z : -0.8f * CLOTH_EYE;
        float s = CLOTH_EYE / (CLOTH_EYE + z);
        view_t *v = &s_v[k];
        v->x = mid + (p->x - mid) * s;
        v->y = mid + (p->y - mid) * s;
        float ex = mid - p->x, ey = mid - p->y, ez = -CLOTH_EYE - p->z;   /* (towards the eye) */
        float facing = p->nx * ex + p->ny * ey + p->nz * ez;
        float sg = facing >= 0 ? 1.0f : -1.0f;
        float lit = sg * (p->nx * LX + p->ny * LY + p->nz * LZ);
        lit = 0.3f + 0.7f * (lit > 0 ? lit : 0);
        v->light = sg * lit;
        on |= v->x > -40 && v->x < CLOTH_W + 40 && v->y > -40 && v->y < CLOTH_W + 40;
    }
    return on;
}

/* (documented in saver_cloth_core.h) */
bool cloth_step(void)
{
    if (!s_n) {
        return false;
    }
    int after = s_frame - CLOTH_RUN;
    if (after >= 0 && after % LET_GO == 0 && after / LET_GO < PINS) {
        int k = s_order[after / LET_GO];
        s_held[k] = false;
        s_w[pin_node(k)] = 1;
    }
    for (int i = 0; i < CLOTH_SUBSTEPS; i++) {
        step(((float)s_frame * CLOTH_SUBSTEPS + i) * H);
    }
    s_frame++;
    bool on = view();
    return after >= 0 && (!on || after >= CLOTH_FALL);
}

/* (documented in saver_cloth_core.h) */
void cloth_node(int i, int j, float *x, float *y, float *light)
{
    const view_t *v = &s_v[j * CLOTH_N + i];
    *x = v->x;
    *y = v->y;
    *light = v->light;
}

/* (documented in saver_cloth_core.h) */
void cloth_map(float u, float v, float *x, float *y)
{
    float gu = u * CLOTH_SUB, gv = v * CLOTH_SUB;
    int i = (int)gu, j = (int)gv;
    i = i < 0 ? 0 : i > CLOTH_N - 2 ? CLOTH_N - 2 : i;
    j = j < 0 ? 0 : j > CLOTH_N - 2 ? CLOTH_N - 2 : j;
    float fx = gu - i, fy = gv - j;
    const view_t *a = &s_v[j * CLOTH_N + i], *b = a + 1, *c = a + CLOTH_N, *d = c + 1;
    *x = (a->x * (1 - fx) + b->x * fx) * (1 - fy) + (c->x * (1 - fx) + d->x * fx) * fy;
    *y = (a->y * (1 - fx) + b->y * fx) * (1 - fy) + (c->y * (1 - fx) + d->y * fx) * fy;
}

/**
 * @brief How far a thread is from its length.
 * @param[in] a  one end
 * @param[in] b  the other
 * @return length / REST - 1 (minus: squeezed)
 */
static float strain(int a, int b)
{
    const node_t *p = &s_n[a], *q = &s_n[b];
    float dx = q->x - p->x, dy = q->y - p->y, dz = q->z - p->z;
    return sqrtf(dx * dx + dy * dy + dz * dz) / REST - 1;
}

/* (documented in saver_cloth_core.h) */
float cloth_strain(void)
{
    float worst = 0;
    for (int j = 0; j < CLOTH_N; j++) {
        for (int i = 0; i < CLOTH_N; i++) {
            int a = j * CLOTH_N + i;
            float s = i + 1 < CLOTH_N ? strain(a, a + 1) : 0;
            worst = s > worst ? s : worst;
            s = j + 1 < CLOTH_N ? strain(a, a + CLOTH_N) : 0;
            worst = s > worst ? s : worst;
        }
    }
    return worst;
}

/* (documented in saver_cloth_core.h) */
void cloth_pos(int i, int j, float p[3])
{
    const node_t *n = &s_n[j * CLOTH_N + i];
    p[0] = n->x;
    p[1] = n->y;
    p[2] = n->z;
}

/* (documented in saver_cloth_core.h) */
int cloth_pins(void)
{
    int n = 0;
    for (int k = 0; k < PINS; k++) {
        n += s_held[k];
    }
    return n;
}
