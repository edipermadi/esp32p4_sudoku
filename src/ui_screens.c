/**
 * @file ui_screens.c
 * @brief The screens: their registry (screen_home() and the others), the dark or light look applied by rebuilding them all, and the screens other modules draw (Wi-Fi, System monitor, Files, Sounds, Games and the mini games, Tools, Spectrum analyzer).
 */
#include "ui_settings.h"

/* this file's own functions, in any order */
static void sysmon_back_cb(lv_event_t *e);
static void files_back_cb(lv_event_t *e);
static void ambient_back_cb(lv_event_t *e);
static void games_back_cb(lv_event_t *e);
static void four_back_cb(lv_event_t *e);
static void reversi_back_cb(lv_event_t *e);
static void mines_back_cb(lv_event_t *e);
static void pairs_back_cb(lv_event_t *e);
static void nono_back_cb(lv_event_t *e);
static void dots_back_cb(lv_event_t *e);
static void slide_back_cb(lv_event_t *e);
static void lights_back_cb(lv_event_t *e);
static void five_back_cb(lv_event_t *e);
static void mancala_back_cb(lv_event_t *e);
static void checkers_back_cb(lv_event_t *e);
static void sea_back_cb(lv_event_t *e);
static void morris_back_cb(lv_event_t *e);
static void peg_back_cb(lv_event_t *e);
static void tools_back_cb(lv_event_t *e);
static void spectrum_back_cb(lv_event_t *e);

static bool s_dark = true;                          /**< the dark look is on (dark mode, or night mode now) */
static lv_obj_t *scr_home;                          /**< the Home screen */
static lv_obj_t *scr_list;                          /**< the Puzzles screen */
static lv_obj_t *scr_stats;                         /**< the Statistics screen */
static lv_obj_t *scr_settings;                      /**< the Settings screen */
static lv_obj_t *scr_wifi;                          /**< the Wi-Fi screen */
static lv_obj_t *scr_profile;                       /**< the Players screen */
static lv_obj_t *scr_history;                       /**< the History screen */
static lv_obj_t *scr_game;                          /**< the game screen */
static lv_obj_t *scr_sysmon;                        /**< the system monitor screen */
static lv_obj_t *scr_files;                         /**< the file browser screen */
static lv_obj_t *scr_ambient;                       /**< the Sounds screen */
static lv_obj_t *scr_games;                         /**< the Games screen */
static lv_obj_t *scr_four;                          /**< the Four in a row screen */
static lv_obj_t *scr_reversi;                       /**< the Reversi screen */
static lv_obj_t *scr_mines;                         /**< the Mines screen */
static lv_obj_t *scr_pairs;                         /**< the Pairs screen */
static lv_obj_t *scr_nono;                        /**< the Nonogram screen */
static lv_obj_t *scr_dots;                        /**< the Dots and Boxes screen */
static lv_obj_t *scr_slide;                       /**< the Sliding tiles screen */
static lv_obj_t *scr_lights;                      /**< the Lights Out screen */
static lv_obj_t *scr_five;                        /**< the Five in a row screen */
static lv_obj_t *scr_mancala;                     /**< the Mancala screen */
static lv_obj_t *scr_checkers;                    /**< the Checkers screen */
static lv_obj_t *scr_sea;                         /**< the Sea battle screen */
static lv_obj_t *scr_morris;                      /**< the Morris screen */
static lv_obj_t *scr_peg;                         /**< the Peg solitaire screen */
static lv_obj_t *scr_tools;                       /**< the Tools screen */
static lv_obj_t *scr_spectrum;                    /**< the Spectrum analyzer screen */

/**
 * @brief The system monitor's back button: Home.
 * @param[in] e  the LVGL event (its target is the control)
 */
static void sysmon_back_cb(lv_event_t *e)
{
    sysmon_ui_set_shown(false);
    lv_screen_load(scr_home);                       /* (opened from the Home menu) */
}

/**
 * @brief The file browser's back button: Home.
 * @param[in] e  the LVGL event (its target is the control)
 */
