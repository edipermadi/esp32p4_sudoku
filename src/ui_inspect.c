/**
 * @file ui_inspect.c
 * @ingroup ui_sudoku
 * @brief What a finger can tap now, for scripts (devctl "ui"): the screen, then each button with the rectangle it
 *        covers on the screen, its kind, its state and its text.
 *
 * Only what a tap can reach is listed: with the lock screen or the dark screen up (the system layer), only it; with a
 * dialog open (the topmost screen-sized overlay on the top layer that takes taps), only the dialog; otherwise the
 * screen shown, and small things on the top layer (a notice that takes a tap). A target is a visible object that
 * takes taps and either is a control (a button, a switch, a slider ...) or has its own handler for a tap; a button
 * matrix (tabs, the keyboard, New puzzle's variants) is listed key by key. A rectangle is cut to what its parents
 * show (a row scrolled half out of its list: "partial"); one cut to nothing (scrolled away) is left out.
 *
 * Each target has a path: the layer ("s" the screen, "t" the top layer, "y" the system layer), then the index of
 * each child on the way down ("s.3.0.2"; a matrix key: "t.1.2.4#7"). It's the same for the same screen in the same
 * state, so a script can find a button again by it. With LVGL's widget ids on (LV_USE_OBJ_ID in lv_conf.h: one per
 * widget class, counting up as widgets are made, "button12") the id is given too, else "-".
 *
 * The same walk finds a target to tap (devctl "tap TEXT", sudoku_ui_find()): by its path, its id, or its text.
 */
#include "ui_internal.h"
#include "lvgl_private.h"                   /* lv_buttonmatrix_t's keys and their areas, event filters */
#include <ctype.h>
#include <strings.h>

/* this file's own functions, in any order */
static bool is_tap_handled(lv_obj_t *o);
static bool is_control(lv_obj_t *o);
static bool visible_area(lv_obj_t *o, const lv_area_t *in, lv_area_t *out);
static void text_of(lv_obj_t *o, char *buf, size_t n);
static void own_text(lv_obj_t *o, char *buf, size_t n);
static void gather_text(lv_obj_t *o, char *buf, size_t n);
static void clean_text(const char *src, char *buf, size_t n);
static void walk(lv_obj_t *o, char *path, size_t plen, sudoku_ui_line_fn out, int *count);
static void emit(sudoku_ui_line_fn out, const char *path, lv_obj_t *o, const lv_area_t *a, bool partial,
                 const char *kind, const char *flags, const char *text);
static bool is_screen_sized(lv_obj_t *o);
static void add_flag(char *buf, size_t n, bool on, const char *flag);
static void find_consider(const char *path, const char *id, const lv_area_t *a, const char *flags,
                          const char *text);
static int match_score(const char *sel, const char *text);
static void norm(const char *src, char *buf, size_t n);
static void no_line(const char *line);

#define INSPECT_TEXT 80                     /**< the most bytes of a target's text given */
#define FIND_LIST 4                         /**< the matches named when a search finds several */

/** @brief sudoku_ui_find()'s search, while it walks the targets (NULL sel: none, the lines are written) */
static struct {
    const char *sel;                        /**< what is looked for */
    int best;                               /**< the best score so far (0: none) */
    int count;                              /**< targets with that score */
    char path[80];                          /**< the first of them: its path */
    char text[INSPECT_TEXT + 16];           /**< its text */
    lv_area_t area;                         /**< its rectangle */
    bool is_disabled;                       /**< it's disabled */
    char others[160];                       /**< the paths and texts of the first few of them */
} s_find;


