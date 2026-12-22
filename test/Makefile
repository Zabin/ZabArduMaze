# Builds the pure game logic for the desktop and runs the tests.
#   make -C test
SRC = ../ZabArduMaze/maze.cpp ../ZabArduMaze/world.cpp ../ZabArduMaze/bombs.cpp \
      ../ZabArduMaze/enemies.cpp stub_feedback.cpp host_test.cpp
CXXFLAGS = -std=c++11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all

run: host_test
	./host_test

host_test: $(SRC) ../ZabArduMaze/*.h
	$(CXX) $(CXXFLAGS) $(SRC) -o $@

clean:
	rm -f host_test

# Runs the whole sketch against the Arduboy2 mock and saves screenshots.
ARDUBOY_SRC = ../ZabArduMaze/maze.cpp ../ZabArduMaze/world.cpp ../ZabArduMaze/bombs.cpp \
      ../ZabArduMaze/enemies.cpp ../ZabArduMaze/feedback.cpp ../ZabArduMaze/render.cpp \
      ../ZabArduMaze/save.cpp ../ZabArduMaze/screen.cpp sim.cpp

sim_bin: $(ARDUBOY_SRC) ../ZabArduMaze/*.h ../ZabArduMaze/*.ino mock/*.h
	$(CXX) $(CXXFLAGS) -Imock $(ARDUBOY_SRC) -o $@

sim: sim_bin
	mkdir -p shots
	cd .. && ./test/sim_bin
	python3 ../tools/pgm_to_png.py shots

# Monte Carlo playtesting (see montecarlo.cpp and tools/mc_report.py).
MC_SRC = ../ZabArduMaze/maze.cpp ../ZabArduMaze/world.cpp ../ZabArduMaze/bombs.cpp \
      ../ZabArduMaze/enemies.cpp stub_feedback.cpp montecarlo.cpp

mc: $(MC_SRC) ../ZabArduMaze/*.h
	$(CXX) -std=c++11 -O2 -Wall -Wextra $(MC_SRC) -o $@

mc_debug: $(MC_SRC) ../ZabArduMaze/*.h
	$(CXX) $(CXXFLAGS) $(MC_SRC) -o $@

.PHONY: run sim clean

# Variants of the fuse rule for comparing (config.h WIDE_FUSE_FREE).
mc_fuse_%: $(MC_SRC) ../ZabArduMaze/*.h
	$(CXX) -std=c++11 -O2 -Wall -Wextra -DWIDE_FUSE_FREE=$* $(MC_SRC) -o $@
