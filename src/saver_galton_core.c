/**
 * @file saver_galton_core.c
 * @ingroup saver_galton_core
 * @brief A Galton board: balls under gravity bouncing off round pegs into bins, the bins held, emptied, again.
 */
#include "saver_galton_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GRAVITY     900.0f                /**< px / s^2 */
#define BOUNCE      0.3f                  /**< the speed a ball keeps off a peg, bouncing up (a share of its fall) */
#define AIM         5.0f                  /**< where a hop lands: a next-row peg's top, give or take this, px */
#define STEER       0.04f                 /**< in a bin: the way to its place closed this much a physics step */
#define LAYER_H     10.39f                /**< a bin stack's rows apart, px (packed: 12 x sqrt(3) / 2) */

static gt_ball_t *gt_ball;                /**< the balls dropped this run */
static int gt_n;                          /**< how many */
static int gt_count[GT_BINS];             /**< each bin's balls */
static int gt_drop;                       /**< the balls this run drops (GT_BALLS, fewer if a bin nearly fills) */
static uint32_t gt_steps;                 /**< steps into the run's phase */
static uint8_t gt_phase;                  /**< 0 dropping, 1 holding, 2 emptying */
static uint32_t gt_rng = 1;               /**< the random numbers' state (xorshift32, never 0) */

/**
 * @brief A random number.
 * @return 32 random bits
 */
static uint32_t rnd(void)
{
    uint32_t x = gt_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return gt_rng = x;
}

/**
 * @brief A random number in a range.
 * @return -1 .. 1
 */
static float rnd_unit(void)
{
    return (float)(rnd() >> 8) / 8388608.0f - 1.0f;
}

/** @brief A new run: no balls, the bins empty. */
static void new_run(void)
{
    gt_n = 0;
    gt_drop = GT_BALLS;
    memset(gt_count, 0, sizeof(gt_count));
    gt_steps = 0;
    gt_phase = 0;
}

/* (documented in saver_galton_core.h) */
bool galton_start(uint32_t seed)
{
    if (!gt_ball) {
        gt_ball = malloc(GT_BALLS * sizeof(*gt_ball));
    }
    if (!gt_ball) {
        return false;
    }
    gt_rng = seed * 2654435761u + 0x9E3779B9u;
    if (!gt_rng) {
        gt_rng = 1;
    }
    for (int k = 0; k < 8; k++) {                   /* (mixed in: nearby seeds part at once) */
        rnd();
    }
    new_run();
    return true;
}

/* (documented in saver_galton_core.h) */
void galton_free(void)
{
    free(gt_ball);
    gt_ball = NULL;
    gt_n = 0;
}

/* (documented in saver_galton_core.h) */
bool galton_peg(int row, int k, int *x, int *y)
{
    const int px = GT_CX + k * GT_GAP + ((row & 1) ? GT_GAP / 2 : 0);
    *x = px;
    *y = GT_PEG_Y0 + row * GT_ROW_H;
    return row >= 0 && row < GT_ROWS && abs(px - GT_CX) <= GT_HALF;
}

/* (documented in saver_galton_core.h) */
void galton_slot(int bin, int slot, float *x, float *y)
{
    const float mid = (float)(GT_CX + (bin - GT_BINS / 2) * GT_GAP);
    slot = slot < GT_BIN_SLOTS ? slot : GT_BIN_SLOTS - 1;  /* (a full bin: the top place again) */
    const int pair = slot / 5, k = slot % 5;
    const int layer = 2 * pair + (k >= 3);
    *x = k < 3 ? mid - 12.0f + 12.0f * (float)k : mid - 6.0f + 12.0f * (float)(k - 3);
    *y = (float)GT_FLOOR - GT_BALL_R - LAYER_H * (float)layer;
}

/* (documented in saver_galton_core.h) */
float galton_expected(float x)
{
    const double sd = sqrt((double)GT_ROWS) / 2, u = (x - GT_CX) / GT_GAP / sd;
    const double balls = GT_BALLS * exp(-u * u / 2) / (sd * sqrt(2 * M_PI));
    return (float)(balls * 2 * LAYER_H / 5);
}

/**
 * @brief A ball off any peg it overlaps. The first peg of a row it meets sends it left or right, a coin toss (on
 *        a real board, tiny differences in where it strikes), bouncing up a little with a sideways speed that
 *        lands it about on top of a peg of the next row, half a gap over (the last row's: in a bin). Others, or
 *        the same peg again, only push it out to touch, its speed into the peg taken away.
 * @param[in,out] b  the ball
 */
static void bounce_pegs(gt_ball_t *b)
{
    const float reach = GT_PEG_R + GT_BALL_R;
    const int r0 = (int)floorf((b->y - GT_PEG_Y0) / GT_ROW_H + 0.5f);
    for (int row = r0 - 1; row <= r0 + 1; row++) {
        const float off = (row & 1) ? GT_GAP / 2.0f : 0.0f;
        int px, py;
        if (!galton_peg(row, (int)floorf((b->x - GT_CX - off) / GT_GAP + 0.5f), &px, &py)) {
            continue;
        }
        const float dx = b->x - (float)px, dy = b->y - (float)py;
        const float d2 = dx * dx + dy * dy;
        if (d2 >= reach * reach) {
            continue;
        }
        const float d = sqrtf(d2) + 1e-6f, nx = dx / d, ny = dy / d;
        b->x = (float)px + nx * reach;              /* (out: touching) */
        b->y = (float)py + ny * reach;
        if (row > b->row) {                         /* (this row's first: the coin toss, the hop) */
            b->row = (int8_t)row;
            const float side = (rnd() & 1) ? 1.0f : -1.0f;
            const float up = BOUNCE * fabsf(b->vy) * (0.7f + 0.3f * (rnd_unit() + 1.0f) / 2.0f);
            const float t = (up + sqrtf(up * up + 2.0f * GRAVITY * GT_ROW_H)) / GRAVITY;   /* (to the next row) */
            const float to = (float)px + side * GT_GAP / 2.0f + AIM * rnd_unit();
            b->vx = (to - b->x) / t;
            b->vy = -up;
            return;
        }
        const float vn = b->vx * nx + b->vy * ny;
        if (vn < 0) {                               /* (moving into it: that part of its speed gone) */
            b->vx -= vn * nx;
            b->vy -= vn * ny;
        }
    }
}