/** @brief the symbols' names, as written in a target's text ("[close]  Cancel") */
static const struct {
    const char *sym;                        /**< the symbol (UTF-8) */
    const char *name;                       /**< its name */
} SYMBOLS[] = {
    {LV_SYMBOL_CLOSE, "close"}, {LV_SYMBOL_LEFT, "left"}, {LV_SYMBOL_RIGHT, "right"}, {LV_SYMBOL_UP, "up"},
    {LV_SYMBOL_DOWN, "down"}, {LV_SYMBOL_PREV, "first"}, {LV_SYMBOL_NEXT, "last"}, {LV_SYMBOL_PLAY, "play"},
    {LV_SYMBOL_PAUSE, "pause"}, {LV_SYMBOL_STOP, "stop"}, {LV_SYMBOL_OK, "ok"}, {LV_SYMBOL_PLUS, "plus"},
    {LV_SYMBOL_MINUS, "minus"}, {LV_SYMBOL_LIST, "list"}, {LV_SYMBOL_SETTINGS, "settings"},
    {LV_SYMBOL_HOME, "home"}, {LV_SYMBOL_DOWNLOAD, "download"}, {LV_SYMBOL_UPLOAD, "upload"},
    {LV_SYMBOL_REFRESH, "refresh"}, {LV_SYMBOL_TRASH, "trash"}, {LV_SYMBOL_EDIT, "edit"},
    {LV_SYMBOL_BACKSPACE, "backspace"}, {LV_SYMBOL_SAVE, "save"}, {LV_SYMBOL_EYE_OPEN, "eye"},
    {LV_SYMBOL_EYE_CLOSE, "eye-off"}, {LV_SYMBOL_POWER, "power"}, {LV_SYMBOL_WIFI, "wifi"},
    {LV_SYMBOL_AUDIO, "audio"}, {LV_SYMBOL_VIDEO, "video"}, {LV_SYMBOL_IMAGE, "image"},
    {LV_SYMBOL_DIRECTORY, "folder"}, {LV_SYMBOL_FILE, "file"}, {LV_SYMBOL_SD_CARD, "sd-card"},
    {LV_SYMBOL_USB, "usb"}, {LV_SYMBOL_CHARGE, "charge"}, {LV_SYMBOL_BELL, "bell"}, {LV_SYMBOL_WARNING, "warning"},
    {LV_SYMBOL_KEYBOARD, "keyboard"}, {LV_SYMBOL_NEW_LINE, "enter"}, {LV_SYMBOL_SHUFFLE, "shuffle"},
    {LV_SYMBOL_LOOP, "loop"}, {LV_SYMBOL_BARS, "bars"}, {LV_SYMBOL_MUTE, "mute"},
    {LV_SYMBOL_VOLUME_MID, "volume"}, {LV_SYMBOL_VOLUME_MAX, "volume-max"}, {LV_SYMBOL_COPY, "copy"},
    {LV_SYMBOL_PASTE, "paste"}, {LV_SYMBOL_CUT, "cut"}, {LV_SYMBOL_EJECT, "eject"}, {LV_SYMBOL_TINT, "tint"},
    {LV_SYMBOL_BULLET, "bullet"}, {LV_SYMBOL_ENVELOPE, "envelope"}, {LV_SYMBOL_GPS, "gps"},
    {LV_SYMBOL_DRIVE, "drive"}, {LV_SYMBOL_CALL, "call"}, {LV_SYMBOL_BLUETOOTH, "bluetooth"},
    {SYMBOL_USER, "user"}, {SYMBOL_CALENDAR, "calendar"}, {SYMBOL_INFO, "info"}, {SYMBOL_TROPHY, "trophy"},
    {SYMBOL_LOCK, "lock"}, {SYMBOL_STAR, "star"}, {SYMBOL_CHART, "chart"}, {SYMBOL_BULB, "bulb"},
    {SYMBOL_QR, "qr"}, {SYMBOL_CAMERA, "camera"}, {SYMBOL_MORE, "more"}, {SYMBOL_UNDO, "undo"},
    {SYMBOL_REDO, "redo"}, {SYMBOL_GRID, "grid"}, {SYMBOL_SEARCH, "search"}, {SYMBOL_MIC, "mic"},
    {SYMBOL_GAMEPAD, "gamepad"}, {SYMBOL_FLAG, "flag"}, {SYMBOL_BOMB, "bomb"},
};

/**
 * @brief Adds a state to a comma-separated list ("disabled,checked").
 * @param[in,out] buf   the list
 * @param[in]     n     its size
 * @param[in]     on    false: nothing added
 * @param[in]     flag  the state
 */
static void add_flag(char *buf, size_t n, bool on, const char *flag)
{
    const size_t len = strlen(buf);
    if (on) {
        snprintf(buf + len, n - len, "%s%s", len ? "," : "", flag);
    }
}

