/**
 * @file build_options.h
 * @brief Features that can be left out of the firmware at build time.
 *
 * Each is on unless the build turns it off: `make VIDEO_EXPORT=0` (the Makefile passes
 * -DSUDOKU_VIDEO_EXPORT=0), or, in the Arduino IDE, the default below changed to 0.
 */
#pragma once

#ifndef SUDOKU_VIDEO_EXPORT
/**
 * @brief Gameplays' MP4 export (a solve's replay saved to the card as an H.264 video). 0 leaves it out: no MP4
 *        button on Gameplays, and the encoder (video_enc.c, mp4_writer.c, replay_video.c, ui_replay_export.c) and
 *        the H.264 library's encoder are not built in. The encoder wants a ~52 KB block of internal RAM free while
 *        it runs (else PSRAM, slower); without it, internal RAM needn't be kept free for that, and can be used up
 *        by other things without breaking anything. Playing MP4s in Files' viewer is not affected.
 */
#define SUDOKU_VIDEO_EXPORT 1
#endif
