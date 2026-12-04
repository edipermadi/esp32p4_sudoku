/**
 * @file devctl_touch.c
 * @ingroup devctl
 * @brief tap, long, swipe, press, move, release: simulated touches on the screen (tap and long also on a target
 *        named by its path, id or text); type, key: text into the
 *        on-screen keyboard's box.
 */
#include "devctl_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bsp/bsp_board.h"
#include "ui_sudoku.h"

#define TAP_MS       120                            /**< a tap: how long it's pressed */

/**
 * @brief The simulated touch: down (or up) at a point, kept on the screen.
 * @param[in] pressed  down
 * @param[in] x  pixels from the left
 * @param[in] y  pixels from the top
 */
static void touch(bool pressed, int x, int y)
{
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    if (x >= BSP_LCD_H_RES) {
        x = BSP_LCD_H_RES - 1;
    }
    if (y >= BSP_LCD_V_RES) {
        y = BSP_LCD_V_RES - 1;
    }
    bsp_touch_sim(true, pressed, (uint16_t)x, (uint16_t)y);
}

/**
 * @brief Lets go at a point, lets the UI react, then gives the panel back its touches.
 * @param[in] x  pixels from the left
 * @param[in] y  pixels from the top
 */
static void touch_done(int x, int y)
{
    touch(false, x, y);
    devctl_pump(SETTLE_MS);
    bsp_touch_sim(false, false, 0, 0);              /* the panel again */
}

/**
 * @brief A drag from one point to another, in steps of about 20 ms.
 * @param[in] x1  from, left
 * @param[in] y1  from, top
 * @param[in] x2  to, left
 * @param[in] y2  to, top
 * @param[in] ms  how long it takes
 */
static void swipe(int x1, int y1, int x2, int y2, uint32_t ms)
{
    const int steps = ms / 20 > 2 ? (int)(ms / 20) : 2;
    touch(true, x1, y1);
    devctl_pump(40);
    for (int i = 1; i <= steps; i++) {
        touch(true, x1 + (x2 - x1) * i / steps, y1 + (y2 - y1) * i / steps);
        devctl_pump(ms / steps);
    }
    touch_done(x2, y2);
}

/* (documented in devctl_internal.h) */
bool devctl_touch_cmd(const char *cmd, const int *a, int n)
{
    if (!strcmp(cmd, "tap") && n >= 2) {
        touch(true, a[0], a[1]);
        devctl_pump(TAP_MS);
        touch_done(a[0], a[1]);
    } else if (!strcmp(cmd, "long") && n >= 2) {
        touch(true, a[0], a[1]);
        devctl_pump(n >= 3 && a[2] > 0 ? (uint32_t)a[2] : 1000);
        touch_done(a[0], a[1]);
    } else if (!strcmp(cmd, "swipe") && n >= 4) {
        swipe(a[0], a[1], a[2], a[3], n >= 5 && a[4] > 0 ? (uint32_t)a[4] : 300);
    } else if (!strcmp(cmd, "press") && n >= 2) {
        touch(true, a[0], a[1]);
        devctl_pump(40);
    } else if (!strcmp(cmd, "move") && n >= 2) {
        touch(true, a[0], a[1]);
        devctl_pump(40);
    } else if (!strcmp(cmd, "release")) {
        touch_done(n >= 2 ? a[0] : 0, n >= 2 ? a[1] : 0);
    } else {
        return false;
    }
    return true;
}

/* (documented in devctl_internal.h) */
bool devctl_tap_on(const char *line)
{
    const bool is_long = !strncmp(line, "long ", 5);
    if (!is_long && strncmp(line, "tap ", 4)) {
        return false;
    }
    const char *sel = line + (is_long ? 5 : 4);
    while (*sel == ' ') {
        sel++;
    }
    int ax, ay;
    if (!*sel || sscanf(sel, "%d %d", &ax, &ay) == 2) {
        return false;                               /* (tap X Y; "159 Sudoku" is a text) */
    }
    char what[200], want[96];
    snprintf(want, sizeof(want), "%s", sel);
    uint32_t ms = 1000;
    char *last = strrchr(want, ' ');                /* long TEXT MS */
    if (is_long && last && last[1] >= '0' && last[1] <= '9') {
        ms = (uint32_t)atoi(last + 1);
        *last = 0;
    }
    size_t len = strlen(want);
    while (len && want[len - 1] == ' ') {
        want[--len] = 0;
    }
    int x, y;
    if (!sudoku_ui_find(want, &x, &y, what, sizeof(what))) {
        devctl_reply("ERR %s: %s\n", is_long ? "long" : "tap", what);
        return true;
    }
    touch(true, x, y);
    devctl_pump(is_long ? ms : TAP_MS);
    touch_done(x, y);
    devctl_reply("OK %s %s\n", is_long ? "long" : "tap", what);
    return true;
}

/* ------------------------------------------------------------- type, key: the on-screen keyboard */

/* (documented in devctl_internal.h) */
void devctl_type(const char *line)
{
    const char *text = line + 4;                    /* (after "type") */
    if (*text == ' ') {
        text++;
    }
    char out[160];
    const int n = sudoku_ui_type(text, out, sizeof(out));
    if (n < 0) {
        devctl_reply("ERR type: %s\n", out);
        return;
    }
    devctl_pump(50);
    devctl_reply("OK type %d \"%s\"\n", n, out);
}

/* (documented in devctl_internal.h) */
void devctl_key(const char *line)
{
    char name[16] = "", why[96];
    sscanf(line, "%*s %15s", name);
    if (!sudoku_ui_key(name, why, sizeof(why))) {
        devctl_reply("ERR key: %s\n", why);
        return;
    }
    devctl_pump(300);                               /* (a search or a save runs; the dialog closes) */
    devctl_reply("OK key %s\n", name);
}
