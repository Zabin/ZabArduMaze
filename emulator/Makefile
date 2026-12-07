# Headless Arduboy emulator tests, using the Ardens emulator core.
#   make -C emulator          build the runner
#   make -C emulator test     build ZabArduMaze + Arduboy2 examples and run all scripts
#   make -C emulator web      browser player -> build/web/zabardumaze-emulator.html
#   make -C emulator web-test check the player in headless Chromium (Playwright)
ROOT   := $(abspath ..)
DEPS   ?= $(ROOT)/build/deps
ARDENS := $(DEPS)/Ardens
ABUILD := $(ROOT)/build/ardens
BIN    := $(ROOT)/build/ardurun
SHOTS  := $(ROOT)/build/shots

# The debugger build of the Ardens core: unlike the player build it tracks
# the lowest stack pointer, which the stack test needs.
CORELIB := $(ABUILD)/libardensdebuggerlib.a
INC  = -I$(ARDENS)/src -I$(ARDENS)/deps -I$(ARDENS)/deps/bitsery/include \
       -I$(ARDENS)/deps/fmt/include -I$(ARDENS)/deps/miniz -I$(ABUILD)/deps/miniz
LIBS = $(CORELIB) $(ABUILD)/deps/fmt/libfmt.a $(ABUILD)/deps/miniz/libminiz.a

all: $(BIN)

$(ARDENS)/CMakeLists.txt:
	DEPS=$(DEPS) ./fetch_ardens.sh

$(CORELIB): $(ARDENS)/CMakeLists.txt
	cmake -S $(ARDENS) -B $(ABUILD) -DCMAKE_BUILD_TYPE=Release -DARDENS_LIB=ON \
	  -DARDENS_DEBUGGER=OFF -DARDENS_PLAYER=OFF -DARDENS_FLASHCART=OFF \
	  -DARDENS_ELF_DEBUG=OFF -DARDENS_SDL=OFF > /dev/null
	cmake --build $(ABUILD) --target ardensdebuggerlib -j8

$(BIN): runner/ardurun.cpp $(CORELIB)
	$(CXX) -std=c++17 -O2 $(INC) runner/ardurun.cpp $(LIBS) -o $@

# --- programs under test ---
HEX_GAME  := $(ROOT)/build/ZabArduMaze/ZabArduMaze.hex
HEX_HELLO := $(ROOT)/build/HelloWorld/HelloWorld.hex
HEX_BTN   := $(ROOT)/build/Buttons/Buttons.hex

$(HEX_GAME): $(wildcard $(ROOT)/ZabArduMaze/*)
	DEPS=$(DEPS) $(ROOT)/tools/build_hex.sh $(ROOT)/ZabArduMaze > /dev/null
$(HEX_HELLO):
	DEPS=$(DEPS) $(ROOT)/tools/build_hex.sh $(DEPS)/Arduboy2/examples/HelloWorld > /dev/null
$(HEX_BTN):
	DEPS=$(DEPS) $(ROOT)/tools/build_hex.sh $(DEPS)/Arduboy2/examples/Buttons > /dev/null

test: $(BIN) $(HEX_GAME) $(HEX_HELLO) $(HEX_BTN)
	mkdir -p $(SHOTS)
	$(BIN) $(HEX_HELLO) --script tests/helloworld.txt --shots $(SHOTS)
	$(BIN) $(HEX_BTN) --script tests/buttons.txt --shots $(SHOTS)
	$(BIN) $(HEX_GAME) --script tests/zabardumaze.txt --shots $(SHOTS) \
	  --data-end $$($(ROOT)/tools/data_end.sh $(ROOT)/build/ZabArduMaze/ZabArduMaze.elf)
	$(BIN) $(HEX_GAME) --script tests/hunter.txt --shots $(SHOTS) --quiet
	$(BIN) $(HEX_GAME) --script tests/soak.txt --shots $(SHOTS) --quiet \
	  --data-end $$($(ROOT)/tools/data_end.sh $(ROOT)/build/ZabArduMaze/ZabArduMaze.elf)

WEB := $(ROOT)/build/web/zabardumaze-emulator.html

web:
	DEPS=$(DEPS) web/build_web.sh $(WEB)

web-test: web
	mkdir -p $(SHOTS)
	node web/test_player.js $(WEB) $(SHOTS)

.PHONY: all test web web-test
