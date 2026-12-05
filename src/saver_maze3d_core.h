/**
 * @file saver_maze3d_core.h
 * @ingroup saver_maze3d_core
 * @brief A walk through a random 3D maze, for the screen saver, without LVGL (drawn by ui_saver_maze3d.c).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_maze3d_core 3D maze core
 * @ingroup ui_sudoku
 * @brief A random maze of MAZE3D_MIN..MAZE3D_MAX cells a side, walked through at eye level. Each maze is made
 *        anew: half the time by a recursive backtracker (long winding corridors), half by Prim's method (many
 *        short branches), both "perfect" (exactly one way between any two cells). The walk starts at a random
 *        cell; the exit is the dead end farthest from it (a breadth-first search), its end wall glowing. The
 *        walker keeps its right hand on the wall, which in a perfect maze always reaches the exit (often by way
 *        of dead ends), stepping from cell to cell and turning with eased motion. The maze is a space ship:
 *        at the exit the glowing wall is a pair of airlock doors, which slide apart on space, and the walker
 *        walks out and floats there for MAZE3D_SPACE_MS (the stars round it, a planet off to the right of the
 *        way out drifting into view as it slowly looks round and bobs); then the picture fades out and the next
 *        maze fades in. The stars are directions only (maze3d_draw()'s space: at no distance), so the doors' gap
 *        shows the same sky the walker floats in, and walking out is seamless.
 * A minimap (maze3d_minimap()) shows the maze as far as the walker has seen it: maze3d_draw() marks every
 * block its rays cross or stop at within the fog, so the map fills in as corridors come into view; the walked way
 * is lit on it, the exit glows on it once seen, and the walker is a dot with a tick the way it faces.
 * The maze is kept as a map of blocks (MAZE3D_MAP(n) a side: cells on odd squares, walls whole blocks between),
 * and drawn by casting a ray per two screen columns (maze3d_draw()): each wall slice textured with panels
 * (maze3d_texel(): the texture's column where the ray hits, stepped down the slice), shaded by its distance
 * (fading into the dark) and by which way it faces; far walls flat; the ceiling and floor in gradients. The
 * blocks walked keep a trail (maze3d_trail()): footprints on the floor, toes the way it went, each way on its
 * own side of the corridor (a corridor walked there and back shows both), so the walk's choices can be read:
 * the right hand turns it back from dead ends, and the prints show where it has been. A light hangs over each
 * cell: a glowing square in a frame on the ceiling, a halo round it and a pool of light on the floor below
 * (the ceiling and floor are mirror images, cast together). Not every lamp works (maze3d_lamp()): a few are dead,
 * and some more are faulty and now and then flicker in fits, off, dim and on again, their pools with them.
 * @{
 */

#define MAZE3D_MIN      20                    /**< the smallest maze, cells a side */
#define MAZE3D_MAX      30                   /**< the largest */
#define MAZE3D_MAP(n)   (2 * (n) + 1)         /**< its block map's side */
#define MAZE3D_MAP_MAX  MAZE3D_MAP(MAZE3D_MAX) /**< the largest map */
#define MAZE3D_SHADES   64                    /**< wall shades by distance (0 nearest) */
#define MAZE3D_STEP_MS  900                   /**< a step from one cell to the next, ms */
#define MAZE3D_TURN_MS  1000                  /**< a quarter turn, ms */
#define MAZE3D_FADE_MS  1500                  /**< the fade out after space, and in at a new maze, ms */
#define MAZE3D_DOOR_MS  2500                  /**< the exit's doors sliding apart, ms */
#define MAZE3D_OUT_MS   2500                  /**< the walk out through them, ms */
#define MAZE3D_SPACE_MS 120000u               /**< floating in space, ms (then the next maze) */
#define MAZE3D_TEX      64                    /**< the wall texture's side, texels (a block's face) */
#define MAZE3D_FLAT_PX  72                    /**< a wall less tall than this, px, is drawn flat (far: no texture seen) */

