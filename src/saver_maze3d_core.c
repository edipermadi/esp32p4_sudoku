/**
 * @file saver_maze3d_core.c
 * @ingroup saver_maze3d_core
 * @brief A walk through a random 3D maze: the maze made (a backtracker or Prim's), the exit found (a
 *        breadth-first search), the right-hand walk, and a ray cast per column, painted a row at a time.
 */
#include "saver_maze3d_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define QUARTER    1.57079633f              /**< a quarter turn, radians */
#define FULL_TURN  6.28318531f              /**< a full turn */
#define PLANE      0.70f                    /**< the camera plane's half width (a field of view of some 70 degrees) */
#define FOG_DIST   9.0f                     /**< blocks away at which walls are their darkest shade */
#define APPROACH   0.05f                    /**< how far toward the exit's doors the walker goes, blocks (then they
                                                 open, both seen sliding apart) */
#define OUT_STEP   0.42f                    /**< then on through the gap, to just short of the doors' plane */
#define HOLE_W     0.42f                    /**< the doors' gap, open: half its width, of the block's face */
#define DOOR_SEAM  0.012f                   /**< the dark seam down the doors' meeting edges, half its width */
#define STARS      2400                     /**< stars round the sky */
#define PLANET_R   0.30f                    /**< the planet's size: its angle's half, radians */
#define PLANET_AZ  0.95f                    /**< how far to the right of the way out it is, radians */
#define SWAY       1.25f                    /**< the float's slow look round: right this far and back, radians */
#define BOB        0.10f                    /**< and its bob, up and down, radians */
#define BOB_MS     23000                    /**< a bob each */
#define BANDS      256                      /**< the planet's band colours, across its face (a table a frame) */
#define PAUSE_MS   700                      /**< the pause before the fade out, and before the first step */
#define DRAW_W_MAX 720                      /**< the widest picture maze3d_draw() takes */
#define DRAW_H_MAX 720                      /**< the tallest */
#define TRAIL_SIDE  0.18f                   /**< the trail's way to the right of the walk, blocks (each way its side) */
#define PRINT_GAP   0.09f                   /**< each foot's from the trail's middle */
#define PRINT_R     0.20f                   /**< a footprint's reach from its middle, blocks (its screen box) */
#define PRINT_DIST  7.0f                    /**< blocks away at which footprints have faded out */
#define LIGHT_CORE  0.13f                   /**< a ceiling light's glowing square: half its side, blocks */
#define LIGHT_RIM   0.17f                   /**< and its frame's */
#define LIGHT_HALO  0.48f                   /**< its halo's reach on the ceiling, blocks */
#define LIGHT_POOL  0.50f                   /**< its pool's on the floor */
#define LIGHT_DIST  10.0f                   /**< blocks away at which lights have faded out */
#define LAMP_DEAD   4                       /**< of each 100 lamps, this many dead (dark, only the frame) */
#define LAMP_FAULTY 10                      /**< and this many more faulty: they flicker now and then */
#define FLICK_MS    60                      /**< a faulty lamp's flicker: on, dim or off this long at a time */
#define FLICK_SPAN  2000                    /**< its fits: each span this long it has one or not */
#define FLICK_ODDS  35                      /**< the chance of a fit in a span, % */
#define HALO_ALPHA  90                      /**< the halo's share of the light's colour at its brightest, of 256 */
#define POOL_ALPHA  55                      /**< the pool's */
#define LEVELS      16                      /**< halo and pool shades (each row's mixed once) */
#define PRINT_ALPHA 150                     /**< their colour's share at the walker's feet, of 256 */

/** @brief What the walker is doing. */
typedef enum {
    PH_WAIT = 0,                            /**< standing (the fade in, or the pause at the exit) */
    PH_TURN,                                /**< turning on the spot */
    PH_MOVE,                                /**< stepping to the next cell */
    PH_APPROACH,                            /**< walking up to the exit's doors */
    PH_DOOR,                                /**< the doors sliding apart: space beyond */
    PH_OUT,                                 /**< walking out through them */
    PH_SPACE,                               /**< floating in space */
    PH_FADE_OUT,                            /**< the picture going dark */
} phase_t;

static const int DX[4] = {1, 0, -1, 0};     /**< east, south, west, north (y down the map) */
static const int DY[4] = {0, 1, 0, -1};

/** @brief The tables, ~25 KB: from malloc while the saver runs (on the board PSRAM: internal RAM is kept for the
 *         generator's 16 KB stacks, which otherwise land in the slow LP RAM; maze3d_free()) */
typedef struct {
    uint8_t map[MAZE3D_MAP_MAX * MAZE3D_MAP_MAX];       /**< the blocks, row by row */
    uint8_t trail[MAZE3D_MAP_MAX * MAZE3D_MAP_MAX];     /**< each block's ways walked: bit d through a passage, or
                                                         *   into a cell going d; bit 4 + d out of a cell going d */
    uint16_t list[MAZE3D_MAX * MAZE3D_MAX];             /**< dig(): the stack, or Prim's frontier */
    uint8_t in[MAZE3D_MAX * MAZE3D_MAX];                /**< dig(): a cell is in the maze */
    int16_t dist[MAZE3D_MAX * MAZE3D_MAX];              /**< place_exit(): each cell's distance */
    uint16_t queue[MAZE3D_MAX * MAZE3D_MAX];            /**< place_exit(): the search's queue */
    uint16_t route[MAZE3D_MAX * MAZE3D_MAX];            /**< maze3d_shortcut(): the cells to the exit (y * n + x) */
    uint8_t seen[MAZE3D_MAP_MAX * MAZE3D_MAP_MAX];      /**< each block seen (maze3d_draw()'s rays; the minimap) */
    uint8_t tex[MAZE3D_TEX][MAZE3D_TEX];                /**< the wall texture, column by column (tex[u][v]) */
    uint8_t flat_col[MAZE3D_TEX];                       /**< a column all panel face: far walls, drawn flat */
    uint8_t seam_col[MAZE3D_TEX];                       /**< a column all seam: the doors' meeting edges */
    int32_t top[DRAW_W_MAX / 2];                        /**< maze3d_draw(): each ray's wall: first row drawn */
    uint32_t span[DRAW_W_MAX / 2];                      /**< its rows less one (a row y is wall: y - top <= span) */
    int32_t v0[DRAW_W_MAX / 2];                         /**< the texture's row at y = 0, 16.16 (may be far below 0) */
    int32_t dv[DRAW_W_MAX / 2];                         /**< its step a row, 16.16 */
    const uint8_t *col[DRAW_W_MAX / 2];                 /**< the texture's column it hits (flat: flat_col) */
    const uint16_t *pal[DRAW_W_MAX / 2];                /**< the materials' colours at its shade */
    uint16_t row_bg[DRAW_H_MAX];                        /**< each row's ceiling or floor */
    float ray_x[DRAW_W_MAX / 2];                        /**< each ray's direction (the floor cast) */
    float ray_y[DRAW_W_MAX / 2];
    uint8_t hole[DRAW_W_MAX / 2];                       /**< maze3d_draw(): its wall rows are the doors' gap */
    float star[STARS][3];                               /**< each star's direction (x east, y south, z up) */
    uint8_t star_lv[STARS];                             /**< and its brightness, of 255 */
} mem_t;

