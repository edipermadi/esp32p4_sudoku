/**
 * @file ui_boot_back.c
 * @brief The BOOT button as Back: it wakes a dark screen, closes the dialog on top, or presses the screen's
 *        Back (Home, List ...) button; on Home it starts the screen saver.
 *
 * Nothing is registered per screen: the button looks for what a finger would tap.
 * - The screen saver or a dark screen: woken (saver_wake()), as by a tap.
 * - The lock screen (or anything else covering the system layer): nothing, so BOOT never gets past it.
 * - A dialog or overlay on the top layer (the topmost one the size of the screen): its way out, the first of
 *   a ✕ (a label or LVGL's header button showing LV_SYMBOL_CLOSE), the button msgbox_button() made
 *   not primary (Cancel, Close, Later: flagged LV_OBJ_FLAG_USER_1), its only footer button (OK), or
 *   a tap on the overlay itself (a context menu's backdrop closes it).
 * - Otherwise the screen's own way back: the button in its top-left corner whose label starts with
 *   LV_SYMBOL_LEFT ("‹  Home", "‹  Back", "‹  List", "‹  Settings"). Home has none: there it starts the screen
 *   saver chosen in Settings, as the screen timeout would (sudoku_ui_screen_off()); BOOT again wakes it.
 */
#include "ui_internal.h"

/* this file's own functions, in any order */
static void boot_poll(lv_timer_t *t);
static void boot_back(void);
static lv_obj_t *find_close(lv_obj_t *o);
static lv_obj_t *find_flagged(lv_obj_t *o);
static lv_obj_t *find_back(lv_obj_t *o);
static lv_obj_t *clickable_of(lv_obj_t *o);
static bool is_screen_sized(lv_obj_t *o);

#define BOOT_POLL_MS   20                   /**< the button is read this often */
#define BOOT_STABLE    2                    /**< reads in a row that count as a press (40 ms: no bounce) */
#define BACK_ZONE_X    240                  /**< a Back button starts left of this ... */
#define BACK_ZONE_Y    80                   /**< ... and above this, px */

/**
 * @brief The object a tap on o would reach: o or its nearest clickable ancestor.
 * @param[in] o  the object
 * @return it, or NULL
 */
static lv_obj_t *clickable_of(lv_obj_t *o)
{
    while (o && !lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE)) {
        o = lv_obj_get_parent(o);
    }
    return o;
}

/**
 * @brief Whether o covers (nearly) the whole screen: a dialog's backdrop, an overlay.
 * @param[in] o  the object
 * @return true if so
 */
static bool is_screen_sized(lv_obj_t *o)
{
    return !lv_obj_is_hidden(o) && lv_obj_get_width(o) >= SCR_W - 20 && lv_obj_get_height(o) >= SCR_W - 20;
}

/**
 * @brief A ✕ in o's tree: a label whose text starts with LV_SYMBOL_CLOSE, or an image showing it.
 * @param[in] o  where to look
 * @return the button to press, or NULL
 */
static lv_obj_t *find_close(lv_obj_t *o)
{
    if (lv_obj_is_hidden(o)) {
        return NULL;
    }
    const char *t = NULL;
    if (lv_obj_check_type(o, &lv_label_class)) {
        t = lv_label_get_text(o);
    } else if (lv_obj_check_type(o, &lv_image_class)) {
        const void *src = lv_image_get_src(o);
        t = src && lv_image_src_get_type(src) == LV_IMAGE_SRC_SYMBOL ? (const char *)src : NULL;
    }
    if (t && !strncmp(t, LV_SYMBOL_CLOSE, strlen(LV_SYMBOL_CLOSE))) {
        return clickable_of(o);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *r = find_close(lv_obj_get_child(o, (int32_t)i));
        if (r) {
            return r;
        }
    }
    return NULL;
}

/**
 * @brief A dialog's not-primary button (msgbox_button(): flagged LV_OBJ_FLAG_USER_1) in o's tree.
 * @param[in] o  where to look
 * @return the button, or NULL
 */