static void files_back_cb(lv_event_t *e)
{
    file_ui_set_shown(false);
    lv_screen_load(scr_home);                       /* (opened from the Home menu) */
}

/**
 * @brief The Sounds screen's back button: Home (the mix plays on).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void ambient_back_cb(lv_event_t *e)
{
    ambient_ui_set_shown(false);
    show_home();                                    /* (its Sounds line: what's playing) */
}

/**
 * @brief Builds the Sounds screen (ui_ambient.c).
 */
void build_ambient(void)
{
    scr_ambient = make_screen();
    ambient_ui_create(scr_ambient, ambient_back_cb);
}

/**
 * @brief The Games screen's back button: Home.
 * @param[in] e  the LVGL event (its target is the control)
 */
static void games_back_cb(lv_event_t *e)
{
    show_home();
}

/**
 * @brief Builds the Games screen (ui_games.c).
 */
void build_games(void)
{
    scr_games = make_screen();
    static const games_ui_cbs_t CBS = {four_open_cb, reversi_open_cb, mines_open_cb, pairs_open_cb, nono_open_cb,
                                       dots_open_cb, slide_open_cb, lights_open_cb, five_open_cb, mancala_open_cb,
                                       checkers_open_cb, sea_open_cb, morris_open_cb, peg_open_cb
                                      };
    games_ui_create(scr_games, games_back_cb, &CBS);
}

/**
 * @brief Four in a row's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void four_back_cb(lv_event_t *e)
{
    four_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Four in a row screen (ui_four.c).
 */
void build_four(void)
{
    scr_four = make_screen();
    four_ui_create(scr_four, four_back_cb);
}

/**
 * @brief Reversi's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void reversi_back_cb(lv_event_t *e)
{
    reversi_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Reversi screen (ui_reversi.c).
 */
void build_reversi(void)
{
    scr_reversi = make_screen();
    reversi_ui_create(scr_reversi, reversi_back_cb);
}

/**
 * @brief Mines' back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void mines_back_cb(lv_event_t *e)
{
    mines_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Mines screen (ui_mines.c).
 */
void build_mines(void)
{
    scr_mines = make_screen();
    mines_ui_create(scr_mines, mines_back_cb);
}

/**
 * @brief Pairs' back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void pairs_back_cb(lv_event_t *e)
{
    pairs_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Pairs screen (ui_pairs.c).
 */
void build_pairs(void)
{
    scr_pairs = make_screen();
    pairs_ui_create(scr_pairs, pairs_back_cb);
}

/**
 * @brief The Nonogram's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void nono_back_cb(lv_event_t *e)
{
    nono_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Nonogram screen (ui_nono.c).
 */
void build_nono(void)
{
    scr_nono = make_screen();
    nono_ui_create(scr_nono, nono_back_cb);
}

/**
 * @brief Dots and Boxes' back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void dots_back_cb(lv_event_t *e)
{
    dots_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Dots and Boxes screen (ui_dots.c).
 */
void build_dots(void)
{
    scr_dots = make_screen();
    dots_ui_create(scr_dots, dots_back_cb);
}

/**
 * @brief The Sliding tiles screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void slide_back_cb(lv_event_t *e)
{
    slide_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Sliding tiles screen (ui_slide.c).
 */
void build_slide(void)
{
    scr_slide = make_screen();
    slide_ui_create(scr_slide, slide_back_cb);
}

/**
 * @brief The Lights Out screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void lights_back_cb(lv_event_t *e)
{
    lights_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Lights Out screen (ui_lights.c).
 */
void build_lights(void)
{
    scr_lights = make_screen();
    lights_ui_create(scr_lights, lights_back_cb);
}

/**
 * @brief The Five in a row screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void five_back_cb(lv_event_t *e)
{
    five_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Five in a row screen (ui_five.c).
 */
void build_five(void)
{
    scr_five = make_screen();
    five_ui_create(scr_five, five_back_cb);
}

/**
 * @brief The Mancala screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void mancala_back_cb(lv_event_t *e)
{
    mancala_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Mancala screen (ui_mancala.c).
 */
