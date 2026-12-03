/**
 * @file ui_ambient.c
 * @ingroup ui_ambient
 * @brief The Sounds screen: a tile per ambient sound (Blanket's icon from the card, or a built-in one; its volume bar
 *        opens a dialog with a large slider), Play / Pause, the mix's volume, the credits.
 */
#include "ui_ambient.h"
#include "ui_internal.h"

LV_FONT_DECLARE(font_icons_32)   /**< the tiles' icons (FontAwesome, src/fonts/font_icons_32.c) */

/* this file's own functions, in any order */
static void tile_cb(lv_event_t *e);
static void vol_tap_cb(lv_event_t *e);
static void dlg_slider_cb(lv_event_t *e);
static void dlg_done_cb(lv_event_t *e);
static void master_cb(lv_event_t *e);
static void play_cb(lv_event_t *e);
static void credits_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void save(void);
static void refresh(void);
static void start(void);

#define POLL_MS   250                        /**< the tiles looked at again (an icon read, a sound failing) */
#define TILE_W    166                        /**< a tile's size */
#define TILE_H    138
#define TILE_GAP  10                         /**< between tiles */

/** the tiles' built-in icons, in ambient_sound()'s order (FontAwesome 5, font_icons_32): shown until (or unless)
 *  Blanket's are read from the card (ambient_icon()) */
static const char *const ICON[AMBIENT_COUNT] = {
    "\xEF\x9C\xBD",   /* cloud-rain */
    "\xEF\x83\xA7",   /* bolt */
    "\xEF\x9C\xAE",   /* wind */
    "\xEF\x9D\xB3",   /* water */
    "\xEF\x81\x83",   /* tint */
    "\xEF\x92\xBA",   /* dove */
    "\xEF\x86\x86",   /* moon */
    "\xEF\x88\xB8",   /* train */
    "\xEF\x88\x9A",   /* ship */
    "\xEF\x99\x8F",   /* city */
    "\xEF\x9E\xB6",   /* mug-hot */
    "\xEF\x81\xAD",   /* fire */
    "\xEF\x87\xBE",   /* chart-area: pink noise, louder low */
    "\xEF\x95\x90",   /* stream: white noise */
};

/** the sounds' credits (Blanket's SOUNDS_LICENSING.md): CC BY and CC BY-SA ask for them */
static const char CREDITS[] =
    "The sounds are Blanket's (github.com/rafaelmardojai/blanket), most edited for it by Porrumentzio:\n"
    "Rain: alex36917, CC BY\n"
    "Storm: Digifish music, CC BY\n"
    "Wind: felix.blume, CC0\n"
    "Waves: Luftrum, CC BY\n"
    "Stream: gluckose, CC0\n"
    "Birds: kvgarlic, CC0\n"
    "Summer night: Lisa Redfern, public domain\n"
    "Train: SDLx, CC BY 3.0\n"
    "Boat: Falcet, CC0\n"
    "City: gezortenplotz, CC BY\n"
    "Coffee shop: stephan, public domain\n"
    "Fireplace: ezwa, public domain\n"
    "Pink noise: Omegatron, CC BY-SA\n"
    "White noise: Jorge Stolfi, CC BY-SA\n"
    "From freesound.org, soundbible.com and Wikimedia Commons; made mono at 24 kHz, the same loudness, "
    "looped and Opus-encoded by tools/ambient_sounds.py.";