/**
 * @brief Whether o covers (nearly) the whole screen.
 * @param[in] o  the object
 * @return true if so
 */
static bool is_screen_sized(lv_obj_t *o)
{
    return !lv_obj_is_hidden(o) && lv_obj_get_width(o) >= SCR_W - 20 && lv_obj_get_height(o) >= SCR_W - 20;
}

/**
 * @brief Whether o has its own handler for a tap (clicked, pressed, released, a value changed, a long press, a
 *        gesture, or all events), not only for drawing or scrolling.
 * @param[in] o  the object
 * @return true if it has
 */
static bool is_tap_handled(lv_obj_t *o)
{
    const uint32_t n = lv_obj_get_event_count(o);
    for (uint32_t i = 0; i < n; i++) {
        const lv_event_dsc_t *d = lv_obj_get_event_dsc(o, i);
        const uint32_t code = d ? d->filter & ~(uint32_t)(LV_EVENT_PREPROCESS | LV_EVENT_MARKED_DELETING) : 0;
        if (code == LV_EVENT_ALL || code == LV_EVENT_CLICKED || code == LV_EVENT_SHORT_CLICKED ||
                code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING || code == LV_EVENT_RELEASED ||
                code == LV_EVENT_VALUE_CHANGED || code == LV_EVENT_LONG_PRESSED || code == LV_EVENT_GESTURE) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Whether o is a control a tap works on by itself (a button, a switch, a slider ...).
 * @param[in] o  the object
 * @return true if so
 */
static bool is_control(lv_obj_t *o)
{
    return lv_obj_has_class(o, &lv_button_class) || lv_obj_has_class(o, &lv_switch_class) ||
           lv_obj_has_class(o, &lv_checkbox_class) || lv_obj_has_class(o, &lv_slider_class) ||
           lv_obj_has_class(o, &lv_dropdown_class) || lv_obj_has_class(o, &lv_roller_class) ||
           lv_obj_has_class(o, &lv_textarea_class) || lv_obj_has_class(o, &lv_arc_class) ||
           lv_obj_has_class(o, &lv_msgbox_header_button_class);
}

/**
 * @brief The part of a rectangle o's parents show, on the screen.
 * @param[in]  o    the object (its parents clip it)
 * @param[in]  in   the rectangle, screen coordinates
 * @param[out] out  the part shown
 * @return false if none is
 */
static bool visible_area(lv_obj_t *o, const lv_area_t *in, lv_area_t *out)
{
    const lv_area_t scr = {0, 0, SCR_W - 1, SCR_W - 1};
    if (!lv_area_intersect(out, in, &scr)) {
        return false;
    }
    for (lv_obj_t *p = lv_obj_get_parent(o), *c = o; p; c = p, p = lv_obj_get_parent(p)) {
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_OVERFLOW_VISIBLE)) {
            continue;                               /* (it may draw outside its parent) */
        }
        lv_area_t pa, cut;
        lv_obj_get_coords(p, &pa);
        if (!lv_area_intersect(&cut, out, &pa)) {
            return false;
        }
        *out = cut;
    }
    return true;
}

/**
 * @brief Text for the output: symbols by name ("[close]"), new lines as " / ", quotes as ', cut to n bytes at a
 *        character's start.
 * @param[in]  src  the text
 * @param[out] buf  the cleaned text
 * @param[in]  n    its size
 */
static void clean_text(const char *src, char *buf, size_t n)
{
    size_t k = 0;
    for (const char *s = src ? src : ""; *s && k + 1 < n;) {
        bool is_sym = false;
        for (size_t i = 0; i < sizeof(SYMBOLS) / sizeof(SYMBOLS[0]) && !is_sym; i++) {
            const size_t len = strlen(SYMBOLS[i].sym);
            if (!strncmp(s, SYMBOLS[i].sym, len)) {
                const int w = snprintf(buf + k, n - k, "[%s]", SYMBOLS[i].name);
                k = w > 0 && (size_t)w < n - k ? k + (size_t)w : k;
                s += len;
                is_sym = true;
            }
        }
        if (is_sym) {
            continue;
        }
        const unsigned char c = (unsigned char)*s;
        if (c == '\n') {
            if (k + 3 < n) {
                memcpy(buf + k, " / ", 3);
                k += 3;
            }
            s++;
            continue;
        }
        size_t len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (k + len >= n) {
            break;                                  /* (never half a character) */
        }
        for (size_t j = 0; j < len && s[j]; j++) {
            buf[k++] = s[j] == '"' ? '\'' : s[j];
        }
        s += len;
    }
    buf[k] = 0;
}