/** @brief A block of the map. */
typedef enum {
    MAZE3D_OPEN = 0,                          /**< a cell or a passage */
    MAZE3D_WALL,                              /**< a wall */
    MAZE3D_EXIT,                              /**< the exit's glowing wall */
} maze3d_block_t;

/** @brief The wall panels' materials: what each texel of the texture is (maze3d_texel()). */
typedef enum {
    MAZE3D_SEAM = 0,                          /**< the dark seam between panels */
    MAZE3D_BEVEL_DARK,                        /**< a panel's bevel facing down or right, in shadow */
    MAZE3D_FACE,                              /**< a panel's face (far walls are drawn all in it) */
    MAZE3D_FACE_LOW,                          /**< its lower part, a little darker */
    MAZE3D_BEVEL_LIGHT,                       /**< a bevel facing up or left, catching the light */
    MAZE3D_GLOW,                              /**< the glowing strip */
    MAZE3D_GLOW_EDGE,                         /**< the strip's soft edge */
    MAZE3D_RIVET,                             /**< a rivet in a panel's corner */
    MAZE3D_MATS                               /**< how many */
} maze3d_mat_t;

/** @brief The colours maze3d_draw() paints with, RGB565 (the caller fades them and fogs them by distance). */
typedef struct {
    uint16_t wall[2][MAZE3D_SHADES][MAZE3D_MATS];   /**< walls facing east-west [0] and north-south [1]: each
                                                         shade (near to far), each material */
    uint16_t exit[MAZE3D_SHADES][MAZE3D_MATS];      /**< the exit's wall, the same way */
    uint16_t sky_top;                         /**< the ceiling at the top of the screen */
    uint16_t sky_mid;                         /**< and at the horizon */
    uint16_t floor_mid;                       /**< the floor at the horizon */
    uint16_t floor_bottom;                    /**< and at the bottom */
    uint16_t print;                           /**< the footprints' colour (mixed into the floor, less far away) */
    uint16_t light;                           /**< the ceiling lights' glow (their cores, halos and pools) */
    uint16_t fixture;                         /**< the frame round each light */
    uint16_t star;                            /**< the brightest stars (the rest dimmer, toward black) */
    uint16_t planet;                          /**< the planet's main colour, lit */
    uint16_t planet_band;                     /**< its bands' */
    uint16_t air;                             /**< its air: the glow at its rim and beyond */
    uint16_t mini_wall;                       /**< the minimap (maze3d_minimap()): a wall seen */
    uint16_t mini_floor;                      /**< ... a passage or cell seen */
    uint16_t mini_trail;                      /**< ... one walked */
    uint16_t mini_exit;                       /**< ... the exit, once seen */
    uint16_t mini_me;                         /**< ... the walker */
} maze3d_colours_t;

/**
 * @brief A new maze and a walk through it from a random cell (its tables, ~25 KB, allocated the first time).
 * @param[in] seed  the random seed (any value; the same seed makes the same maze and walk)
 * @return false: no memory for the tables
 */
bool maze3d_start(uint32_t seed);
/** @brief Frees the tables (the saver gone); maze3d_start() allocates them again. */
void maze3d_free(void);
/**
 * @brief A quicker look at the ending (devctl "saver 30 exit"): the maze solved (the shortest way from the start,
 *        which making the exit already found), the walker walks it straight to the exit instead of keeping its
 *        right hand on the wall; then the doors, space and the next maze, walked as usual.
 */
void maze3d_shortcut(void);
/**
 * @brief Time passes: the walker moves on (and at the exit, the fades and the next maze).
 * @param[in] ms  how long, ms
 */
void maze3d_step(int ms);
/**
 * @brief How bright the picture is now (the fades at the exit and at a new maze).
 * @return 0 (black) .. 255 (full)
 */
int maze3d_bright(void);
/**
 * @brief Draws what the walker sees.
 * @param[out] px  the picture, RGB565
 * @param[in] stride  pixels a row of px
 * @param[in] w  the picture's width, px
 * @param[in] h  its height, px
 * @param[in] c  the colours
 */