static lv_obj_t *s_tile[AMBIENT_COUNT];     /**< the tiles */
static lv_obj_t *s_icon[AMBIENT_COUNT];     /**< their built-in icons */
static lv_obj_t *s_img[AMBIENT_COUNT];      /**< their icons from the card (hidden until read) */
static lv_image_dsc_t s_dsc[AMBIENT_COUNT]; /**< those icons, as LVGL images (A8: drawn in the image's recolour) */
static lv_obj_t *s_name[AMBIENT_COUNT];     /**< their names */
static lv_obj_t *s_vol[AMBIENT_COUNT];      /**< their volume bars (shown only: a tap opens the volume dialog) */
static lv_obj_t *s_hit[AMBIENT_COUNT];      /**< the tap area around a bar, larger than it */
static lv_obj_t *s_why[AMBIENT_COUNT];      /**< "Not flashed" (instead of the bar) */
static lv_obj_t *s_dlg_lbl;                 /**< the volume dialog's value ("60%"; NULL: no dialog) */
static int s_dlg_i;                         /**< the sound the dialog sets */
static lv_obj_t *s_play;                    /**< Play / Pause */
static lv_obj_t *s_master;                  /**< the mix's volume */
static lv_obj_t *s_foot;                    /**< the credits line, or where the files go */
static lv_timer_t *s_timer;                 /**< poll(), while the page is shown */

/**
 * @brief Saves the mix in the settings (only what changed is written).
 */
static void save(void)
{
    char text[STORE_AMBIENT_LEN];
    ambient_get_text(text, sizeof(text));
    store_set_ambient(text);
    store_set_ambient_volume(ambient_master());
}

/**
 * @brief How many sounds are in the mix.
 * @return 0..AMBIENT_COUNT
 */
static int on_count(void)
{
    int n = 0;
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        n += is_ambient_on(i);
    }
    return n;
}

/**
 * @brief Draws the tiles, Play / Pause and the line at the bottom from the sounds' state.
 */