void build_mancala(void)
{
    scr_mancala = make_screen();
    mancala_ui_create(scr_mancala, mancala_back_cb);
}

/**
 * @brief The Checkers screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void checkers_back_cb(lv_event_t *e)
{
    checkers_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Checkers screen (ui_checkers.c).
 */
void build_checkers(void)
{
    scr_checkers = make_screen();
    checkers_ui_create(scr_checkers, checkers_back_cb);
}

/**
 * @brief The Sea battle screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void sea_back_cb(lv_event_t *e)
{
    sea_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Sea battle screen (ui_sea.c).
 */
void build_sea(void)
{
    scr_sea = make_screen();
    sea_ui_create(scr_sea, sea_back_cb);
}

/**
 * @brief The Morris screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void morris_back_cb(lv_event_t *e)
{
    morris_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Morris screen (ui_morris.c).
 */
void build_morris(void)
{
    scr_morris = make_screen();
    morris_ui_create(scr_morris, morris_back_cb);
}

/**
 * @brief The Peg solitaire screen's back button: the Games screen (the game waits there).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void peg_back_cb(lv_event_t *e)
{
    peg_ui_set_shown(false);
    games_open_cb(e);
}

/**
 * @brief Builds the Peg solitaire screen (ui_peg.c).
 */
void build_peg(void)
{
    scr_peg = make_screen();
    peg_ui_create(scr_peg, peg_back_cb);
}

/**
 * @brief The Tools screen's back button: Home.
 * @param[in] e  the LVGL event (its target is the control)
 */
static void tools_back_cb(lv_event_t *e)
{
    show_home();
}

/**
 * @brief Builds the Tools screen (ui_tools.c).
 */
void build_tools(void)
{
    scr_tools = make_screen();
    static const tools_ui_cbs_t CBS = {spectrum_open_cb, notes_open_cb};
    tools_ui_create(scr_tools, tools_back_cb, &CBS);
}

/**
 * @brief The Spectrum analyzer's back button: the Tools screen (the microphones let go).
 * @param[in] e  the LVGL event (its target is the control)
 */
static void spectrum_back_cb(lv_event_t *e)
{
    spectrum_ui_set_shown(false);
    tools_open_cb(e);
}

/**
 * @brief Builds the Spectrum analyzer screen (ui_spectrum.c).
 */
void build_spectrum(void)
{
    scr_spectrum = make_screen();
    spectrum_ui_create(scr_spectrum, spectrum_back_cb);
}

/**
 * @brief Builds the Wi-Fi screen (ui_wifi.c).
 */
void build_wifi(void)
{
    scr_wifi = make_screen();
    wifi_ui_create(scr_wifi, wifi_back_cb);
}

/**
 * @brief Builds the system monitor screen (ui_sysmon.c).
 */
void build_sysmon(void)
{
    scr_sysmon = make_screen();
    sysmon_ui_create(scr_sysmon, sysmon_back_cb);
}

/**
 * @brief Builds the file browser screen (ui_file.c).
 */
void build_files(void)
{
    scr_files = make_screen();
    file_ui_create(scr_files, files_back_cb);
}

/**
 * @brief Switches to the dark or light look and rebuilds every screen in it.
 *
 * Builds the palette and LVGL theme, rebuilds every screen around the current state (none of which lives
 * in the widgets), shows the new copy of the screen that was open (Home at start-up) and deletes the old
 * screens later (this may be running in one of their events).
 * @param[in] dark  the dark look (dark mode, or night mode now)
 */