/**
 * @brief A ball moved a physics step.
 * @param[in,out] b  the ball
 * @param[in] dt  the step, s
 * @return true if it settled in its place
 */
static bool move_ball(gt_ball_t *b, float dt)
{
    if (b->where == GT_SETTLED || b->where == GT_GONE) {
        return false;
    }
    b->vy += GRAVITY * dt;
    b->x += b->vx * dt;
    b->y += b->vy * dt;
    if (b->where == GT_FALLING) {
        if (b->y > 720 + GT_BALL_R) {
            b->where = GT_GONE;
        }
        return false;
    }
    const float lo = GT_CX - GT_HALF + GT_BALL_R + 1, hi = GT_CX + GT_HALF - GT_BALL_R - 1;
    if (b->where == GT_FREE) {
        bounce_pegs(b);
        if (b->x < lo || b->x > hi) {               /* (the walls) */
            b->x = b->x < lo ? lo : hi;
            b->vx = -b->vx * BOUNCE;
        }
        if (b->y > GT_BIN_TOP + GT_PEG_R + GT_BALL_R) {   /* (past the last row: into the bin it's over) */
            int bin = (int)floorf((b->x - GT_CX) / GT_GAP + 0.5f) + GT_BINS / 2;
            bin = bin < 0 ? 0 : bin >= GT_BINS ? GT_BINS - 1 : bin;
            b->bin = (int8_t)bin;
            b->slot = (uint8_t)(gt_count[bin] < 255 ? gt_count[bin] : 255);
            gt_count[bin]++;
            b->where = GT_IN_BIN;
        }
        return false;
    }
    float sx, sy;                                   /* (in its bin: steered to its place, between the dividers) */
    galton_slot(b->bin, b->slot, &sx, &sy);
    const float mid = (float)(GT_CX + (b->bin - GT_BINS / 2) * GT_GAP);
    const float blo = mid - GT_GAP / 2.0f + 1 + GT_BALL_R, bhi = mid + GT_GAP / 2.0f - 1 - GT_BALL_R;
    b->vx *= 0.9f;
    b->x += (sx - b->x) * STEER;
    b->x = b->x < blo ? blo : b->x > bhi ? bhi : b->x;
    if (b->y >= sy) {
        b->x = sx;
        b->y = sy;
        b->vx = b->vy = 0;
        b->where = GT_SETTLED;
        return true;
    }
    return false;
}

/* (documented in saver_galton_core.h) */
int galton_step(void)
{
    if (!gt_ball) {
        return 0;
    }
    int ev = 0;
    gt_steps++;
    int most = 0;
    for (int k = 0; k < GT_BINS; k++) {
        most = gt_count[k] > most ? gt_count[k] : most;
    }
    if (gt_phase == 0 && most >= GT_BIN_SLOTS - 5) {    /* (a bin nearly full: no more dropped) */
        gt_drop = gt_n;
    }
    if (gt_phase == 0 && gt_n < gt_drop && gt_steps % GT_RELEASE == 1) {   /* (a ball dropped) */
        gt_ball_t *b = &gt_ball[gt_n++];
        b->x = GT_CX + 0.5f * rnd_unit();
        b->y = GT_DROP_Y;
        b->vx = 0;
        b->vy = 0;
        b->where = GT_FREE;
        b->colour = (uint8_t)(rnd() % GT_COLOURS);
        b->bin = -1;
        b->row = -1;
        b->slot = 0;
    }
    const float dt = 1.0f / (GT_RATE * GT_SUB);
    bool all_still = gt_n == gt_drop, all_gone = true;
    for (int i = 0; i < gt_n; i++) {
        gt_ball_t *b = &gt_ball[i];
        for (int k = 0; k < GT_SUB; k++) {
            if (move_ball(b, dt)) {
                ev |= GT_EV_SETTLED;
            }
        }
        all_still &= b->where == GT_SETTLED;
        all_gone &= b->where == GT_GONE;
    }
    if (gt_phase == 0 && all_still) {               /* (all in: held) */
        gt_phase = 1;
        gt_steps = 0;
    } else if (gt_phase == 1 && gt_steps >= GT_HOLD) {   /* (the floor opens) */
        for (int i = 0; i < gt_n; i++) {
            gt_ball[i].where = GT_FALLING;
            gt_ball[i].vy = 20.0f * (float)(rnd() % 8);    /* (a little apart: not one block) */
        }
        gt_phase = 2;
        gt_steps = 0;
        ev |= GT_EV_OPEN;
    } else if (gt_phase == 2 && all_gone) {
        new_run();
        ev |= GT_EV_RESTART;
    }
    return ev;
}

/* (documented in saver_galton_core.h) */
const gt_ball_t *galton_balls(int *n)
{
    *n = gt_ball ? gt_n : 0;
    return gt_ball;
}

/* (documented in saver_galton_core.h) */
int galton_bin_count(int bin)
{
    return bin >= 0 && bin < GT_BINS ? gt_count[bin] : 0;
}