static void refresh(void)
{
    if (!s_play) {
        return;
    }
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        bool here = is_ambient_present(i), on = is_ambient_on(i), bad = here && on && is_ambient_failed(i);
        lv_obj_set_state(s_tile[i], LV_STATE_CHECKED, on && here);
        lv_obj_set_state(s_tile[i], LV_STATE_DISABLED, !here);
        lv_color_t fg = on && here ? lv_color_white() : C_TEXT;
        lv_obj_set_style_text_color(s_icon[i], fg, 0);
        lv_obj_set_style_image_recolor(s_img[i], fg, 0);
        /* the bar on a lit (accent) tile: white on a pale track, or it would vanish into the tile */
        lv_obj_set_style_bg_color(s_vol[i], on && here ? lv_color_white() : C_ACCENT, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(s_vol[i], on && here ? lv_color_white() : C_CARD2, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(s_vol[i], on && here ? LV_OPA_40 : LV_OPA_COVER, LV_PART_MAIN);
        const uint8_t *ic = ambient_icon(i);
        if (ic && s_dsc[i].data != ic) {            /* Blanket's icon read: it replaces the built-in one */
            s_dsc[i] = (lv_image_dsc_t) {
                .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = AMBIENT_ICON,
                           .h = AMBIENT_ICON, .stride = AMBIENT_ICON
                          },
                .data_size = AMBIENT_ICON * AMBIENT_ICON,
                .data = ic,
            };
            lv_image_set_src(s_img[i], &s_dsc[i]);
        }
        lv_obj_set_hidden(s_img[i], !ic);
        lv_obj_set_hidden(s_icon[i], ic != NULL);
        lv_obj_set_style_text_color(s_name[i], fg, 0);
        lv_obj_set_hidden(s_vol[i], !here || bad);
        lv_obj_set_hidden(s_hit[i], !here || bad);
        lv_obj_set_hidden(s_why[i], here && !bad);
        lv_label_set_text(s_why[i], bad ? "Can't decode it" : "Not flashed");
        lv_obj_set_style_text_color(s_why[i], bad ? lv_color_white() : C_MUTED, 0);
    }
    bool playing = is_ambient_playing() && on_count();
    lv_label_set_text(lv_obj_get_child(s_play, 0), playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    lv_obj_set_state(s_play, LV_STATE_DISABLED, !on_count());
    lv_obj_set_state(s_play, LV_STATE_CHECKED, playing);
    if (ambient_present_count()) {
        lv_label_set_text(s_foot, "Sounds from Blanket, by their authors (CC0, CC BY, CC BY-SA): "
                          "tap for the credits");
        lv_obj_set_style_text_color(s_foot, C_MUTED, 0);
    } else {
        lv_label_set_text(s_foot, "No sounds in the flash: put sounds.bin (from a release, or extras/) in the "
                          "card's root and restart, or flash a release");
        lv_obj_set_style_text_color(s_foot, C_ORANGE, 0);
    }
}

/**
 * @brief Plays the mix. Gibberlink is switched off first: the two are never on together (the sounds would
 *        drown what its mics listen for; Settings > Sound switching it on pauses the sounds).
 */
static void start(void)
{
    if (is_store_gibberlink()) {
        store_set_gibberlink(false);
        gibberlink_set_enabled(false);
        sudoku_ui_notice("Gibberlink is off while sounds play (Settings > Sound).", 3000);
    }
    ambient_play(true);
}

/**
 * @brief A tile tapped: its sound into the mix (playing it) or out of it.
 * @param[in] e  the event (user data: the sound)
 */
static void tile_cb(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (!is_ambient_present(i)) {
        return;
    }
    bool on = !is_ambient_on(i);
    ambient_set_on(i, on);
    if (on) {
        start();                                       /* (a sound picked: heard at once) */
    } else if (!on_count()) {
        ambient_play(false);
    }
    save();
    refresh();
}

/**
 * @brief The volume dialog's slider: the sound's volume, heard as it moves (and its tile's bar follows).
 * @param[in] e  the event
 */
static void dlg_slider_cb(lv_event_t *e)
{
    int v = lv_slider_get_value(lv_event_get_target_obj(e));
    ambient_set_volume(s_dlg_i, (uint8_t)v);
    lv_bar_set_value(s_vol[s_dlg_i], v, LV_ANIM_OFF);
    lv_label_set_text_fmt(s_dlg_lbl, "%d%%", v);
}

/**
 * @brief The volume dialog's Done: closed, the volume saved.
 * @param[in] e  the event (user data: the dialog)
 */
static void dlg_done_cb(lv_event_t *e)
{
    s_dlg_lbl = NULL;
    save();
    mbox_close_cb(e);
}

/**
 * @brief A tile's volume bar tapped: a dialog with a large slider for that sound's volume.
 * @param[in] e  the event (user data: the sound)
 */
static void vol_tap_cb(lv_event_t *e)
{
    s_dlg_i = (int)(intptr_t)lv_event_get_user_data(e);
    char title[48];
    snprintf(title, sizeof(title), "%s volume", ambient_sound(s_dlg_i)->name);
    lv_obj_t *m = make_msgbox(title, NULL);
    lv_obj_set_width(m, 560);
    lv_obj_t *c = lv_msgbox_get_content(m);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 22, 0);
    s_dlg_lbl = make_label(c, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text_fmt(s_dlg_lbl, "%d%%", ambient_volume(s_dlg_i));
    lv_obj_t *sl = lv_slider_create(c);
    lv_obj_set_size(sl, 440, 20);
    lv_obj_set_style_margin_bottom(sl, 14, 0);
    lv_slider_set_range(sl, 0, 100);
    lv_slider_set_value(sl, ambient_volume(s_dlg_i), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(sl, C_CARD2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, C_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, C_ACCENT, LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 12, LV_PART_KNOB);            /* a big knob */
    lv_obj_set_ext_click_area(sl, 24);
    lv_obj_add_event_cb(sl, dlg_slider_cb, LV_EVENT_VALUE_CHANGED, NULL);
    if (!is_ambient_on(s_dlg_i) || !is_ambient_playing()) {
        make_wrap_text(c, &lv_font_montserrat_16, C_MUTED,
                       is_ambient_on(s_dlg_i) ? "The mix is paused: Play to hear it."
                       : "Not in the mix: tap its tile to play it.");
    }
    msgbox_button(m, "Done", dlg_done_cb, true);
}

/**
 * @brief The mix's volume slider.
 * @param[in] e  the event
 */
static void master_cb(lv_event_t *e)
{
    ambient_set_master((uint8_t)lv_slider_get_value(lv_event_get_target_obj(e)));
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
        save();
    }
}

/**
 * @brief Play / Pause.
 * @param[in] e  the event
 */
static void play_cb(lv_event_t *e)
{
    if (is_ambient_playing()) {
        ambient_play(false);
    } else {
        start();
    }
    refresh();
}

/**
 * @brief The line at the bottom tapped: the sounds' credits.
 * @param[in] e  the event
 */
static void credits_cb(lv_event_t *e)
{
    if (!ambient_present_count()) {
        return;
    }
    lv_obj_t *m = make_msgbox("Sounds' credits", NULL);
    make_wrap_text(lv_msgbox_get_content(m), &lv_font_montserrat_16, C_TEXT, CREDITS);
    lv_obj_set_width(m, 600);
    msgbox_button(m, "OK", mbox_close_cb, true);
}

/**
 * @brief While the page is shown: the tiles follow the icons being read and a sound failing.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    refresh();
}

/**
 * @brief A slider in the page's look.
 * @param[in] parent  where
 * @param[in] w  its width
 * @param[in] value  0..100
 * @param[in] cb  moved and let go
 * @param[in] user  the callback's user data
 * @return the slider
 */
static lv_obj_t *slider(lv_obj_t *parent, int w, int value, lv_event_cb_t cb, void *user)
{
    lv_obj_t *sl = lv_slider_create(parent);
    lv_obj_set_size(sl, w, 12);
    lv_slider_set_range(sl, 0, 100);
    lv_slider_set_value(sl, value, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(sl, C_CARD2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, C_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, C_ACCENT, LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 7, LV_PART_KNOB);             /* a knob a finger can find */
    lv_obj_set_ext_click_area(sl, 14);
    lv_obj_add_event_cb(sl, cb, LV_EVENT_VALUE_CHANGED, user);
    lv_obj_add_event_cb(sl, cb, LV_EVENT_RELEASED, user);
    return sl;
}

/* (documented in ui_ambient.h) */
void ambient_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                                  /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Sounds");
    lv_obj_set_pos(t, 150, 20);

    lv_obj_t *vi = make_label(scr, &lv_font_montserrat_20, C_MUTED);   /* the mix's volume */
    lv_label_set_text(vi, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_pos(vi, 296, 24);
    s_master = slider(scr, 270, ambient_master(), master_cb, NULL);
    lv_obj_set_pos(s_master, 336, 30);

    s_play = make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_PLAY, &lv_font_montserrat_24, play_cb, NULL);   /* (an icon: Play or Pause) */
    lv_obj_set_style_bg_color(s_play, C_ACCENT, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(s_play, lv_color_white(), LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(s_play, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(s_play, LV_OPA_40, LV_STATE_DISABLED);

    for (int i = 0; i < AMBIENT_COUNT; i++) {
        int col = i % 4, row = i / 4;
        lv_obj_t *b = lv_obj_create(scr);
        s_tile[i] = b;
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, TILE_W, TILE_H);
        lv_obj_set_pos(b, 12 + col * (TILE_W + TILE_GAP), 76 + row * (TILE_H + TILE_GAP));
        lv_obj_set_style_radius(b, 14, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, C_CARD, 0);
        lv_obj_set_style_bg_color(b, C_ACCENT, LV_STATE_CHECKED);
        lv_obj_set_style_opa(b, LV_OPA_40, LV_STATE_DISABLED);
        lv_obj_set_clickable(b, true);
        lv_obj_set_scrollable(b, false);
        lv_obj_add_event_cb(b, tile_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        s_icon[i] = make_label(b, &font_icons_32, C_TEXT);
        lv_label_set_text(s_icon[i], ICON[i]);
        lv_obj_align(s_icon[i], LV_ALIGN_TOP_MID, 0, 16);
        s_img[i] = lv_image_create(b);
        lv_obj_set_style_image_recolor_opa(s_img[i], LV_OPA_COVER, 0);
        lv_obj_align(s_img[i], LV_ALIGN_TOP_MID, 0, 12);
        lv_obj_set_hidden(s_img[i], true);
        s_dsc[i].data = NULL;                       /* (set again by refresh: a new image object) */
        s_name[i] = make_label(b, &lv_font_montserrat_18, C_TEXT);
        lv_label_set_text(s_name[i], ambient_sound(i)->name);
        lv_obj_align(s_name[i], LV_ALIGN_TOP_MID, 0, 60);
        s_vol[i] = lv_bar_create(b);                 /* shown only: the tap area below opens the dialog */
        lv_obj_set_size(s_vol[i], TILE_W - 40, 10);
        lv_bar_set_range(s_vol[i], 0, 100);
        lv_bar_set_value(s_vol[i], ambient_volume(i), LV_ANIM_OFF);
        lv_obj_set_style_bg_color(s_vol[i], C_CARD2, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(s_vol[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_clickable(s_vol[i], false);
        lv_obj_align(s_vol[i], LV_ALIGN_BOTTOM_MID, 0, -24);
        s_hit[i] = lv_obj_create(b);                /* the bottom of the tile: the bar and around it */
        lv_obj_remove_style_all(s_hit[i]);
        lv_obj_set_size(s_hit[i], TILE_W, 46);
        lv_obj_align(s_hit[i], LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_clickable(s_hit[i], true);
        lv_obj_add_event_cb(s_hit[i], vol_tap_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        s_why[i] = make_label(b, &lv_font_montserrat_14, C_MUTED);
        lv_obj_align(s_why[i], LV_ALIGN_BOTTOM_MID, 0, -16);
    }

    s_foot = make_label(scr, &lv_font_montserrat_14, C_MUTED);
    lv_obj_set_width(s_foot, SCR_W - 24);
    lv_label_set_long_mode(s_foot, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(s_foot, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_foot, 12, 76 + 4 * TILE_H + 3 * TILE_GAP + 14);
    lv_obj_set_clickable(s_foot, true);
    lv_obj_set_ext_click_area(s_foot, 12);
    lv_obj_add_event_cb(s_foot, credits_cb, LV_EVENT_CLICKED, NULL);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_ambient.h) */
void ambient_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        ambient_rescan();                           /* (the card may have the icons now) */
        for (int i = 0; i < AMBIENT_COUNT; i++) {   /* (the settings may have been loaded since it was built) */
            lv_bar_set_value(s_vol[i], ambient_volume(i), LV_ANIM_OFF);
        }
        lv_slider_set_value(s_master, ambient_master(), LV_ANIM_OFF);
        refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
        save();
    }
}

/* (documented in ui_ambient.h) */
void ambient_home_line(char *buf, size_t n)
{
    if (!is_ambient_playing() || !on_count()) {
        snprintf(buf, n, "Rain, waves, a fire and more");
        return;
    }
    int len = snprintf(buf, n, "Playing: ");
    int shown = 0, more = 0;
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        if (!is_ambient_on(i) || !is_ambient_present(i)) {
            continue;
        }
        if (shown < 2 && len < (int)n) {
            len += snprintf(buf + len, n - len, "%s%s", shown ? ", " : "", ambient_sound(i)->name);
            shown++;
        } else {
            more++;
        }
    }
    if (!shown) {
        snprintf(buf, n, "Rain, waves, a fire and more");
    } else if (more && len < (int)n) {
        snprintf(buf + len, n - len, " +%d", more);
    }
}
