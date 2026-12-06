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
      ../ZabArduMaze/save.cpp sim.cpp

sim_bin: $(ARDUBOY_SRC) ../ZabArduMaze/*.h ../ZabArduMaze/*.ino mock/*.h
	$(CXX) $(CXXFLAGS) -Imock $(ARDUBOY_SRC) -o $@

sim: sim_bin
	mkdir -p shots
	cd .. && ./test/sim_bin
	python3 ../tools/pgm_to_png.py shots