/**
 * @brief The raw text o shows by itself: a text box's text (or its grey hint), a dropdown's choice, a slider's
 *        value, a label's text, a symbol image's symbol.
 * @param[in]  o    the object
 * @param[out] buf  its text ("" for none)
 * @param[in]  n    its size
 */
static void own_text(lv_obj_t *o, char *buf, size_t n)
{
    buf[0] = 0;
    if (lv_obj_has_class(o, &lv_textarea_class)) {
        const char *t = lv_textarea_get_text(o);
        snprintf(buf, n, "%s", t && *t ? t : lv_textarea_get_placeholder_text(o));
    } else if (lv_obj_has_class(o, &lv_dropdown_class)) {
        lv_dropdown_get_selected_str(o, buf, (uint32_t)n);
    } else if (lv_obj_has_class(o, &lv_slider_class)) {
        snprintf(buf, n, "%d (%d-%d)", (int)lv_slider_get_value(o), (int)lv_slider_get_min_value(o),
                 (int)lv_slider_get_max_value(o));
    } else if (lv_obj_has_class(o, &lv_label_class)) {
        snprintf(buf, n, "%s", lv_label_get_text(o));
    } else if (lv_obj_has_class(o, &lv_image_class)) {
        const void *src = lv_image_get_src(o);
        if (src && lv_image_src_get_type(src) == LV_IMAGE_SRC_SYMBOL) {
            snprintf(buf, n, "%s", (const char *)src);
        }
    }
}

/**
 * @brief Adds the texts in o's tree (its own, then its visible children's, in order) to a list, " | " between.
 * @param[in]     o    the object
 * @param[in,out] buf  the list
 * @param[in]     n    its size
 */
static void gather_text(lv_obj_t *o, char *buf, size_t n)
{
    char t[96];
    own_text(o, t, sizeof(t));
    const size_t len = strlen(buf);
    if (t[0] && len + 4 < n) {
        snprintf(buf + len, n - len, "%s%s", len ? " | " : "", t);
    }
    if (lv_obj_has_class(o, &lv_textarea_class) || lv_obj_has_class(o, &lv_dropdown_class)) {
        return;                                     /* (their insides: the text shown already) */
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o) && strlen(buf) + 4 < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (!lv_obj_is_hidden(c)) {
            gather_text(c, buf, n);
        }
    }
}

/**
 * @brief A target's text: all it shows ("[play]  Continue | Calcudoku Killer Easy #79"), cleaned (clean_text()).
 * @param[in]  o    the target
 * @param[out] buf  the text
 * @param[in]  n    its size
 */
static void text_of(lv_obj_t *o, char *buf, size_t n)
{
    char raw[160] = "";
    gather_text(o, raw, sizeof(raw));
    clean_text(raw, buf, n);
}

/**
 * @brief Writes one target's line: UI path id x1 y1 x2 y2 kind flags "text".
 * @param[in] out      where lines go
 * @param[in] path     the target's path
 * @param[in] o        the object (for its LVGL id; a matrix key: the matrix)
 * @param[in] a        the rectangle shown, screen coordinates (inclusive)
 * @param[in] partial  true if part of it is cut off
 * @param[in] kind     what it is ("button", "key", ...)
 * @param[in] flags    its state, comma-separated ("" for none)
 * @param[in] text     its text
 */