static mem_t *M;                            /**< the tables (NULL: none yet, or freed) */
static int s_n;                             /**< cells a side */
static int s_m;                             /**< the map's side */
static uint32_t s_rng;                      /**< the random state */
static int s_sx, s_sy, s_ex, s_ey;          /**< the start and exit cells */
static int s_cx, s_cy;                      /**< the walker's cell */
static int s_dir;                           /**< its heading, 0..3 */
static float s_px, s_py;                    /**< its position, blocks */
static float s_ang;                         /**< its heading, radians (east 0, south pi/2) */
static float s_from_x, s_from_y, s_from_a;  /**< where the current motion began */
static float s_to_x, s_to_y, s_to_a;        /**< and where it ends */
static phase_t s_phase;                     /**< what it's doing */
static int s_t;                             /**< ms into it */
static int s_len;                           /**< its length, ms */
static int s_bright;                        /**< 0..255 */
static int s_fade_in;                       /**< ms into the fade in (MAZE3D_FADE_MS: done) */
static int s_done;                          /**< mazes walked */
static bool s_tex_made;                     /**< M->tex is made */
static uint32_t s_clock;                    /**< ms walked since maze3d_start() (the lamps' flicker) */
static uint32_t s_lamp_seed;                /**< which lamps are dead or faulty: new each maze */
static float s_open;                        /**< the exit's doors: 0 shut .. 1 open */
static bool s_space;                        /**< out in space (till the next maze) */
static float s_pitch;                       /**< the view's tilt up, radians (in space) */
static float s_way_out;                     /**< the heading it went out on, radians (the float looks round it) */
static int s_route_n, s_route_i;            /**< maze3d_shortcut(): M->route's cells, and how many walked */

/**
 * @brief A small random number generator (xorshift32).
 * @return the next number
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
 * @brief A block of the map, by its square.
 * @param[in] x  column
 * @param[in] y  row
 * @return a pointer to it
 */
static uint8_t *at(int x, int y)
{
    return &M->map[y * s_m + x];
}

/**
 * @brief A cell's passage in a direction is open.
 * @param[in] cx  the cell's column
 * @param[in] cy  its row
 * @param[in] d  the direction
 * @return true if so
 */
static bool is_open(int cx, int cy, int d)
{
    return *at(2 * cx + 1 + DX[d], 2 * cy + 1 + DY[d]) == MAZE3D_OPEN;
}

/**
 * @brief Digs the passages: a recursive backtracker (with a stack of its own) or Prim's method.
 * @param[in] prim  Prim's method (else the backtracker)
 */
static void dig(bool prim)
{
    uint16_t *const list = M->list;
    uint8_t *const in = M->in;
    const int n = s_n;
    memset(in, 0, sizeof(M->in));
    int k = 0;
    const int first = (int)(rnd() % (uint32_t)(n * n));
    in[first] = 1;
    *at(2 * (first % n) + 1, 2 * (first / n) + 1) = MAZE3D_OPEN;
    list[k++] = (uint16_t)first;
    while (k) {
        const int i = prim ? (int)(rnd() % (uint32_t)k) : k - 1;
        const int c = list[i], cx = c % n, cy = c / n;
        int dirs[4], nd = 0;
        for (int d = 0; d < 4; d++) {                       /* the neighbours not in the maze yet */
            const int x = cx + DX[d], y = cy + DY[d];
            if (x >= 0 && x < n && y >= 0 && y < n && !in[y * n + x]) {
                dirs[nd++] = d;
            }
        }
        if (!nd) {
            list[i] = list[--k];                            /* (backtracker: i is the top, so this pops it) */
            continue;
        }
        const int d = dirs[rnd() % (uint32_t)nd];
        const int x = cx + DX[d], y = cy + DY[d];
        *at(2 * cx + 1 + DX[d], 2 * cy + 1 + DY[d]) = MAZE3D_OPEN;
        *at(2 * x + 1, 2 * y + 1) = MAZE3D_OPEN;
        in[y * n + x] = 1;
        list[k++] = (uint16_t)(y * n + x);
    }
}

/**
 * @brief The exit: the dead end farthest from the start (a breadth-first search), its end wall made the
 *        glowing one.
 */
static void place_exit(void)
{
    int16_t *const dist = M->dist;
    uint16_t *const queue = M->queue;
    const int n = s_n;
    for (int i = 0; i < n * n; i++) {
        dist[i] = -1;
    }
    int head = 0, tail = 0, best = -1;
    dist[s_sy * n + s_sx] = 0;
    queue[tail++] = (uint16_t)(s_sy * n + s_sx);
    while (head < tail) {
        const int c = queue[head++], cx = c % n, cy = c / n;
        int open = 0;
        for (int d = 0; d < 4; d++) {
            if (is_open(cx, cy, d)) {
                open++;
                const int nc = (cy + DY[d]) * n + cx + DX[d];
                if (dist[nc] < 0) {
                    dist[nc] = (int16_t)(dist[c] + 1);
                    queue[tail++] = (uint16_t)nc;
                }
            }
        }
        if (open == 1 && c != s_sy * n + s_sx && (best < 0 || dist[c] > dist[best])) {
            best = c;
        }
    }
    s_ex = best % n;
    s_ey = best / n;
    for (int d = 0; d < 4; d++) {               /* the wall facing its way in */
        if (is_open(s_ex, s_ey, d)) {
            const int b = (d + 2) % 4;
            *at(2 * s_ex + 1 + DX[b], 2 * s_ey + 1 + DY[b]) = MAZE3D_EXIT;
        }
    }
}

/**
 * @brief Begins a motion.
 * @param[in] ph  what
 * @param[in] ms  how long
 * @param[in] tx  where it ends, blocks
 * @param[in] ty
 * @param[in] ta  the heading it ends with, radians
 */
static void begin(phase_t ph, int ms, float tx, float ty, float ta)
{
    s_phase = ph;
    s_t = 0;
    s_len = ms;
    s_from_x = s_px;
    s_from_y = s_py;
    s_from_a = s_ang;
    s_to_x = tx;
    s_to_y = ty;
    s_to_a = ta;
}

/**
 * @brief A new maze, the walker at a random cell facing its first passage (fading in).
 */
static void new_maze(void)
{
    s_n = MAZE3D_MIN + (int)(rnd() % (MAZE3D_MAX - MAZE3D_MIN + 1));
    s_m = MAZE3D_MAP(s_n);
    s_lamp_seed = rnd();
    memset(M->map, MAZE3D_WALL, sizeof(M->map));
    memset(M->trail, 0, sizeof(M->trail));
    memset(M->seen, 0, sizeof(M->seen));
    dig(rnd() & 1);
    s_sx = (int)(rnd() % (uint32_t)s_n);
    s_sy = (int)(rnd() % (uint32_t)s_n);
    place_exit();
    s_cx = s_sx;
    s_cy = s_sy;
    s_dir = 0;
    while (!is_open(s_cx, s_cy, s_dir)) {
        s_dir++;
    }
    s_px = 2 * s_cx + 1.5f;
    s_py = 2 * s_cy + 1.5f;
    M->seen[(2 * s_cy + 1) * s_m + 2 * s_cx + 1] = 1;   /* (where it stands) */
    s_ang = s_dir * QUARTER;
    s_fade_in = 0;
    s_bright = 0;
    s_open = 0;
    s_space = false;
    s_pitch = 0;
    s_route_n = s_route_i = 0;
    begin(PH_WAIT, PAUSE_MS, s_px, s_py, s_ang);
}

