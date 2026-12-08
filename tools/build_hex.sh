#!/usr/bin/env bash
# Builds an Arduboy sketch to a .hex with plain avr-gcc, the same way the
# Arduino IDE builds for a Leonardo (the Arduboy's ATmega32u4 board).
#
# Needs: avr-gcc, avr-libc, binutils-avr (apt install gcc-avr avr-libc binutils-avr)
# Fetches ArduinoCore-avr and Arduboy2 into build/deps on first run.
#
# Usage: tools/build_hex.sh [sketch_dir]   (default: ZabArduMaze)
# Output: build/<name>/<name>.hex and .elf, plus an avr-size report.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SKETCH_DIR="$(cd "${1:-$ROOT/ZabArduMaze}" && pwd)"
NAME="$(basename "$SKETCH_DIR")"
DEPS="${DEPS:-$ROOT/build/deps}"
OUT="$ROOT/build/$NAME"
OBJ="$OUT/obj"

fetch() {
  local repo="$1" dir="$2" ref="$3"
  if [ ! -d "$DEPS/$dir" ]; then
    git clone -q --depth 1 --branch "$ref" "https://github.com/$repo" "$DEPS/$dir"
  fi
}
mkdir -p "$DEPS"
fetch arduino/ArduinoCore-avr ArduinoCore-avr 1.8.6
fetch MLXXXp/Arduboy2 Arduboy2 6.0.0

CORE="$DEPS/ArduinoCore-avr/cores/arduino"
VARIANT="$DEPS/ArduinoCore-avr/variants/leonardo"
EEPROM_LIB="$DEPS/ArduinoCore-avr/libraries/EEPROM/src"
ARDUBOY2="$DEPS/Arduboy2/src"

MCU=atmega32u4
DEFS="-DF_CPU=16000000L -DARDUINO=10819 -DARDUINO_AVR_LEONARDO -DARDUINO_ARCH_AVR \
  -DUSB_VID=0x2341 -DUSB_PID=0x8036 -DUSB_MANUFACTURER=\"Unknown\" -DUSB_PRODUCT=\"Arduboy\""
INC="-I$CORE -I$VARIANT -I$EEPROM_LIB -I$ARDUBOY2 -I$SKETCH_DIR"
COMMON="-mmcu=$MCU -Os -g -flto -ffunction-sections -fdata-sections -MMD $DEFS $INC"
CFLAGS="$COMMON -std=gnu11 -fno-fat-lto-objects"
CXXFLAGS="$COMMON -std=gnu++11 -fpermissive -fno-exceptions -fno-threadsafe-statics -Wno-error=narrowing -fno-fat-lto-objects"
SFLAGS="-mmcu=$MCU -x assembler-with-cpp -flto $DEFS $INC"

rm -rf "$OBJ"
mkdir -p "$OBJ/core" "$OBJ/lib" "$OBJ/sketch"

compile() {   # compile <src> <objdir>
  local src="$1" dir="$2" base
  base="$(basename "$src")"
  case "$src" in
    *.c)   avr-gcc $CFLAGS -c "$src" -o "$dir/$base.o" ;;
    *.cpp) avr-g++ $CXXFLAGS -c "$src" -o "$dir/$base.o" ;;
    *.S)   avr-gcc $SFLAGS -c "$src" -o "$dir/$base.o" ;;
  esac
}

# Arduino core -> core.a
for f in "$CORE"/*.c "$CORE"/*.cpp "$CORE"/*.S; do [ -e "$f" ] && compile "$f" "$OBJ/core"; done
avr-gcc-ar rcs "$OBJ/core.a" "$OBJ"/core/*.o

# Arduboy2 library
for f in "$ARDUBOY2"/*.cpp; do compile "$f" "$OBJ/lib"; done

# Sketch: the .ino becomes a .cpp with Arduino.h included first
printf '#include <Arduino.h>\n#line 1 "%s"\n' "$NAME.ino" > "$OBJ/sketch/$NAME.ino.cpp"
cat "$SKETCH_DIR/$NAME.ino" >> "$OBJ/sketch/$NAME.ino.cpp"
compile "$OBJ/sketch/$NAME.ino.cpp" "$OBJ/sketch"
for f in "$SKETCH_DIR"/*.cpp; do [ -e "$f" ] && compile "$f" "$OBJ/sketch"; done

avr-gcc -mmcu=$MCU -Os -g -flto -fuse-linker-plugin -Wl,--gc-sections \
  -o "$OUT/$NAME.elf" "$OBJ"/sketch/*.o "$OBJ"/lib/*.o "$OBJ/core.a" -lm
avr-objcopy -O ihex -R .eeprom "$OUT/$NAME.elf" "$OUT/$NAME.hex"

echo "Built $OUT/$NAME.hex"
avr-size -C --mcu=$MCU "$OUT/$NAME.elf" | grep -E "Program|Data"