static lv_obj_t *find_flagged(lv_obj_t *o)
{
    if (lv_obj_is_hidden(o)) {
        return NULL;
    }
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_USER_1)) {
        return o;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *r = find_flagged(lv_obj_get_child(o, (int32_t)i));
        if (r) {
            return r;
        }
    }
    return NULL;
}

/**
 * @brief The screen's Back button in o's tree: a label starting with LV_SYMBOL_LEFT in the top-left corner.
 * @param[in] o  where to look (only parts reaching into the corner are searched)
 * @return the button, or NULL
 */
static lv_obj_t *find_back(lv_obj_t *o)
{
    if (lv_obj_is_hidden(o)) {
        return NULL;
    }
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    if (a.x1 >= BACK_ZONE_X || a.y1 >= BACK_ZONE_Y) {
        return NULL;                                /* (a list's rows: never in the corner) */
    }
    if (lv_obj_check_type(o, &lv_label_class)
            && !strncmp(lv_label_get_text(o), LV_SYMBOL_LEFT, strlen(LV_SYMBOL_LEFT))) {
        lv_obj_t *b = clickable_of(o);
        return b && !lv_obj_has_state(b, LV_STATE_DISABLED) ? b : NULL;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *r = find_back(lv_obj_get_child(o, (int32_t)i));
        if (r) {
            return r;
        }
    }
    return NULL;
}

/**
 * @brief Presses o as a tap would (with the tap's tick).
 * @param[in] o  the button
 */
static void press(lv_obj_t *o)
{
    sfx_play(SFX_TOUCH);
    lv_obj_send_event(o, LV_EVENT_CLICKED, NULL);
}

/**
 * @brief The BOOT button pressed: wake, close the dialog on top, or go back (see the file's description).
 */
static void boot_back(void)
{
    lv_display_trigger_activity(NULL);              /* (a press, as far as the screen timeout knows) */
    if (saver_wake()) {
        return;
    }
    lv_obj_t *sys = lv_layer_sys();
    for (uint32_t i = 0; i < lv_obj_get_child_count(sys); i++) {
        if (is_screen_sized(lv_obj_get_child(sys, (int32_t)i))) {
            return;                                 /* the lock screen: never past it */
        }
    }
    lv_obj_t *top = lv_layer_top();
    for (int32_t i = (int32_t)lv_obj_get_child_count(top) - 1; i >= 0; i--) {
        lv_obj_t *ov = lv_obj_get_child(top, i);
        if (!is_screen_sized(ov)) {
            continue;                               /* (a notice, the Gibberlink icon) */
        }
        lv_obj_t *b = find_close(ov);
        if (!b) {
            b = find_flagged(ov);
        }
        if (!b) {                                   /* a message box with one button: OK */
            for (uint32_t k = 0; k < lv_obj_get_child_count(ov) && !b; k++) {
                lv_obj_t *m = lv_obj_get_child(ov, (int32_t)k);
                lv_obj_t *f = lv_obj_check_type(m, &lv_msgbox_class) ? lv_msgbox_get_footer(m) : NULL;
                if (f && lv_obj_get_child_count(f) == 1) {
                    b = lv_obj_get_child(f, 0);
                }
            }
        }
        if (!b && lv_obj_has_flag(ov, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_event_count(ov)) {
            b = ov;                                 /* a tap outside: a context menu closes */
        }
        if (b) {
            press(b);
        }
        return;                                     /* (never the screen under a dialog) */
    }
    lv_obj_t *b = find_back(lv_screen_active());
    if (b) {
        press(b);
    } else if (lv_screen_active() == screen_home()) {
        sudoku_ui_screen_off();                     /* Home: the screen saver now */
    }
}

/**
 * @brief Reads the BOOT button: a press once it has read down BOOT_STABLE times in a row, then nothing until
 *        it's let go.
 * @param[in] t  the timer
 */
static void boot_poll(lv_timer_t *t)
{
    static int down;
    if (!is_bsp_boot_button_down()) {
        down = 0;
        return;
    }
    if (++down == BOOT_STABLE) {
        boot_back();
    }
}

/* (documented in ui_internal.h) */
void boot_back_init(void)
{
    bsp_boot_button_init();
    lv_timer_create(boot_poll, BOOT_POLL_MS, NULL);
}