/** @brief The stars: directions spread evenly round the sky (a fixed sky), most faint, a few bright. */
static void make_stars(void)
{
    uint32_t r = 0x5EEDu;
    for (int k = 0; k < STARS; k++) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        const float z = (float)(r & 0xFFFF) / 32768.0f - 1.0f;     /* (even on the sphere: z, then a turn) */
        const float a = (float)(r >> 16) * (FULL_TURN / 65536.0f), s = sqrtf(1.0f - z * z);
        M->star[k][0] = s * cosf(a);
        M->star[k][1] = s * sinf(a);
        M->star[k][2] = z;
        const uint32_t q = (r * 2654435761u) >> 24;                /* (faint mostly: a cube) */
        M->star_lv[k] = (uint8_t)(70 + 185 * q * q / 255 * q / 255 / 255);
    }
}

/**
 * @brief The tables, allocated the first time.
 * @return false: no memory
 */
static bool mem_ok(void)
{
    if (!M && (M = calloc(1, sizeof(*M))) != NULL) {
        s_tex_made = false;
        make_stars();
    }
    return M != NULL;
}

/* (documented in saver_maze3d_core.h) */
void maze3d_free(void)
{
    free(M);
    M = NULL;
}

/* (documented in saver_maze3d_core.h) */
bool maze3d_start(uint32_t seed)
{
    if (!mem_ok()) {
        return false;
    }
    s_rng = seed ? seed : 0x1234567u;
    s_done = 0;
    s_clock = 0;
    new_maze();
    return true;
}

/**
 * @brief The next motion, at a cell: at the exit the walk up to its wall; else the right hand on the wall
 *        (right, ahead, left, back: the first open), turning first if that isn't ahead.
 */
static void decide(void)
{
    if (s_cx == s_ex && s_cy == s_ey) {
        s_way_out = s_ang;                          /* (space is placed round the way out: the planet off to its
                                                     * right, not in the doorway) */
        begin(PH_APPROACH, MAZE3D_STEP_MS, s_px + DX[s_dir] * APPROACH, s_py + DY[s_dir] * APPROACH, s_ang);
        return;
    }
    static const int ORDER[4] = {1, 0, 3, 2};   /* right, ahead, left, back */
    int d = s_dir;
    if (s_route_i < s_route_n) {                /* (led: to the next cell of the route) */
        const int to = M->route[s_route_i++];
        for (d = 0; d < 3 && (s_cx + DX[d] != to % s_n || s_cy + DY[d] != to / s_n); d++) {
        }
    } else {
        for (int k = 0; k < 4; k++) {
            d = (s_dir + ORDER[k]) % 4;
            if (is_open(s_cx, s_cy, d)) {
                break;
            }
        }
    }
    if (d != s_dir) {
        const int q = d == (s_dir + 1) % 4 ? 1 : d == (s_dir + 3) % 4 ? -1 : 2;
        s_dir = d;
        begin(PH_TURN, MAZE3D_TURN_MS * (q == 2 ? 2 : 1), s_px, s_py, s_ang + q * QUARTER);
        return;
    }
    s_cx += DX[d];
    s_cy += DY[d];
    begin(PH_MOVE, MAZE3D_STEP_MS, 2 * s_cx + 1.5f, 2 * s_cy + 1.5f, s_ang);
}

/* (documented in saver_maze3d_core.h) */
void maze3d_shortcut(void)
{
    if (!M) {
        return;
    }
    /* the way, back from the exit: each cell one nearer the start (place_exit()'s distances from it), then turned
     * round into the route; the walker, at the start, follows it from its next step */
    const int n = s_n;
    int c = s_ey * n + s_ex, len = M->dist[c];
    s_route_n = len > 0 ? len : 0;
    s_route_i = 0;
    while (len > 0) {
        M->route[--len] = (uint16_t)c;
        for (int d = 0; d < 4; d++) {
            const int nb = (c / n + DY[d]) * n + c % n + DX[d];
            if (is_open(c % n, c / n, d) && M->dist[nb] == M->dist[c] - 1) {
                c = nb;
                break;
            }
        }
    }
}

/* (documented in saver_maze3d_core.h) */
void maze3d_step(int ms)
{
    if (!M) {
        return;
    }
    s_clock += (uint32_t)(ms > 0 ? ms : 0);
    while (ms > 0) {
        if (s_fade_in < MAZE3D_FADE_MS) {
            s_fade_in = s_fade_in + ms < MAZE3D_FADE_MS ? s_fade_in + ms : MAZE3D_FADE_MS;
        }
        const int dt = s_len - s_t < ms ? s_len - s_t : ms;
        s_t += dt;
        ms -= dt;
        float u = s_len ? (float)s_t / s_len : 1.0f;
        if (s_phase == PH_TURN || s_phase == PH_APPROACH || s_phase == PH_DOOR || s_phase == PH_OUT) {
            u = u * u * (3 - 2 * u);            /* (eased in and out) */
        }
        s_px = s_from_x + (s_to_x - s_from_x) * u;
        s_py = s_from_y + (s_to_y - s_from_y) * u;
        s_ang = s_from_a + (s_to_a - s_from_a) * u;
        s_open = s_phase == PH_DOOR ? u : s_phase == PH_OUT ? 1.0f : s_open;
        if (s_phase == PH_SPACE) {              /* (floating: a slow look round to the right and back, a bob) */
            s_ang = s_way_out + SWAY * 0.5f * (1.0f - cosf(FULL_TURN * s_t / MAZE3D_SPACE_MS));
            s_pitch = BOB * sinf(FULL_TURN * (float)(s_t % BOB_MS) / BOB_MS);
        }
        s_bright = s_phase == PH_FADE_OUT ? 255 - 255 * s_t / (s_len ? s_len : 1) : 255 * s_fade_in / MAZE3D_FADE_MS;
        if (s_t < s_len) {
            continue;
        }
        if (s_phase == PH_FADE_OUT) {
            s_done++;
            new_maze();
        } else if (s_phase == PH_APPROACH) {
            begin(PH_DOOR, MAZE3D_DOOR_MS, s_px, s_py, s_ang);
        } else if (s_phase == PH_DOOR) {
            begin(PH_OUT, MAZE3D_OUT_MS, s_px + DX[s_dir] * OUT_STEP, s_py + DY[s_dir] * OUT_STEP, s_ang);
        } else if (s_phase == PH_OUT) {            /* (the gap fills the view: out in space) */
            s_space = true;
            begin(PH_SPACE, MAZE3D_SPACE_MS, s_px, s_py, s_ang);
        } else if (s_phase == PH_SPACE) {
            begin(PH_FADE_OUT, MAZE3D_FADE_MS, s_px, s_py, s_ang);
        } else if (s_phase == PH_TURN) {            /* (turned to the open way: on through it) */
            s_ang = fmodf(s_ang, FULL_TURN);
            s_cx += DX[s_dir];
            s_cy += DY[s_dir];
            begin(PH_MOVE, MAZE3D_STEP_MS, 2 * s_cx + 1.5f, 2 * s_cy + 1.5f, s_ang);
        } else {
            if (s_phase == PH_MOVE) {
                /* (a step done: its three blocks on the trail: into the cell
                                                         * reached, through the passage, out of the cell left) */
                for (int k = 0; k <= 2; k++) {
                    M->trail[(2 * s_cy + 1 - DY[s_dir] * k) * s_m + 2 * s_cx + 1 - DX[s_dir] * k] |=
                        (uint8_t)(1 << (s_dir + (k == 2 ? 4 : 0)));
                }
            }
            s_ang = fmodf(s_ang, FULL_TURN);     /* (kept small: turning only ever adds) */
            decide();
        }
    }
}