void apply_theme(bool dark)
{
    s_dark = dark;
    palette_build(dark, store_accent());
    lv_display_t *disp = lv_display_get_default();
    lv_display_set_theme(disp, lv_theme_default_init(disp, C_ACCENT, C_ORANGE, dark, &lv_font_montserrat_16));

    lv_obj_t *old_home = scr_home, *old_list = scr_list, *old_settings = scr_settings, *old_game = scr_game;
    lv_obj_t *old_stats = scr_stats, *old_wifi = scr_wifi, *old_profile = scr_profile, *old_history = scr_history;
    lv_obj_t *old_plays = screen_plays(), *old_trophy = screen_trophy(), *old_sysmon = scr_sysmon, *old_files = scr_files;
    lv_obj_t *old_ambient = scr_ambient, *old_games = scr_games, *old_four = scr_four;
    lv_obj_t *old_reversi = scr_reversi, *old_mines = scr_mines, *old_pairs = scr_pairs;
    lv_obj_t *old_nono = scr_nono, *old_dots = scr_dots, *old_slide = scr_slide;
    lv_obj_t *old_lights = scr_lights, *old_five = scr_five, *old_mancala = scr_mancala;
    lv_obj_t *old_checkers = scr_checkers, *old_sea = scr_sea, *old_morris = scr_morris, *old_peg = scr_peg;
    lv_obj_t *old_tools = scr_tools, *old_spectrum = scr_spectrum;
    lv_obj_t *act = lv_screen_active();

    build_game();
    splash_built(1);                                /* (start-up: the loading bar) */
    build_list();
    splash_built(2);
    build_home();
    splash_built(3);
    build_stats();
    splash_built(4);
    build_settings();
    splash_built(5);
    build_wifi();
    splash_built(6);
    build_sysmon();
    splash_built(7);
    build_files();
    splash_built(8);
    build_profile();
    splash_built(9);
    build_history();
    splash_built(10);
    build_plays();
    splash_built(11);
    build_trophies();
    splash_built(12);
    build_ambient();
    splash_built(13);
    build_games();
    splash_built(14);
    build_four();
    splash_built(15);
    build_reversi();
    splash_built(16);
    build_mines();
    splash_built(17);
    build_pairs();
    splash_built(18);
    build_nono();
    splash_built(19);
    build_dots();
    splash_built(20);
    build_slide();
    splash_built(21);
    build_lights();
    splash_built(22);
    build_five();
    splash_built(23);
    build_mancala();
    splash_built(24);
    build_checkers();
    splash_built(25);
    build_sea();
    splash_built(26);
    build_morris();
    splash_built(27);
    build_peg();
    splash_built(28);
    build_tools();
    splash_built(29);
    build_spectrum();
    splash_built(30);
    if (game_id() != STORE_NO_GAME) {
        lv_obj_set_state(game_notes_btn(), LV_STATE_CHECKED, is_game_notes_mode());
        lv_obj_set_hidden(game_pause_ovl(), !is_game_paused());
        compute_conflicts();
        refresh_board();
        update_header();
    }
    refresh_list();
    refresh_home();
    refresh_stats();
    splash_built(31);
    lv_obj_t *to = act && act == old_game     ? scr_game
                   : act && act == old_stats    ? scr_stats
                   : act && act == old_wifi     ? scr_wifi
                   : act && act == old_sysmon   ? scr_sysmon
                   : act && act == old_files    ? scr_files
                   : act && act == old_ambient  ? scr_ambient
                   : act && act == old_games    ? scr_games
                   : act && act == old_four     ? scr_four
                   : act && act == old_reversi  ? scr_reversi
                   : act && act == old_mines    ? scr_mines
                   : act && act == old_pairs    ? scr_pairs
                   : act && act == old_nono     ? scr_nono
                   : act && act == old_dots     ? scr_dots
                   : act && act == old_slide    ? scr_slide
                   : act && act == old_lights   ? scr_lights
                   : act && act == old_five     ? scr_five
                   : act && act == old_mancala  ? scr_mancala
                   : act && act == old_checkers ? scr_checkers
                   : act && act == old_sea      ? scr_sea
                   : act && act == old_morris   ? scr_morris
                   : act && act == old_peg      ? scr_peg
                   : act && act == old_tools    ? scr_tools
                   : act && act == old_spectrum ? scr_spectrum
                   : act && act == old_profile  ? scr_profile
                   : act && act == old_history  ? scr_history
                   : act && act == old_plays    ? screen_plays()
                   : act && act == old_trophy   ? screen_trophy()
                   : act && act == old_list     ? scr_list
                   : act && act == old_settings ? scr_settings
                   : scr_home;
    lv_screen_load(to);
    if (to == screen_plays()) {
        plays_ask(gameplays_offset());    /* fill the rebuilt list */
    }
    if (to == screen_trophy()) {
        tr_ask();
    }
    if (to == scr_ambient) {
        ambient_ui_set_shown(true);                 /* (its timer: the rebuilt tiles follow the sounds) */
    }
    if (to == scr_four) {
        four_ui_set_shown(true);                    /* (its timer: the board's moves) */
    }
    if (to == scr_reversi) {
        reversi_ui_set_shown(true);
    }
    if (to == scr_mines) {
        mines_ui_set_shown(true);
    }
    if (to == scr_nono) {
        nono_ui_set_shown(true);
    }
    if (to == scr_dots) {
        dots_ui_set_shown(true);
    }
    if (to == scr_slide) {
        slide_ui_set_shown(true);
    }
    if (to == scr_lights) {
        lights_ui_set_shown(true);
    }
    if (to == scr_five) {
        five_ui_set_shown(true);
    }
    if (to == scr_mancala) {
        mancala_ui_set_shown(true);
    }
    if (to == scr_checkers) {
        checkers_ui_set_shown(true);
    }
    if (to == scr_sea) {
        sea_ui_set_shown(true);
    }
    if (to == scr_morris) {
        morris_ui_set_shown(true);
    }
    if (to == scr_peg) {
        peg_ui_set_shown(true);
    }
    if (to == scr_spectrum) {
        spectrum_ui_set_shown(true);                /* (its timer; the worker runs on) */
    }

    /* the old screens may be running this very event: delete them later */
    if (old_home) {
        lv_obj_delete_async(old_home);
    }
    if (old_list) {
        lv_obj_delete_async(old_list);
    }
    if (old_settings) {
        lv_obj_delete_async(old_settings);
    }
    if (old_stats) {
        lv_obj_delete_async(old_stats);
    }
    if (old_wifi) {
        lv_obj_delete_async(old_wifi);
    }
    if (old_sysmon) {
        lv_obj_delete_async(old_sysmon);
    }
    if (old_files) {
        lv_obj_delete_async(old_files);
    }
    if (old_ambient) {
        lv_obj_delete_async(old_ambient);
    }
    if (old_games) {
        lv_obj_delete_async(old_games);
    }
    if (old_four) {
        lv_obj_delete_async(old_four);
    }
    if (old_reversi) {
        lv_obj_delete_async(old_reversi);
    }
    if (old_mines) {
        lv_obj_delete_async(old_mines);
    }
    if (old_pairs) {
        lv_obj_delete_async(old_pairs);
    }
    if (old_nono) {
        lv_obj_delete_async(old_nono);
    }
    if (old_dots) {
        lv_obj_delete_async(old_dots);
    }
    if (old_slide) {
        lv_obj_delete_async(old_slide);
    }
    if (old_lights) {
        lv_obj_delete_async(old_lights);
    }
    if (old_five) {
        lv_obj_delete_async(old_five);
    }
    if (old_mancala) {
        lv_obj_delete_async(old_mancala);
    }
    if (old_checkers) {
        lv_obj_delete_async(old_checkers);
    }
    if (old_sea) {
        lv_obj_delete_async(old_sea);
    }
    if (old_morris) {
        lv_obj_delete_async(old_morris);
    }
    if (old_peg) {
        lv_obj_delete_async(old_peg);
    }
    if (old_tools) {
        lv_obj_delete_async(old_tools);
    }
    if (old_spectrum) {
        lv_obj_delete_async(old_spectrum);
    }
    if (old_profile) {
        lv_obj_delete_async(old_profile);
    }
    if (old_history) {
        lv_obj_delete_async(old_history);
    }
    if (old_plays) {
        lv_obj_delete_async(old_plays);
    }
    if (old_trophy) {
        lv_obj_delete_async(old_trophy);
    }
    if (old_game) {
        lv_obj_delete_async(old_game);
    }
}

