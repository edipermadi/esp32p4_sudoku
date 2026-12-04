/**
 * @file ui_boot_back.c
 * @brief The BOOT button as Back: it wakes a dark screen, closes the dialog on top, or presses the screen's
 *        Back (Home, List ...) button; on Home it starts the screen saver.
 *
 * Nothing is registered per screen: the button looks for what a finger would tap.
 * - The screen saver or a dark screen: woken (saver_wake()), as by a tap.
 * - The lock screen (or anything else covering the system layer): nothing, so BOOT never gets past it.
 * - A dialog or overlay on the top layer (the topmost one the size of the screen that takes taps): its way out,
 *   the first of a ✕ (a label or LVGL's header button showing LV_SYMBOL_CLOSE), a button flagged
 *   LV_OBJ_FLAG_USER_1 (msgbox_button()'s not primary one: Cancel, Close, Later; a dialog's own Cancel or Skip),
 *   its only footer button (OK), or a tap on the overlay itself (a context menu's backdrop closes it).
 * - Otherwise the screen's own way back: the button in its top-left corner whose label starts with
 *   LV_SYMBOL_LEFT ("‹  Home", "‹  Back", "‹  List", "‹  Settings"). Home has none: there it starts the screen
 *   saver chosen in Settings, as the screen timeout would (sudoku_ui_screen_off()); BOOT again wakes it.
 *
 * devctl home takes the same steps, one at a time, until Home shows (sudoku_ui_home_step()).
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
static lv_obj_t *way_out(bool *is_dialog);
static bool is_lock_up(void);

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
 * @brief Whether the lock screen is up (or, the screen saver off, anything else covering the system layer).
 * @return true if so
 */
static bool is_lock_up(void)
{
    if (is_lock_shown()) {
        return true;
    }
    lv_obj_t *sys = lv_layer_sys();
    for (uint32_t i = 0; !is_saver_shown() && i < lv_obj_get_child_count(sys); i++) {
        if (is_screen_sized(lv_obj_get_child(sys, (int32_t)i))) {
            return true;
        }
    }
    return false;
}

/**
 * @brief What Back presses now: the way out of the dialog on top (see the file's description), else the
 *        screen's Back button.
 * @param[out] is_dialog  true if a dialog is open (whether or not it has a way out)
 * @return the object to press, or NULL (a dialog without one, or a screen without Back: Home)
 */
static lv_obj_t *way_out(bool *is_dialog)
{
    *is_dialog = false;
    lv_obj_t *top = lv_layer_top();
    for (int32_t i = (int32_t)lv_obj_get_child_count(top) - 1; i >= 0; i--) {
        lv_obj_t *ov = lv_obj_get_child(top, i);
        if (!is_screen_sized(ov) || !lv_obj_has_flag(ov, LV_OBJ_FLAG_CLICKABLE)) {
            continue;                               /* (a notice, the Gibberlink icon; confetti: taps go through) */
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
        *is_dialog = true;
        return b;                                   /* (never the screen under a dialog) */
    }
    return find_back(lv_screen_active());
}

/**
 * @brief The BOOT button pressed: wake, close the dialog on top, or go back (see the file's description).
 */
static void boot_back(void)
{
    lv_display_trigger_activity(NULL);              /* (a press, as far as the screen timeout knows) */
    if (saver_wake() || is_lock_up()) {
        return;                                     /* (the lock screen: never past it) */
    }
    bool is_dialog;
    lv_obj_t *b = way_out(&is_dialog);
    if (b) {
        press(b);
    } else if (!is_dialog && lv_screen_active() == screen_home()) {
        sudoku_ui_screen_off();                     /* Home: the screen saver now */
    }
}

/* (documented in ui_sudoku.h) */
int sudoku_ui_home_step(char *why, size_t n)
{
    const char *busy = sudoku_ui_io_busy();
    if (busy) {
        snprintf(why, n, "%s: it can't be interrupted", busy);
        return -1;
    }
    if (is_flash_busy_shown()) {
        snprintf(why, n, "the flash is being written (a firmware update, or avatars or Sounds from the card)");
        return -1;
    }
    if (is_gen_busy() || is_learn_busy() || is_edit_checking()) {
        snprintf(why, n, "waiting for the puzzle being made or checked");
        return 1;                                   /* (it opens on its own: then back from there) */
    }
    bool is_dialog;
    lv_obj_t *b = way_out(&is_dialog);
    if (!is_dialog && lv_screen_active() == screen_home()) {
        if (home_menu()) {
            lv_obj_scroll_to_x(home_menu(), 0, LV_ANIM_OFF);   /* (its first page) */
        }
        snprintf(why, n, is_lock_up() ? "home, under the lock screen" : is_saver_shown() ? "home, the screen dark" : "home");
        return 0;
    }
    const bool is_game_on = !is_dialog && lv_screen_active() == screen_game() && !is_game_solved();
    if (is_game_on && is_game_attack()) {
        snprintf(why, n, "a time attack is running: stop it first");
        return -1;
    }
    if (is_game_on && game_practice() >= 0 && has_progress()) {
        snprintf(why, n, "a Learn practice puzzle is under way (it isn't kept): finish or leave it first");
        return -1;
    }
    if (!is_dialog && screen_edit() && lv_screen_active() == screen_edit()) {
        const int digits = edit_digits();
        if (digits > 0) {
            snprintf(why, n, "Enter puzzle has %d digit%s typed in (Cancel drops them): finish or cancel it first",
                     digits, digits == 1 ? "" : "s");
            return -1;
        }
        edit_close();                               /* (empty: its ✕ Cancel, which Back doesn't find) */
        snprintf(why, n, "out of an empty Enter puzzle");
        return 1;
    }
    char where[48];
    sudoku_ui_screen_name(where, sizeof(where));
    if (!b) {
        snprintf(why, n, "no way back from %s", where);
        return -1;
    }
    lv_display_trigger_activity(NULL);              /* (the screen timeout counts it, as a press) */
    lv_obj_send_event(b, LV_EVENT_CLICKED, NULL);   /* (no tick: the screen may be dark) */
    snprintf(why, n, "back from %s", where);
    return 1;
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