/* (documented in saver_maze3d_core.h) */
int maze3d_bright(void)
{
    return s_bright < 0 ? 0 : s_bright > 255 ? 255 : s_bright;
}

/**
 * @brief A colour between two, RGB565.
 * @param[in] a  from
 * @param[in] b  to
 * @param[in] u  0 (a) .. 256 (b)
 * @return it
 */
static uint16_t mix565(uint16_t a, uint16_t b, int u)
{
    const int r = (a >> 11) + (((b >> 11) - (a >> 11)) * u >> 8);
    const int g = (a >> 5 & 63) + (((b >> 5 & 63) - (a >> 5 & 63)) * u >> 8);
    const int bl = (a & 31) + (((b & 31) - (a & 31)) * u >> 8);
    return (uint16_t)(r << 11 | g << 5 | bl);
}


/**
 * @brief A panel's texel: the seam round it, its bevels, rivets, the face; and the glow strip if it has one.
 * @param[in] x  across the panel, 0..w-1
 * @param[in] y  down it, 0..h-1
 * @param[in] w  its width
 * @param[in] h  its height
 * @param[in] strip  it has the glowing strip
 * @return the material
 */
static int panel_texel(int x, int y, int w, int h, bool strip)
{
    if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
        return MAZE3D_SEAM;
    }
    if (x <= 2 || y <= 2) {                         /* (lit from above and the left) */
        return x > w - 4 || y > h - 4 ? MAZE3D_BEVEL_DARK : MAZE3D_BEVEL_LIGHT;
    }
    if (x >= w - 3 || y >= h - 3) {
        return MAZE3D_BEVEL_DARK;
    }
    const int rx = x < w / 2 ? x - 6 : w - 7 - x, ry = y < h / 2 ? y - 6 : h - 7 - y;
    if (rx >= 0 && rx <= 1 && ry >= 0 && ry <= 1) {
        return MAZE3D_RIVET;
    }
    if (strip && x >= 10 && x < w - 10) {
        const int mid = h / 2 + 2;                  /* (a little below the middle) */
        if (y == mid || y == mid + 1) {
            return MAZE3D_GLOW;
        }
        if (y == mid - 1 || y == mid + 2) {
            return MAZE3D_GLOW_EDGE;
        }
    }
    return y > h * 2 / 3 ? MAZE3D_FACE_LOW : MAZE3D_FACE;
}

/** @brief Makes the wall texture (once): an upper panel, and a lower one with the glowing strip. */
static void make_texture(void)
{
    if (s_tex_made) {
        return;
    }
    const int half = MAZE3D_TEX / 2;
    for (int u = 0; u < MAZE3D_TEX; u++) {
        for (int v = 0; v < MAZE3D_TEX; v++) {
            M->tex[u][v] = (uint8_t)(v < half ? panel_texel(u, v, MAZE3D_TEX, half, false)
                                     : panel_texel(u, v - half, MAZE3D_TEX, MAZE3D_TEX - half, true));
        }
    }
    memset(M->flat_col, MAZE3D_FACE, sizeof M->flat_col);
    memset(M->seam_col, MAZE3D_SEAM, sizeof M->seam_col);
    s_tex_made = true;
}

/* (documented in saver_maze3d_core.h) */
int maze3d_texel(int u, int v)
{
    if (!mem_ok()) {
        return MAZE3D_FACE;
    }
    make_texture();
    return M->tex[u & (MAZE3D_TEX - 1)][v & (MAZE3D_TEX - 1)];
}

/**
 * @brief Whether a point is in a footprint (some a third of a block long): the ball, the big toe ahead of it
 *        on the inner side, and apart from them the smaller heel; each an ellipse.
 * @param[in] a  ahead of the print's middle, blocks
 * @param[in] b  toward the inner side (the other foot's)
 * @return true if so
 */
static bool is_in_print(float a, float b)
{
    const float ba = (a - 0.03f) * (1.0f / 0.085f), bb = b * (1.0f / 0.048f);
    const float ta = (a - 0.14f) * (1.0f / 0.027f), tb = (b - 0.02f) * (1.0f / 0.024f);
    const float ha = (a + 0.12f) * (1.0f / 0.045f), hb = b * (1.0f / 0.04f);
    return ba * ba + bb * bb <= 1.0f || ta * ta + tb * tb <= 1.0f || ha * ha + hb * hb <= 1.0f;
}

/**
 * @brief A hash of two numbers (lowbias32 on their mix): the lamps' faults and flicker.
 * @param[in] a  one
 * @param[in] b  the other
 * @return 32 well-mixed bits
 */