void maze3d_draw(uint16_t *px, int stride, int w, int h, const maze3d_colours_t *c);

/**
 * @brief The wall texture: two panels a block, one above the other, each in a dark seam, bevelled (lit above
 *        and to the left), with rivets in its corners and, in the lower panel, a glowing strip.
 * @param[in] u  across, 0..MAZE3D_TEX-1
 * @param[in] v  down, 0..MAZE3D_TEX-1
 * @return its material, a maze3d_mat_t
 */
int maze3d_texel(int u, int v);

/* the state, for the tests */

/**
 * @brief The maze's size.
 * @return cells a side
 */
int maze3d_cells(void);
/**
 * @brief A block of the map.
 * @param[in] x  its column, 0..MAZE3D_MAP(n)-1
 * @param[in] y  its row
 * @return a maze3d_block_t (off the map: MAZE3D_WALL)
 */
int maze3d_block(int x, int y);
/**
 * @brief Where the walk started, and where it ends.
 * @param[out] sx  the start cell's column, cells
 * @param[out] sy  its row
 * @param[out] ex  the exit cell's column
 * @param[out] ey  its row
 */
void maze3d_ends(int *sx, int *sy, int *ex, int *ey);
/**
 * @brief The walker's cell now (the one it's leaving, while it steps).
 * @param[out] x  its column, cells
 * @param[out] y  its row
 */
void maze3d_walker(int *x, int *y);
/**
 * @brief The trail: which ways the walker has gone through a block (the blocks of each finished step).
 * @param[in] x  its column, 0..MAZE3D_MAP(n)-1
 * @param[in] y  its row
 * @return bit d set: walked in direction d (0 east, 1 south, 2 west, 3 north); 0 off the map
 */
int maze3d_trail(int x, int y);
/**
 * @brief A block has been seen: a ray of maze3d_draw() has crossed it or stopped at it, within the fog, since the
 *        maze began (the walker's own block counts from the start).
 * @param[in] x  its column, 0..MAZE3D_MAP(n)-1
 * @param[in] y  its row
 * @return true if so (false off the map)
 */
bool is_maze3d_seen(int x, int y);
/**
 * @brief Draws the minimap over a picture: the maze as far as it's been seen (walls, floor, the walked way, the
 *        exit once seen), on a darkened square, and the walker as a dot with a tick the way it faces. Nothing out
 *        in space. A block is size / MAZE3D_MAP(n) px (at least 2), the square no bigger than size.
 * @param[in,out] px  the picture, RGB565
 * @param[in] stride  its pixels a row
 * @param[in] x0  the map's left, px
 * @param[in] y0  its top
 * @param[in] size  its most px a side
 * @param[in] c  the colours (mini_*)
 */
void maze3d_minimap(uint16_t *px, int stride, int x0, int y0, int size, const maze3d_colours_t *c);
/**
 * @brief A ceiling lamp's brightness now: most are steady; 4 in 100 are dead; 10 more are faulty, with fits of
 *        flicker (a fit or not each 2 s, about a third of the time; in one, off, dim or on every 60 ms). Which
 *        lamps: a hash of the cell and the maze, so they keep their faults while it lasts.
 * @param[in] x  the cell's block column (odd)
 * @param[in] y  its row
 * @return 0 (dark) .. 256 (full)
 */
int maze3d_lamp(int x, int y);
/**
 * @brief Out in space: through the exit's doors (till the next maze fades in).
 * @return true if so
 */
bool is_maze3d_in_space(void);
/**
 * @brief The exit's doors.
 * @return 0 (shut) .. 1 (open)
 */
float maze3d_doors(void);
/**
 * @brief Mazes walked since maze3d_start() (each arrival and fade counts one).
 * @return how many
 */
int maze3d_done(void);

/** @} */

#ifdef __cplusplus
}
#endif