/* ---- accessors: the other UI files reach this file's state through these */
/** @return the dark look is on (dark mode, or night mode now) */
bool is_ui_dark(void) { return s_dark; }

/** @return the Home screen */
lv_obj_t *screen_home(void) { return scr_home; }

/** @brief Sets the Home screen. @param[in] v  the value */
void screen_set_home(lv_obj_t *v) { scr_home = v; }

/** @return the Puzzles screen */
lv_obj_t *screen_list(void) { return scr_list; }

/** @brief Sets the Puzzles screen. @param[in] v  the value */
void screen_set_list(lv_obj_t *v) { scr_list = v; }

/** @return the Statistics screen */
lv_obj_t *screen_stats(void) { return scr_stats; }

/** @brief Sets the Statistics screen. @param[in] v  the value */
void screen_set_stats(lv_obj_t *v) { scr_stats = v; }

/** @return the Settings screen */
lv_obj_t *screen_settings(void) { return scr_settings; }

/** @return the Wi-Fi screen */
lv_obj_t *screen_wifi(void) { return scr_wifi; }

/** @return the Players screen */
lv_obj_t *screen_profile(void) { return scr_profile; }

/** @brief Sets the Players screen. @param[in] v  the value */
void screen_set_profile(lv_obj_t *v) { scr_profile = v; }