static uint32_t hash2(uint32_t a, uint32_t b)
{
    uint32_t x = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

/* (documented in saver_maze3d_core.h) */
int maze3d_lamp(int x, int y)
{
    const uint32_t h = hash2(s_lamp_seed, (uint32_t)(y * MAZE3D_MAP_MAX + x));
    const uint32_t kind = h % 100;
    if (kind < LAMP_DEAD) {
        return 0;
    }
    if (kind >= LAMP_DEAD + LAMP_FAULTY) {
        return 256;
    }
    if (hash2(h, s_clock / FLICK_SPAN) % 100 >= FLICK_ODDS) {
        return 256;                                 /* (a faulty lamp between fits: steady) */
    }
    const uint32_t f = hash2(h ^ 0x51u, s_clock / FLICK_MS) % 8;   /* (in a fit: mostly off, some dim, a few on) */
    return f < 4 ? 0 : f < 6 ? 70 : 256;
}

/**
 * @brief Draws one footprint on the floor: its box on the screen found by projecting it, then each pixel pair
 *        in the box that shows floor cast back to the floor and tested (the walls before it are left alone).
 * @param[in,out] px  the picture
 * @param[in] stride  pixels a row
 * @param[in] rays  the rays (pixel pairs) a row
 * @param[in] h  rows
 * @param[in] wx  the print's middle, blocks
 * @param[in] wy
 * @param[in] fx  its toes' way (a unit vector)
 * @param[in] fy
 * @param[in] inner  the inner side: 1 to the right of the toes' way (a left foot), -1 to the left
 * @param[in] inv_det  the camera's inverse determinant
 * @param[in] dir_x  the view's direction
 * @param[in] dir_y
 * @param[in] pl_x  the camera plane
 * @param[in] pl_y
 * @param[in] top  each ray's wall: first row
 * @param[in] span  its rows less one
 * @param[in] ray_x  each ray's direction
 * @param[in] ray_y
 * @param[in] row_bg  each row's floor colour
 * @param[in] ink  the prints' colour
 */
static void draw_print(uint16_t *px, int stride, int rays, int h, float wx, float wy, float fx, float fy,
                       float inner, float inv_det, float dir_x, float dir_y, float pl_x, float pl_y, const int32_t *top,
                       const uint32_t *span, const float *ray_x, const float *ray_y, const uint16_t *row_bg,
                       uint16_t ink)
{
    const float rx = wx - s_px, ry = wy - s_py;
    const float tx = inv_det * (dir_y * rx - dir_x * ry);   /* across the view (the plane's lengths) */
    const float ty = inv_det * (-pl_y * rx + pl_x * ry);    /* ahead */
    const float near = ty - PRINT_R, far = ty + PRINT_R;
    if (near < 0.5f || far > PRINT_DIST + PRINT_R) {
        return;                                           /* (under the view, or faded out) */
    }
    int y0 = (int)(h / 2 + h / (2 * far)), y1 = (int)(h / 2 + h / (2 * near)) + 1;
    y0 = y0 <= h / 2 ? h / 2 + 1 : y0;
    y1 = y1 > h - 1 ? h - 1 : y1;
    const float mid = rays * 0.5f * (1.0f + tx / ty), half = rays * 0.5f * (PRINT_R / PLANE) / near + 1.0f;
    int i0 = (int)(mid - half), i1 = (int)(mid + half);
    i0 = i0 < 0 ? 0 : i0;
    i1 = i1 > rays - 1 ? rays - 1 : i1;
    for (int y = y0; y <= y1; y++) {
        const float rd = (float)h / (2 * y - h);            /* the floor's distance at this row */
        const int alpha = (int)(PRINT_ALPHA * (1.0f - rd / PRINT_DIST));
        if (alpha <= 0) {
            continue;
        }
        const uint16_t col = mix565(row_bg[y], ink, alpha);
        const float lx0 = s_px - wx, ly0 = s_py - wy;
        for (int i = i0; i <= i1; i++) {
            if (y <= top[i] + (int32_t)span[i]) {
                continue;                                   /* (a wall, not the floor) */
            }
            const float lx = lx0 + rd * ray_x[i], ly = ly0 + rd * ray_y[i];
            if (is_in_print(lx * fx + ly * fy, inner * (-lx * fy + ly * fx))) {
                uint16_t *p = px + y * stride + 2 * i;
                p[0] = p[1] = col;
            }
        }
    }
}

/**
 * @brief Draws one ceiling light and its pool: its box on the screen found by projecting it, each row of the box
 *        on the ceiling, and its mirror row on the floor, cast back to the ceiling and floor and shaded (the
 *        walls before them left alone). Before the footprints: the pool is mixed into the bare floor.
 * @param[in,out] px  the picture
 * @param[in] stride  pixels a row
 * @param[in] rays  the rays (pixel pairs) a row
 * @param[in] h  rows
 * @param[in] wx  the light's middle, blocks
 * @param[in] wy
 * @param[in] inv_det  the camera's inverse determinant
 * @param[in] dir_x  the view's direction
 * @param[in] dir_y
 * @param[in] pl_x  the camera plane
 * @param[in] pl_y
 * @param[in] top  each ray's wall: first row
 * @param[in] span  its rows less one
 * @param[in] ray_x  each ray's direction
 * @param[in] ray_y
 * @param[in] row_bg  each row's ceiling or floor colour
 * @param[in] c  the colours (light, fixture)
 * @param[in] level  how bright it is now, 0 (dark: only its frame and dark glass) .. 256 (maze3d_lamp())
 */
static void draw_light(uint16_t *px, int stride, int rays, int h, float wx, float wy, float inv_det, float dir_x,
                       float dir_y, float pl_x, float pl_y, const int32_t *top, const uint32_t *span,
                       const float *ray_x, const float *ray_y, const uint16_t *row_bg, const maze3d_colours_t *c,
                       int level)
{
    const float rx = wx - s_px, ry = wy - s_py;
    const float tx = inv_det * (dir_y * rx - dir_x * ry);
    const float ty = inv_det * (-pl_y * rx + pl_x * ry);
    const float reach = LIGHT_POOL > LIGHT_HALO ? LIGHT_POOL : LIGHT_HALO;
    float near = ty - reach;
    const float far = ty + reach;
    if (far < 0.9f || near > LIGHT_DIST) {
        return;                                           /* (over or behind the walker, or faded out) */
    }
    int i0 = 0, i1 = rays - 1;
    if (near > 0.3f) {                                  /* (all ahead: its box across) */
        const float mid = rays * 0.5f * (1.0f + tx / ty), half = rays * 0.5f * (reach / PLANE) / near + 1.0f;
        i0 = mid - half < 0 ? 0 : (int)(mid - half);
        i1 = mid + half > rays - 1 ? rays - 1 : (int)(mid + half);
    } else {
        near = 0.3f;
    }
    if (i0 > i1) {
        return;
    }
    int y0 = (int)(h / 2 - h / (2 * near)), y1 = (int)(h / 2 - h / (2 * far)) + 1;   /* (its ceiling rows) */
    y0 = y0 < 0 ? 0 : y0;
    y1 = y1 > h / 2 - 1 ? h / 2 - 1 : y1;
    const float lx0 = s_px - wx, ly0 = s_py - wy;
    for (int y = y0; y <= y1; y++) {
        const float rd = (float)h / (h - 2 * y);            /* the ceiling's distance at this row (and the floor's at
                                                               its mirror) */
        if (rd > LIGHT_DIST) {
            continue;
        }
        const float fog = 1.0f - rd / LIGHT_DIST;
        const int yf = h - 1 - y;
        const uint16_t rim = mix565(row_bg[y], c->fixture, (int)(256 * fog));
        const uint16_t core = mix565(rim, c->light, (int)(256 * (0.45f + 0.55f * fog)) * level >> 8);   /* (off: the
                                                               frame's colour, dark glass) */
        uint16_t halo[LEVELS + 1], pool[LEVELS + 1];
        for (int k = 0; k <= LEVELS; k++) {
            halo[k] = mix565(row_bg[y], c->light, (int)(HALO_ALPHA * fog * k / LEVELS) * level >> 8);
            pool[k] = mix565(row_bg[yf], c->light, (int)(POOL_ALPHA * fog * k / LEVELS) * level >> 8);
        }
        /* (the row is a straight line on the ceiling, A + cam B: only where it's in reach, |A + cam B| < reach) */
        const float ax0 = lx0 + rd * dir_x, ay0 = ly0 + rd * dir_y, bx0 = rd * pl_x, by0 = rd * pl_y;
        const float qa = bx0 * bx0 + by0 * by0, qb = ax0 * bx0 + ay0 * by0;
        const float disc = qb * qb - qa * (ax0 * ax0 + ay0 * ay0 - reach * reach);
        if (disc <= 0) {
            continue;
        }
        const float root = sqrtf(disc), cam0 = (-qb - root) / qa, cam1 = (-qb + root) / qa;
        const float f0 = (cam0 + 1.0f) * rays * 0.5f - 0.5f, f1 = (cam1 + 1.0f) * rays * 0.5f - 0.5f;
        const int j0 = f0 < i0 ? i0 : (int)f0, j1 = f1 > i1 ? i1 : (int)f1 + 1 > i1 ? i1 : (int)f1 + 1;
        uint16_t *crow = px + y * stride, *frow = px + yf * stride;
        for (int i = j0; i <= j1; i++) {
            const float lx = lx0 + rd * ray_x[i], ly = ly0 + rd * ray_y[i];
            const float r2 = lx * lx + ly * ly;
            if (y < top[i]) {                               /* the ceiling */
                const float ax = fabsf(lx), ay = fabsf(ly), sq = ax > ay ? ax : ay;
                uint16_t col = 0;
                bool hit = true;
                if (sq < LIGHT_CORE) {
                    col = core;
                } else if (sq < LIGHT_RIM) {
                    col = rim;
                } else if (level && r2 < LIGHT_HALO * LIGHT_HALO) {
                    col = halo[(int)(LEVELS * (1.0f - r2 * (1.0f / (LIGHT_HALO * LIGHT_HALO))))];
                } else {
                    hit = false;
                }
                if (hit) {
                    crow[2 * i] = crow[2 * i + 1] = col;
                }
            }
            if (level && yf > top[i] + (int32_t)span[i] && r2 < LIGHT_POOL * LIGHT_POOL) {   /* the floor */
                frow[2 * i] = frow[2 * i + 1] = pool[(int)(LEVELS * (1.0f - r2 * (1.0f / (LIGHT_POOL * LIGHT_POOL))))];
            }
        }
    }
}

/**
 * @brief Space: the stars and the planet, where the picture shows space: all of it (out there), or the doors'
 *        gap (each ray with hole[] set, its wall rows; already black). The stars are directions only (at no
 *        distance), so the gap shows the same sky as out there; projected like the walls (so they line up).
 * @param[in,out] px  the picture
 * @param[in] stride  pixels a row
 * @param[in] w  its width, px (even)
 * @param[in] h  its height
 * @param[in] all  all of it is space
 * @param[in] c  the colours (star, planet, planet_band, air)
 */
static void space_draw(uint16_t *px, int stride, int w, int h, bool all, const maze3d_colours_t *c)
{
    const float ca = cosf(s_ang), sa = sinf(s_ang), cp = cosf(s_pitch), sp = sinf(s_pitch);
    const float f[3] = {cp * ca, cp * sa, sp}, r[3] = {-sa, ca, 0.0f}, u[3] = {-sp * ca, -sp * sa, cp};
    const float fx = w * 0.5f / PLANE, fy = (float)h;      /* px per unit across, and up (as the walls) */
    const int32_t *const top = M->top;
    const uint32_t *const span = M->span;
    const uint8_t *const hole = M->hole;
#define SEEN(x, y) (all || (hole[(x) >> 1] && (y) >= top[(x) >> 1] && (uint32_t)((y) - top[(x) >> 1]) <= span[(x) >> 1]))
    /* the planet: a sphere off to the right of the way out, a little below, lit from the left and above */
    const float pa = s_way_out + PLANET_AZ, pe = -0.12f;
    const float P[3] = {cosf(pe) * cosf(pa), cosf(pe) * sinf(pa), sinf(pe)};
    const float la = s_way_out + PLANET_AZ - 1.6f, le = 0.35f;
    const float L[3] = {cosf(le) * cosf(la), cosf(le) * sinf(la), sinf(le)};
    const float pz = P[0] * f[0] + P[1] * f[1] + P[2] * f[2];
    float pcx = 0, pcy = 0, rad = 0;
    if (pz > 0.2f) {
        pcx = w * 0.5f + fx * (P[0] * r[0] + P[1] * r[1] + P[2] * r[2]) / pz;
        pcy = h * 0.5f - fy * (P[0] * u[0] + P[1] * u[1] + P[2] * u[2]) / pz;
        rad = fx * tanf(PLANET_R) / pz;
        /* the light in the view's terms (right, up, ahead), and the bands across its face, a table */
        const float lr = L[0] * r[0] + L[1] * r[1] + L[2] * r[2], lu = L[0] * u[0] + L[1] * u[1] + L[2] * u[2];
        const float lf = L[0] * f[0] + L[1] * f[1] + L[2] * f[2];
        uint16_t band[BANDS];
        for (int k = 0; k < BANDS; k++) {
            const float t = (float)k / (BANDS - 1) * 2.0f - 1.0f;
            const float v = 0.5f + 0.5f * sinf(t * 9.0f + 0.6f * sinf(t * 23.0f));
            band[k] = mix565(c->planet, c->planet_band, (int)(v * 200));
        }
        const float halo = 1.12f;                           /* (the air's glow, past its edge) */
        int y0 = (int)(pcy - rad * halo), y1 = (int)(pcy + rad * halo) + 1, x0 = ((int)(pcx - rad * halo)) & ~1;
        int x1 = (int)(pcx + rad * halo) + 1;
        y0 = y0 < 0 ? 0 : y0;
        y1 = y1 > h - 1 ? h - 1 : y1;
        x0 = x0 < 0 ? 0 : x0;
        x1 = x1 > w - 2 ? w - 2 : x1;
        const float inv = 1.0f / rad;
        for (int y = y0; y <= y1; y++) {
            const float ny = (pcy - y) * inv;
            uint16_t *row = px + y * stride;
            for (int x = x0; x <= x1; x += 2) {
                if (!SEEN(x, y)) {
                    continue;
                }
                const float nx = (x + 1 - pcx) * inv, rr = nx * nx + ny * ny;
                if (rr >= halo * halo) {
                    continue;
                }
                uint16_t col;
                if (rr < 1.0f) {                            /* its face: bands, lit, the air at its rim */
                    const float nz = sqrtf(1.0f - rr);
                    float lit = nx * lr + ny * lu - nz * lf;
                    lit = lit < 0 ? 0 : lit;
                    int k = (int)((ny * 0.92f + nx * 0.38f + 1.0f) * 0.5f * (BANDS - 1));
                    k = k < 0 ? 0 : k > BANDS - 1 ? BANDS - 1 : k;
                    col = mix565(0, band[k], (int)(256 * (0.05f + 0.95f * lit)));
                    if (rr > 0.75f) {
                        col = mix565(col, c->air, (int)((rr - 0.75f) * 4.0f * 140 * (0.25f + 0.75f * lit)));
                    }
                } else {                                    /* the glow beyond it, fading out */
                    const float g = 1.0f - (sqrtf(rr) - 1.0f) / (halo - 1.0f);
                    col = mix565(row[x], c->air, (int)(g * g * 110));
                }
                row[x] = row[x + 1] = col;
            }
        }
    }
    /* the stars: each projected (in front only); not over the planet */
    for (int k = 0; k < STARS; k++) {
        const float *d = M->star[k];
        const float z = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
        if (z < 0.3f) {
            continue;
        }
        const int x = (int)(w * 0.5f + fx * (d[0] * r[0] + d[1] * r[1] + d[2] * r[2]) / z);
        const int y = (int)(h * 0.5f - fy * (d[0] * u[0] + d[1] * u[1] + d[2] * u[2]) / z);
        if (x < 0 || x > w - 2 || y < 0 || y > h - 2 || !SEEN(x, y) || !SEEN(x + 1, y + 1)) {
            continue;
        }
        if (rad > 0 && (x - pcx) * (x - pcx) + (y - pcy) * (y - pcy) < rad * rad * 1.1f) {
            continue;
        }
        const int lv = M->star_lv[k];
        const uint16_t col = mix565(0, c->star, lv);
        px[y * stride + x] = col;
        if (lv > 170) {                                     /* (a bright one: bigger) */
            px[y * stride + x + 1] = px[(y + 1) * stride + x] = px[(y + 1) * stride + x + 1] = col;
        }
    }
#undef SEEN
}

/* (documented in saver_maze3d_core.h) */
void maze3d_draw(uint16_t *px, int stride, int w, int h, const maze3d_colours_t *c)
{
    /* a ray each two columns (each a pixel pair, written as one 32-bit word); a row at a time */
    static uint32_t line[DRAW_W_MAX / 2];                  /* a row built here (internal RAM), then copied */
    if (!M) {
        return;
    }
    int32_t *const top = M->top, *const v0 = M->v0, *const dv = M->dv;   /* (the tables: mem_t) */
    uint32_t *const span = M->span;
    const uint8_t **const col = M->col;
    const uint16_t **const pal = M->pal;
    uint16_t *const row_bg = M->row_bg;
    float *const ray_x = M->ray_x, *const ray_y = M->ray_y;
    make_texture();
    w = (w > DRAW_W_MAX ? DRAW_W_MAX : w) & ~1;
    h = h > DRAW_H_MAX ? DRAW_H_MAX : h;
    if (s_space) {                                          /* out there: only space */
        for (int y = 0; y < h; y++) {
            memset(px + y * stride, 0, (size_t)w * sizeof(uint16_t));
        }
        space_draw(px, stride, w, h, true, c);
        return;
    }
    static const uint16_t BLACK[MAZE3D_MATS] = {0};        /* (the doors' gap: black, the stars on it after) */
    bool gap = false;
    const int rays = w / 2;
    const float dir_x = cosf(s_ang), dir_y = sinf(s_ang);
    const float pl_x = -dir_y * PLANE, pl_y = dir_x * PLANE;
    for (int i = 0; i < rays; i++) {
        const float cam = 2.0f * (i + 0.5f) / rays - 1.0f;
        const float rx = dir_x + pl_x * cam, ry = dir_y + pl_y * cam;
        ray_x[i] = rx;
        ray_y[i] = ry;
        int mx = (int)s_px, my = (int)s_py;
        const float ddx = rx == 0 ? 1e30f : fabsf(1.0f / rx), ddy = ry == 0 ? 1e30f : fabsf(1.0f / ry);
        const int stx = rx < 0 ? -1 : 1, sty = ry < 0 ? -1 : 1;
        float sdx = rx < 0 ? (s_px - mx) * ddx : (mx + 1.0f - s_px) * ddx;
        float sdy = ry < 0 ? (s_py - my) * ddy : (my + 1.0f - s_py) * ddy;
        int side = 0, block = MAZE3D_WALL;
        for (int k = 0; k < 4 * MAZE3D_MAP_MAX; k++) {
            if (sdx < sdy) {
                sdx += ddx;
                mx += stx;
                side = 0;
            } else {
                sdy += ddy;
                my += sty;
                side = 1;
            }
            const bool on = mx >= 0 && my >= 0 && mx < s_m && my < s_m;
            block = on ? *at(mx, my) : MAZE3D_WALL;
            if (on && (sdx < sdy ? sdx - ddx : sdy - ddy) < FOG_DIST) {
                M->seen[my * s_m + mx] = 1;                 /* (seen: the minimap) */
            }
            if (block != MAZE3D_OPEN) {
                break;
            }
        }
        float dist = side == 0 ? sdx - ddx : sdy - ddy;
        dist = dist < 0.05f ? 0.05f : dist;
        float wall_u = side == 0 ? s_py + dist * ry : s_px + dist * rx;   /* where along the block it's hit */
        wall_u -= floorf(wall_u);
        if ((side == 0 && rx < 0) || (side == 1 && ry > 0)) {
            wall_u = 1.0f - wall_u;                         /* (each face seen the same way round) */
        }
        M->hole[i] = 0;
        bool seam = false;
        if (block == MAZE3D_EXIT) {                         /* the doors sliding apart, each into its side */
            const float hw = HOLE_W * s_open;
            if (s_open > 0 && fabsf(wall_u - 0.5f) < hw) {
                M->hole[i] = 1;
                gap = true;
            } else {
                wall_u += wall_u < 0.5f ? hw : -hw;
                seam = fabsf(wall_u - 0.5f) < DOOR_SEAM;    /* (each door's meeting edge) */
            }
        }
        const float line_h = h / dist;                     /* px a block tall */
        const float wall_top = h / 2 - line_h / 2;
        int t = (int)wall_top, b = (int)(h / 2 + line_h / 2);
        t = t < 0 ? 0 : t;
        b = b > h - 1 ? h - 1 : b;
        top[i] = t;
        span[i] = (uint32_t)(b - t);
        int shade = (int)(dist * (MAZE3D_SHADES / FOG_DIST));
        shade = shade >= MAZE3D_SHADES ? MAZE3D_SHADES - 1 : shade;
        pal[i] = M->hole[i] ? BLACK : block == MAZE3D_EXIT ? c->exit[shade] : c->wall[side][shade];
        if (line_h < MAZE3D_FLAT_PX || M->hole[i] || seam) {
            col[i] = seam ? M->seam_col : M->flat_col;
            dv[i] = v0[i] = 0;
            continue;
        }
        int u = (int)(wall_u * MAZE3D_TEX);
        u = u >= MAZE3D_TEX ? MAZE3D_TEX - 1 : u;
        col[i] = M->tex[u];
        dv[i] = (int32_t)(MAZE3D_TEX * 65536.0f / line_h);
        v0[i] = (int32_t)(-wall_top * dv[i]);
    }
    for (int y = 0; y < h; y++) {                           /* the ceiling and floor gradients */
        if (y < h / 2) {
            row_bg[y] = mix565(c->sky_top, c->sky_mid, y * 256 / (h / 2));
        } else {
            row_bg[y] = mix565(c->floor_mid, c->floor_bottom, (y - h / 2) * 256 / (h - h / 2));
        }
    }
    for (int y = 0; y < h; y++) {                           /* the rows: built in line, copied once */
        const uint32_t bg = (uint32_t)row_bg[y] * 0x10001u;
        for (int i = 0; i < rays; i++) {
            /* (the row wrapped, not clamped: the texture's first and last rows are both seam) */
            line[i] = (uint32_t)(y - top[i]) > span[i]
                      ? bg
                      : (uint32_t)pal[i][col[i][((v0[i] + y * dv[i]) >> 16) & (MAZE3D_TEX - 1)]] * 0x10001u;
        }
        memcpy(px + y * stride, line, (size_t)w * sizeof(uint16_t));
    }
    const float inv_det = 1.0f / (pl_x * dir_y - dir_x * pl_y);
    /* the lights: one over each cell near enough */
    const int lr = (int)LIGHT_DIST + 1;
    for (int by = ((int)s_py - lr) | 1; by <= (int)s_py + lr; by += 2) {
        for (int bx = ((int)s_px - lr) | 1; bx <= (int)s_px + lr; bx += 2) {
            if (bx > 0 && by > 0 && bx < s_m && by < s_m && *at(bx, by) == MAZE3D_OPEN) {
                draw_light(px, stride, rays, h, bx + 0.5f, by + 0.5f, inv_det, dir_x, dir_y, pl_x, pl_y, top, span,
                           ray_x, ray_y, row_bg, c, maze3d_lamp(bx, by));
            }
        }
    }
    /* the trail: each footprint near enough projected, its screen box cast onto the floor (on top). A passage
     * has both feet of each way walked through it; a cell the back foot of each way in and the front foot of
     * each way out, so a turn there bends round the corner (and a straight pass is both feet, as in a passage) */
    const int reach = (int)PRINT_DIST + 1;
    for (int by = (int)s_py - reach; by <= (int)s_py + reach; by++) {
        for (int bx = (int)s_px - reach; bx <= (int)s_px + reach; bx++) {
            const int ways = !M || bx < 0 || by < 0 || bx >= s_m || by >= s_m ? 0 : M->trail[by * s_m + bx];
            const bool cell = bx & by & 1;
            for (int d = 0; ways && d < 4; d++) {
                const bool in = ways >> d & 1, out = ways >> (d + 4) & 1;
                if (!in && !out) {
                    continue;
                }
                const float fx = (float)DX[d], fy = (float)DY[d], sx = -fy, sy = fx;   /* ahead, and to the right */
                for (int foot = 0; foot < 2; foot++) {
                    if (cell && !(foot ? out : in)) {
                        continue;                           /* (the back foot: in; the front one: out) */
                    }
                    const float along = foot ? 0.25f : -0.25f, aside = TRAIL_SIDE + (foot ? PRINT_GAP : -PRINT_GAP);
                    const float wx = bx + 0.5f + fx * along + sx * aside, wy = by + 0.5f + fy * along + sy * aside;
                    draw_print(px, stride, rays, h, wx, wy, fx, fy, foot ? -1.0f : 1.0f, inv_det, dir_x, dir_y, pl_x, pl_y, top, span,
                               ray_x, ray_y, row_bg, c->print);
                }
            }
        }
    }
    if (gap) {
        space_draw(px, stride, w, h, false, c);             /* (through the doors' gap) */
    }
}

/* (documented in saver_maze3d_core.h) */
int maze3d_cells(void)
{
    return s_n;
}

/* (documented in saver_maze3d_core.h) */
int maze3d_block(int x, int y)
{
    return !M || x < 0 || y < 0 || x >= s_m || y >= s_m ? MAZE3D_WALL : *at(x, y);
}

/* (documented in saver_maze3d_core.h) */
void maze3d_ends(int *sx, int *sy, int *ex, int *ey)
{
    *sx = s_sx;
    *sy = s_sy;
    *ex = s_ex;
    *ey = s_ey;
}

/* (documented in saver_maze3d_core.h) */
void maze3d_walker(int *x, int *y)
{
    if (s_phase == PH_MOVE) {                   /* (the cell it's leaving) */
        *x = s_cx - DX[s_dir];
        *y = s_cy - DY[s_dir];
    } else {
        *x = s_cx;
        *y = s_cy;
    }
}

/* (documented in saver_maze3d_core.h) */
int maze3d_trail(int x, int y)
{
    const int b = !M || x < 0 || y < 0 || x >= s_m || y >= s_m ? 0 : M->trail[y * s_m + x];
    return (b | b >> 4) & 15;                       /* (into a cell or out of it: walked that way) */
}

/* (documented in saver_maze3d_core.h) */
bool is_maze3d_in_space(void)
{
    return s_space;
}

/* (documented in saver_maze3d_core.h) */
float maze3d_doors(void)
{
    return s_open;
}

/* (documented in saver_maze3d_core.h) */
int maze3d_done(void)
{
    return s_done;
}

/* (documented in saver_maze3d_core.h) */
bool is_maze3d_seen(int x, int y)
{
    return M && x >= 0 && y >= 0 && x < s_m && y < s_m && M->seen[y * s_m + x];
}

/**
 * @brief A filled square on the picture, clipped to it.
 * @param[in,out] px  the picture
 * @param[in] stride  its pixels a row
 * @param[in] x  the square's left
 * @param[in] y  its top
 * @param[in] s  its side
 * @param[in] colour  RGB565
 */
static void mini_square(uint16_t *px, int stride, int x, int y, int s, uint16_t colour)
{
    for (int j = 0; j < s; j++) {
        for (int i = 0; i < s; i++) {
            if (x + i >= 0 && y + j >= 0 && x + i < stride) {
                px[(y + j) * stride + x + i] = colour;
            }
        }
    }
}

/* (documented in saver_maze3d_core.h) */
void maze3d_minimap(uint16_t *px, int stride, int x0, int y0, int size, const maze3d_colours_t *c)
{
    if (!M || s_space || s_m <= 0) {
        return;
    }
    const int k = size / s_m < 2 ? 2 : size / s_m, side = k * s_m, pad = k + 4;
    for (int y = y0 - pad; y < y0 + side + pad; y++) {      /* the square, darkened (the maze shows through) */
        uint16_t *row = px + y * stride;
        for (int x = x0 - pad; x < x0 + side + pad; x++) {
            row[x] = mix565(row[x], 0, 150);
        }
    }
    for (int by = 0; by < s_m; by++) {
        for (int bx = 0; bx < s_m; bx++) {
            if (!M->seen[by * s_m + bx]) {
                continue;
            }
            const int b = M->map[by * s_m + bx];
            const uint16_t col = b == MAZE3D_EXIT ? c->mini_exit
                                 : b == MAZE3D_WALL ? c->mini_wall
                                 : M->trail[by * s_m + bx] ? c->mini_trail
                                 : c->mini_floor;
            mini_square(px, stride, x0 + bx * k, y0 + by * k, k, col);
        }
    }
    /* the walker: a dot, and a tick the way it faces */
    const float wx = x0 + s_px * k, wy = y0 + s_py * k, dx = cosf(s_ang), dy = sinf(s_ang);
    const int r = k < 3 ? 3 : k;
    for (int j = -r; j <= r; j++) {
        for (int i = -r; i <= r; i++) {
            if (i * i + j * j <= r * r) {
                px[((int)wy + j) * stride + (int)wx + i] = c->mini_me;
            }
        }
    }
    for (float t = r; t <= 2.4f * r; t += 0.5f) {
        mini_square(px, stride, (int)(wx + dx * t) - 1, (int)(wy + dy * t) - 1, 3, c->mini_me);
    }
}
