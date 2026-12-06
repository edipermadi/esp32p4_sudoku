# PC-side tests of the firmware's plain-C parts (see test_main.c):
#   make -C tests            build and run them (with AddressSanitizer and UBSan)
#   make -C tests golden     print the golden hashes (to pin a deliberate generator change)
#   make -C tests examples   the variant pages' example puzzles (docs/variant-examples.sdx)
#   make -C tests canon      the built-in puzzles' canonical hashes (src/puzzles_canon.c)
#   make -C tests clean
CC      ?= cc
SRC      = ../src
CFLAGS  ?= -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -std=gnu11 \
           -fsanitize=address,undefined -fno-omit-frame-pointer
CPPFLAGS = -I$(SRC) -DSTATS_CAGES_LEN_T=1024
GEN      = $(SRC)/gen_geometry.c $(SRC)/gen_texts.c $(SRC)/gen_solver.c $(SRC)/gen_grade.c $(SRC)/gen_make.c $(SRC)/gen_regions.c $(SRC)/gen_lines.c $(SRC)/gen_hints.c
CORES    = $(SRC)/canon_core.c $(SRC)/search_core.c $(SRC)/plays_search_core.c $(SRC)/avatar_search_core.c $(SRC)/learn_core.c $(SRC)/game_core.c $(SRC)/hint_core.c $(SRC)/share_core.c $(SRC)/daily_core.c $(SRC)/import_parse.c $(SRC)/saver_rain_core.c $(SRC)/saver_attractor_core.c $(SRC)/saver_boids_core.c $(SRC)/saver_lissajous_core.c $(SRC)/saver_pendulum_core.c $(SRC)/saver_automata_core.c $(SRC)/saver_automata3d_core.c $(SRC)/saver_stars_core.c $(SRC)/saver_mandel_core.c $(SRC)/saver_fluid_core.c $(SRC)/saver_ripple_core.c $(SRC)/saver_galaxy_core.c $(SRC)/saver_ising_core.c $(SRC)/saver_cloth_core.c $(SRC)/saver_maze3d_core.c $(SRC)/saver_snake_core.c $(SRC)/saver_hourglass_core.c $(SRC)/saver_galton_core.c $(SRC)/saver_viz_core.c $(SRC)/four_core.c $(SRC)/reversi_core.c $(SRC)/mines_core.c $(SRC)/pairs_core.c $(SRC)/nono_core.c $(SRC)/dots_core.c $(SRC)/slide_core.c $(SRC)/lights_core.c $(SRC)/five_core.c $(SRC)/mancala_core.c $(SRC)/checkers_core.c $(SRC)/sea_core.c $(SRC)/morris_core.c $(SRC)/peg_core.c $(SRC)/spectrum_core.c
OBJS     = test_main.c $(GEN) $(SRC)/puzzles_data.c $(SRC)/puzzles_canon.c $(SRC)/sdx.c $(CORES) $(SRC)/avatar_words.c $(SRC)/avatar_tones.c

run: sudoku_tests
	./sudoku_tests

sudoku_tests: $(OBJS) $(SRC)/generator.h $(SRC)/gen_internal.h $(SRC)/puzzles.h $(SRC)/sdx.h $(CORES:.c=.h)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(OBJS) -lm

# the variant pages' example puzzles: docs/variant-examples.sdx, and their opening steps printed
examples: ../tools/variant_examples.c $(GEN) $(SRC)/sdx.c $(SRC)/generator.h $(SRC)/sdx.h
	$(CC) $(CPPFLAGS) -O2 -o variant_examples ../tools/variant_examples.c $(GEN) $(SRC)/sdx.c
	cd .. && tests/variant_examples docs/variant-examples.sdx

# the built-in puzzles' canonical hashes, worked out once: src/puzzles_canon.c
canon: ../tools/gen_canon.c $(GEN) $(SRC)/canon_core.c $(SRC)/puzzles_data.c $(SRC)/canon_core.h $(SRC)/puzzles.h
	$(CC) $(CPPFLAGS) -O2 -o gen_canon ../tools/gen_canon.c $(GEN) $(SRC)/canon_core.c $(SRC)/puzzles_data.c
	cd .. && tests/gen_canon src/puzzles_canon.c

golden: sudoku_tests
	PRINT_GOLDEN=1 ./sudoku_tests determinism

clean:
	rm -f sudoku_tests variant_examples gen_canon

.PHONY: run golden clean examples