static void emit(sudoku_ui_line_fn out, const char *path, lv_obj_t *o, const lv_area_t *a, bool partial,
                 const char *kind, const char *flags, const char *text)
{
    char id[32] = "-";
#if LV_USE_OBJ_ID
    if (!lv_obj_stringify_id(o, id, sizeof(id)) || !id[0]) {
        snprintf(id, sizeof(id), "-");
    }
#else
    (void)o;
#endif
    char fl[64];
    snprintf(fl, sizeof(fl), "%s", flags);
    add_flag(fl, sizeof(fl), partial, "partial");
    if (s_find.sel) {
        find_consider(path, id, a, fl, text);
        return;
    }
    char line[256];
    snprintf(line, sizeof(line), "UI %s %s %d %d %d %d %s %s \"%s\"", path, id, (int)a->x1, (int)a->y1, (int)a->x2,
             (int)a->y2, kind, fl[0] ? fl : "-", text);
    out(line);
}

/**
 * @brief Text for matching: lower case, the symbols' names ("[close]") left out, spaces squeezed, trimmed.
 * @param[in]  src  the text (cleaned: clean_text())
 * @param[out] buf  the plain text
 * @param[in]  n    its size
 */
static void norm(const char *src, char *buf, size_t n)
{
    size_t k = 0;
    bool is_space = true;                           /* (no space first) */
    for (const char *s = src; *s && k + 1 < n; s++) {
        if (*s == '[') {
            const char *e = strchr(s, ']');
            if (e) {
                s = e;
                continue;
            }
        }
        if (*s == ' ') {
            if (!is_space) {
                buf[k++] = ' ';
            }
            is_space = true;
            continue;
        }
        buf[k++] = (char)tolower((unsigned char)*s);
        is_space = false;
    }
    while (k && buf[k - 1] == ' ') {
        k--;
    }
    buf[k] = 0;
}

/**
 * @brief How well a target's text matches what was asked for, case ignored: 3 the whole text, one of its parts
 *        (" | " between them), or that part without its symbols ("List" for "[left]  List"); 2 a symbol's name in
 *        it ("close", or "[close]"); 1 a piece of the text; 0 none.
 * @param[in] sel   what is looked for
 * @param[in] text  the target's text (cleaned)
 * @return the score
 */