/** @return the History screen */
lv_obj_t *screen_history(void) { return scr_history; }

/** @brief Sets the History screen. @param[in] v  the value */
void screen_set_history(lv_obj_t *v) { scr_history = v; }

/** @return the game screen */
lv_obj_t *screen_game(void) { return scr_game; }

/** @brief Sets the game screen. @param[in] v  the value */
void screen_set_game(lv_obj_t *v) { scr_game = v; }

/** @return the system monitor screen */
lv_obj_t *screen_sysmon(void) { return scr_sysmon; }

/** @return the file browser screen */
lv_obj_t *screen_files(void) { return scr_files; }

/** @return the Sounds screen */
lv_obj_t *screen_ambient(void) { return scr_ambient; }

/** @return the Games screen */
lv_obj_t *screen_games(void) { return scr_games; }

/** @return the Four in a row screen */
lv_obj_t *screen_four(void) { return scr_four; }

/** @return the Reversi screen */
lv_obj_t *screen_reversi(void) { return scr_reversi; }

/** @return the Mines screen */
lv_obj_t *screen_mines(void) { return scr_mines; }

/** @return the Pairs screen */
lv_obj_t *screen_pairs(void) { return scr_pairs; }

/** @return the Nonogram screen */
lv_obj_t *screen_nono(void) { return scr_nono; }

/** @return the Dots and Boxes screen */
lv_obj_t *screen_dots(void) { return scr_dots; }

/** @return the Sliding tiles screen */
lv_obj_t *screen_slide(void) { return scr_slide; }

/** @return the Lights Out screen */
lv_obj_t *screen_lights(void) { return scr_lights; }

/** @return the Five in a row screen */
lv_obj_t *screen_five(void) { return scr_five; }

/** @return the Mancala screen */
lv_obj_t *screen_mancala(void) { return scr_mancala; }

/** @return the Checkers screen */
lv_obj_t *screen_checkers(void) { return scr_checkers; }

/** @return the Sea battle screen */
lv_obj_t *screen_sea(void) { return scr_sea; }
/** @return the Morris screen */
lv_obj_t *screen_morris(void) { return scr_morris; }
/** @return the Peg solitaire screen */
lv_obj_t *screen_peg(void) { return scr_peg; }
/** @return the Tools screen */
lv_obj_t *screen_tools(void) { return scr_tools; }
/** @return the Spectrum analyzer screen */
lv_obj_t *screen_spectrum(void) { return scr_spectrum; }
/* (documented in ui_settings.h) */
void screen_set_settings(lv_obj_t *v) { scr_settings = v; }