static int match_score(const char *sel, const char *text)
{
    char want[INSPECT_TEXT + 16], part[INSPECT_TEXT + 16], plain[INSPECT_TEXT + 16];
    norm(sel, want, sizeof(want));
    for (const char *s = text; ; ) {                /* each part */
        const char *e = strstr(s, " | ");
        const size_t len = e ? (size_t)(e - s) : strlen(s);
        snprintf(part, sizeof(part), "%.*s", (int)len, s);
        norm(part, plain, sizeof(plain));
        if (!strcasecmp(sel, part) || (want[0] && !strcmp(want, plain))) {
            return 3;
        }
        if (!e) {
            break;
        }
        s = e + 3;
    }
    if (!strcasecmp(sel, text)) {
        return 3;
    }
    const char *name = sel[0] == '[' ? sel + 1 : sel;      /* a symbol: "[close]" or "close" */
    const size_t nlen = strcspn(name, "]");
    for (const char *b = strchr(text, '['); b && nlen; b = strchr(b + 1, '[')) {
        if (!strncasecmp(b + 1, name, nlen) && b[1 + nlen] == ']') {
            return 2;
        }
    }
    for (const char *t = text; *t; t++) {           /* a piece of it */
        if (!strncasecmp(t, sel, strlen(sel))) {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief One target, while sudoku_ui_find() searches: kept if it's the best match so far.
 * @param[in] path   its path
 * @param[in] id     its LVGL id ("-": none)
 * @param[in] a      its rectangle shown
 * @param[in] flags  its state ("disabled" ...)
 * @param[in] text   its text
 */
static void find_consider(const char *path, const char *id, const lv_area_t *a, const char *flags,
                          const char *text)
{
    const char *sel = s_find.sel;
    int score;
    if (!strcmp(sel, path)) {
        score = 5;                                  /* (a path: one target) */
    } else if (strcmp(id, "-") && !strcmp(sel, id)) {
        score = 4;                                  /* (an id: a button matrix's keys share it) */
    } else {
        score = match_score(sel, text);
    }
    if (!score || score < s_find.best) {
        return;
    }
    if (score > s_find.best) {
        s_find.best = score;
        s_find.count = 0;
        s_find.others[0] = 0;
    }
    if (s_find.count++ == 0) {
        snprintf(s_find.path, sizeof(s_find.path), "%s", path);
        snprintf(s_find.text, sizeof(s_find.text), "%s", text);
        s_find.area = *a;
        s_find.is_disabled = strstr(flags, "disabled") != NULL;
    }
    if (s_find.count <= FIND_LIST) {
        const size_t len = strlen(s_find.others);
        snprintf(s_find.others + len, sizeof(s_find.others) - len, "%s%s \"%.24s\"", len ? ", " : "", path, text);
    }
}

/** @brief A walk's lines, unwanted: sudoku_ui_find() only looks. */
static void no_line(const char *line)
{
    (void)line;
}

/* (documented in ui_sudoku.h) */
bool sudoku_ui_find(const char *sel, int *x, int *y, char *what, size_t n)
{
    memset(&s_find, 0, sizeof(s_find));
    s_find.sel = sel;
    sudoku_ui_inspect(no_line);
    s_find.sel = NULL;
    if (!s_find.best) {
        snprintf(what, n, "nothing to tap matches \"%s\" (devctl ui lists what there is)", sel);
        return false;
    }
    if (s_find.count > 1) {
        snprintf(what, n, "%d targets match \"%s\": %s%s (give a path)", s_find.count, sel, s_find.others,
                 s_find.count > FIND_LIST ? ", ..." : "");
        return false;
    }
    if (s_find.is_disabled) {
        snprintf(what, n, "%s \"%s\" is disabled", s_find.path, s_find.text);
        return false;
    }
    *x = (s_find.area.x1 + s_find.area.x2) / 2;
    *y = (s_find.area.y1 + s_find.area.y2) / 2;
    snprintf(what, n, "%s %d %d \"%s\"", s_find.path, *x, *y, s_find.text);
    return true;
}

/**
 * @brief Lists o's targets and those under it (see the file's description).
 * @param[in]     o      the object
 * @param[in,out] path   its path; children's paths are written after it, then cut back
 * @param[in]     plen   the path buffer's size
 * @param[in]     out    where lines go
 * @param[in,out] count  targets listed so far
 */
static void walk(lv_obj_t *o, char *path, size_t plen, sudoku_ui_line_fn out, int *count)
{
    if (lv_obj_is_hidden(o) || lv_obj_get_style_opa(o, LV_PART_MAIN) <= LV_OPA_MIN) {
        return;
    }
    lv_area_t coords, shown;
    lv_obj_get_coords(o, &coords);
    const bool is_clickable = lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE);
    const bool is_disabled = lv_obj_has_state(o, LV_STATE_DISABLED);
    if (is_clickable && lv_obj_has_class(o, &lv_buttonmatrix_class)) {   /* (the keyboard too): key by key */
        const lv_buttonmatrix_t *bm = (const lv_buttonmatrix_t *)o;
        const char *const *map = bm->map_p;
        const bool is_kb = lv_obj_has_class(o, &lv_keyboard_class);
        for (uint32_t i = 0, m = 0; map && i < bm->btn_cnt; i++, m++) {
            while (map[m] && map[m][0] == '\n') {
                m++;                                /* (a row's end) */
            }
            const lv_buttonmatrix_ctrl_t ctrl = bm->ctrl_bits[i];
            if (ctrl & LV_BUTTONMATRIX_CTRL_HIDDEN) {
                continue;
            }
            lv_area_t key = bm->button_areas[i];
            lv_area_move(&key, coords.x1, coords.y1);
            if (!visible_area(o, &key, &shown)) {
                continue;
            }
            char flags[48] = "", text[INSPECT_TEXT + 16], kpath[80];
            add_flag(flags, sizeof(flags), is_disabled || (ctrl & LV_BUTTONMATRIX_CTRL_DISABLED), "disabled");
            add_flag(flags, sizeof(flags), !is_kb && (ctrl & LV_BUTTONMATRIX_CTRL_CHECKED), "checked");
            clean_text(map[m], text, sizeof(text));     /* (the keyboard's "checked": only its keys' colour) */
            if (!text[0] || !strcmp(text, " ")) {
                snprintf(text, sizeof(text), "[space]");
            }
            snprintf(kpath, sizeof(kpath), "%s#%u", path, (unsigned)i);
            emit(out, kpath, o, &shown, !lv_area_is_equal(&key, &shown), is_kb ? "kbkey" : "key", flags, text);
            (*count)++;
        }
        return;                                     /* (a matrix has no children to tap) */
    }
    if (is_clickable && (is_control(o) || is_tap_handled(o)) && visible_area(o, &coords, &shown)) {
        const char *kind = lv_obj_has_class(o, &lv_switch_class) ? "switch" :
                           lv_obj_has_class(o, &lv_checkbox_class) ? "checkbox" :
                           lv_obj_has_class(o, &lv_slider_class) ? "slider" :
                           lv_obj_has_class(o, &lv_dropdown_class) ? "dropdown" :
                           lv_obj_has_class(o, &lv_roller_class) ? "roller" :
                           lv_obj_has_class(o, &lv_textarea_class) ? "textbox" :
                           lv_obj_has_class(o, &lv_arc_class) ? "arc" :
                           is_control(o) ? "button" : is_screen_sized(o) ? "backdrop" : "tappable";
        char flags[48] = "", text[INSPECT_TEXT + 16];
        add_flag(flags, sizeof(flags), is_disabled, "disabled");
        add_flag(flags, sizeof(flags), lv_obj_has_state(o, LV_STATE_CHECKED), "checked");
        add_flag(flags, sizeof(flags), lv_obj_has_state(o, LV_STATE_FOCUSED) && lv_obj_has_class(o, &lv_textarea_class),
                 "focused");
        if (!strcmp(kind, "backdrop")) {
            snprintf(text, sizeof(text), "(beside the dialog)");   /* (not the dialog's own texts) */
        } else {
            text_of(o, text, sizeof(text));
        }
        emit(out, path, o, &shown, !lv_area_is_equal(&coords, &shown), kind, flags, text);
        (*count)++;
    }
    const size_t len = strlen(path);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        snprintf(path + len, plen - len, ".%u", (unsigned)i);
        walk(lv_obj_get_child(o, (int32_t)i), path, plen, out, count);
    }
    path[len] = 0;
}

/* (documented in ui_sudoku.h) */
int sudoku_ui_inspect(sudoku_ui_line_fn out)
{
    char name[48], line[96], path[80];
    int count = 0;
    sudoku_ui_screen_name(name, sizeof(name));
    lv_obj_t *sys = lv_layer_sys(), *top = lv_layer_top();
    for (int32_t i = (int32_t)lv_obj_get_child_count(sys) - 1; i >= 0; i--) {   /* the lock or dark screen */
        lv_obj_t *c = lv_obj_get_child(sys, i);
        if (is_screen_sized(c)) {
            snprintf(line, sizeof(line), "UI screen %s %s", name, is_lock_shown() ? "lock" :
                     is_saver_shown() ? "dark" : "overlay");
            out(line);
            snprintf(path, sizeof(path), "y.%d", (int)i);
            walk(c, path, sizeof(path), out, &count);
            return count;
        }
    }
    for (int32_t i = (int32_t)lv_obj_get_child_count(top) - 1; i >= 0; i--) {   /* a dialog: only it */
        lv_obj_t *c = lv_obj_get_child(top, i);
        if (is_screen_sized(c) && lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE)) {
            snprintf(line, sizeof(line), "UI screen %s dialog", name);
            out(line);
            snprintf(path, sizeof(path), "t.%d", (int)i);
            walk(c, path, sizeof(path), out, &count);
            return count;
        }
    }
    snprintf(line, sizeof(line), "UI screen %s screen", name);
    out(line);
    snprintf(path, sizeof(path), "s");
    walk(lv_screen_active(), path, sizeof(path), out, &count);
    for (uint32_t i = 0; i < lv_obj_get_child_count(top); i++) {   /* (small things over it: a notice) */
        snprintf(path, sizeof(path), "t.%u", (unsigned)i);
        walk(lv_obj_get_child(top, (int32_t)i), path, sizeof(path), out, &count);
    }
    return count;
}
