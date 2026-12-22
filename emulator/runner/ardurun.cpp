// ardurun: headless Arduboy test runner on top of the Ardens emulator core.
//
//   ardurun game.hex [--script steps.txt] [--shots DIR] [--data-end N]
//                    [--eeprom FILE] [--frames N] [--quiet]
//
// Runs the real compiled program (cycle-level ATmega32u4 emulation from
// Ardens, https://github.com/tiberiusbrown/Ardens, MIT) at 60 frames per
// second of emulated time, driven by a small script language:
//
//   # comment
//   frames N                 run N frames with no buttons held
//   hold BUTTONS N           hold buttons (e.g. A, UP+B) for N frames
//   press BUTTONS            hold for 3 frames, then release for 3 frames
//   shot NAME                save DIR/NAME.png (4x scale)
//   mark                     forget LED colours and sound seen so far
//   expect-not-blank         screen has some lit pixels
//   expect-blank             screen is all dark
//   expect-led COLOUR        red|green|blue|any|off seen since the last mark
//   expect-sound             a tone played since the last mark
//   expect-silent            no tone since the last mark
//   print-sound              print speaker state and tone activity since mark
//   expect-eeprom ADDR VAL   EEPROM byte (numbers may be 0x hex)
//   poke-eeprom ADDR VAL     write an EEPROM byte (follow with reset to reload)
//   expect-screen-hash HASH  64-bit FNV-1a of display RAM, in hex
//   print-screen-hash        print it (to record a reference)
//   remember                 save the current screen hash
//   expect-changed           screen differs from the remembered one
//   expect-activity          the screen changed in some frame since the last mark
//   expect-unchanged         screen equals the remembered one
//   expect-stack-free N      lowest SP so far leaves >= N bytes above the end
//                            of .data/.bss (found by Ardens, or --data-end)
//   expect-cpu-below N       no frame since the last mark used N% or more of
//                            its time slot (100% = dropped below 60 fps)
//   reset                    reset the CPU (EEPROM is kept, like hardware)
//
// Exit status 0 when every expect passes, 1 on a failed expect, 2 on errors.
#include "absim.hpp"
#include "miniz.h"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace reg = absim::reg;

enum Button : uint8_t { B_UP = 1, B_DOWN = 2, B_LEFT = 4, B_RIGHT = 8, B_A = 16, B_B = 32 };

struct Runner {
  std::unique_ptr<absim::arduboy_t> ab = std::make_unique<absim::arduboy_t>();
  std::string shotsDir = ".";
  uint32_t dataEnd = 0;   // first free RAM address after .data/.bss (from avr-size)
  bool quiet = false;
  int failures = 0;
  uint64_t frame = 0;
  // Seen since the last mark.
  bool seenRed = false, seenGreen = false, seenBlue = false, seenSound = false;
  uint32_t soundEdges = 0;     // waveform changes since the last mark
  uint32_t screenMoves = 0;    // frames whose screen differed from the one before, since mark
  uint64_t lastFrameHash = 0;
  int16_t lastSample = 0;
  uint32_t minSp = 0xFFFF;
  size_t cpuMark = 0;          // frame_cpu_usage entries at the last mark
  uint64_t remembered = 0;     // screen hash saved by "remember"

  bool load(const char* path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return false; }
    std::string err = ab->load_file(path, f);
    if (!err.empty()) { fprintf(stderr, "%s: %s\n", path, err.c_str()); return false; }
    ab->peripherals.display.enable_filter = false;   // crisp pixels for tests
    ab->core_state.cpu.enabled_autobreaks = 0;
    ab->debugger_state.allow_nonstep_breakpoints = false;
    ab->profiler_state.frame_bytes_total = 1024;     // CPU use per screen the game draws
    // Ardens finds the end of .data/.bss in the program; --data-end overrides.
    if (!dataEnd) dataEnd = ab->core_state.cpu.stack_check;
    return true;
  }

  void setButtons(uint8_t b) {
    uint8_t pinf = reg::bit::PINF::PINF7 | reg::bit::PINF::PINF6 |
                   reg::bit::PINF::PINF5 | reg::bit::PINF::PINF4;
    uint8_t pine = reg::bit::PINE::PINE6;
    uint8_t pinb = reg::bit::PINB::PINB4;
    if (b & B_UP)    pinf &= ~reg::bit::PINF::PINF7;
    if (b & B_RIGHT) pinf &= ~reg::bit::PINF::PINF6;
    if (b & B_LEFT)  pinf &= ~reg::bit::PINF::PINF5;
    if (b & B_DOWN)  pinf &= ~reg::bit::PINF::PINF4;
    if (b & B_A)     pine &= ~reg::bit::PINE::PINE6;
    if (b & B_B)     pinb &= ~reg::bit::PINB::PINB4;
    auto& d = ab->core_state.cpu.data;
    // Keep the other port bits as the program left them.
    d[reg::addr::PINF] = (d[reg::addr::PINF] & 0x0F) | pinf;
    d[reg::addr::PINE] = (d[reg::addr::PINE] & ~reg::bit::PINE::PINE6) | pine;
    d[reg::addr::PINB] = (d[reg::addr::PINB] & ~reg::bit::PINB::PINB4) | pinb;
  }

  // Run one 60 Hz frame of emulated time with buttons held.
  void runFrame(uint8_t buttons) {
    // Split the frame so the LED is sampled several times.
    constexpr uint64_t FRAME_PS = uint64_t(1e12 / 60);
    for (int part = 0; part < 4; part++) {
      setButtons(buttons);
      ab->advance(FRAME_PS / 4);
      uint8_t r, g, b;
      ab->core_state.cpu.led_rgb(r, g, b);
      if (r > 64) seenRed = true;
      if (g > 64) seenGreen = true;
      if (b > 64) seenBlue = true;
    }
    auto& snd = ab->core_state.cpu.sound_buffer;
    for (int16_t s : snd)
      if (s != lastSample) { soundEdges++; lastSample = s; }
    if (soundEdges >= 8) seenSound = true;   // a tone, not a single click
    snd.clear();
    ab->core_state.cpu.serial_bytes.clear();
    if (ab->core_state.cpu.min_stack < minSp) minSp = ab->core_state.cpu.min_stack;
    uint64_t h = screenHash();
    if (h != lastFrameHash) { screenMoves++; lastFrameHash = h; }
    frame++;
  }

  uint8_t pixel(int x, int y) { return ab->peripherals.display.filtered_pixels[y * 128 + x]; }

  bool blank() {
    for (int i = 0; i < 8192; i++)
      if (ab->peripherals.display.filtered_pixels[i] > 64) return false;
    return true;
  }

  uint64_t screenHash() {
    uint64_t h = 14695981039346656037ULL;
    for (uint8_t b : ab->peripherals.display.ram) { h ^= b; h *= 1099511628211ULL; }
    return h;
  }

  bool shot(const std::string& name) {
    const int S = 4;
    std::vector<uint8_t> img(128 * S * 64 * S);
    for (int y = 0; y < 64 * S; y++)
      for (int x = 0; x < 128 * S; x++) img[y * 128 * S + x] = pixel(x / S, y / S);
    size_t len = 0;
    void* png = tdefl_write_image_to_png_file_in_memory_ex(img.data(), 128 * S, 64 * S, 1, &len, 6, MZ_FALSE);
    if (!png) { fprintf(stderr, "png encode failed\n"); return false; }
    std::string path = shotsDir + "/" + name + ".png";
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path.c_str()); mz_free(png); return false; }
    fwrite(png, 1, len, f);
    fclose(f);
    mz_free(png);
    if (!quiet) printf("  shot %s\n", path.c_str());
    return true;
  }

  void check(bool ok, int line, const std::string& what) {
    if (ok) {
      if (!quiet) printf("  ok   line %d: %s\n", line, what.c_str());
    } else {
      printf("  FAIL line %d (frame %" PRIu64 "): %s\n", line, frame, what.c_str());
      failures++;
    }
  }
};

static bool parseButtons(const std::string& s, uint8_t& out) {
  out = 0;
  std::stringstream ss(s);
  std::string tok;
  while (std::getline(ss, tok, '+')) {
    if (tok == "UP") out |= B_UP;
    else if (tok == "DOWN") out |= B_DOWN;
    else if (tok == "LEFT") out |= B_LEFT;
    else if (tok == "RIGHT") out |= B_RIGHT;
    else if (tok == "A") out |= B_A;
    else if (tok == "B") out |= B_B;
    else if (tok == "NONE") {}
    else return false;
  }
  return true;
}

static int runScript(Runner& r, std::istream& in) {
  std::string line;
  int lineNo = 0;
  while (std::getline(in, line)) {
    lineNo++;
    size_t hash = line.find('#');
    if (hash != std::string::npos) line = line.substr(0, hash);
    std::stringstream ss(line);
    std::string cmd;
    if (!(ss >> cmd)) continue;

    if (cmd == "frames") {
      int n = 0; ss >> n;
      for (int i = 0; i < n; i++) r.runFrame(0);
    } else if (cmd == "hold" || cmd == "press") {
      std::string b; uint8_t mask; ss >> b;
      if (!parseButtons(b, mask)) { fprintf(stderr, "line %d: bad buttons '%s'\n", lineNo, b.c_str()); return 2; }
      int n = 3;
      if (cmd == "hold") ss >> n;
      for (int i = 0; i < n; i++) r.runFrame(mask);
      if (cmd == "press") for (int i = 0; i < 3; i++) r.runFrame(0);
    } else if (cmd == "shot") {
      std::string name; ss >> name;
      if (!r.shot(name)) return 2;
    } else if (cmd == "mark") {
      r.seenRed = r.seenGreen = r.seenBlue = r.seenSound = false;
      r.soundEdges = 0;
      r.screenMoves = 0;
      r.cpuMark = r.ab->profiler_state.frame_cpu_usage.size();
    } else if (cmd == "expect-not-blank") {
      r.check(!r.blank(), lineNo, "screen not blank");
    } else if (cmd == "expect-blank") {
      r.check(r.blank(), lineNo, "screen blank");
    } else if (cmd == "expect-led") {
      std::string c; ss >> c;
      bool ok = c == "red" ? r.seenRed : c == "green" ? r.seenGreen : c == "blue" ? r.seenBlue
              : c == "any" ? (r.seenRed || r.seenGreen || r.seenBlue)
              : c == "off" ? !(r.seenRed || r.seenGreen || r.seenBlue) : false;
      r.check(ok, lineNo, "LED " + c);
    } else if (cmd == "expect-sound") {
      r.check(r.seenSound, lineNo, "sound played");
    } else if (cmd == "print-sound") {
      printf("  sound: speaker pins enabled 0x%X, %u waveform changes since mark\n",
             r.ab->core_state.cpu.sound_enabled, r.soundEdges);
    } else if (cmd == "expect-silent") {
      r.check(!r.seenSound, lineNo, "no sound");
    } else if (cmd == "expect-eeprom") {
      std::string a, v; ss >> a >> v;
      unsigned addr = strtoul(a.c_str(), 0, 0), val = strtoul(v.c_str(), 0, 0);
      unsigned got = addr < 1024 ? r.ab->core_state.cpu.eeprom[addr] : 0xFFFF;
      char buf[96];
      snprintf(buf, sizeof(buf), "EEPROM[%u] == %u (got %u)", addr, val, got);
      r.check(got == val, lineNo, buf);
    } else if (cmd == "expect-screen-hash") {
      std::string h; ss >> h;
      uint64_t want = strtoull(h.c_str(), 0, 16), got = r.screenHash();
      char buf[96];
      snprintf(buf, sizeof(buf), "screen hash %016" PRIx64 " (got %016" PRIx64 ")", want, got);
      r.check(got == want, lineNo, buf);
    } else if (cmd == "remember") {
      r.remembered = r.screenHash();
    } else if (cmd == "expect-changed") {
      r.check(r.screenHash() != r.remembered, lineNo, "screen changed since remember");
    } else if (cmd == "expect-activity") {
      r.check(r.screenMoves > 0, lineNo, "screen changed since mark");
    } else if (cmd == "expect-unchanged") {
      r.check(r.screenHash() == r.remembered, lineNo, "screen unchanged since remember");
    } else if (cmd == "print-screen-hash") {
      printf("  screen-hash=%016" PRIx64 "\n", r.screenHash());
    } else if (cmd == "expect-stack-free") {
      int n = 0; ss >> n;
      if (!r.dataEnd) { fprintf(stderr, "line %d: expect-stack-free needs --data-end\n", lineNo); return 2; }
      int freeBytes = int(r.minSp) - int(r.dataEnd);
      char buf[96];
      snprintf(buf, sizeof(buf), "stack free >= %d bytes (lowest SP 0x%X, %d free)", n, r.minSp, freeBytes);
      r.check(freeBytes >= n, lineNo, buf);
    } else if (cmd == "expect-cpu-below") {
      double limit = 0; ss >> limit;
      auto& use = r.ab->profiler_state.frame_cpu_usage;
      float top = 0;
      double sum = 0;
      for (size_t i = r.cpuMark; i < use.size(); i++) {
        top = std::max(top, use[i]);
        sum += use[i];
      }
      size_t n = use.size() > r.cpuMark ? use.size() - r.cpuMark : 0;
      char buf[128];
      snprintf(buf, sizeof(buf), "CPU < %.0f%% (busiest frame %.1f%%, average %.1f%% of %zu)",
               limit, top * 100, n ? sum / n * 100 : 0.0, n);
      r.check(n && top * 100 < limit, lineNo, buf);
    } else if (cmd == "poke-eeprom") {
      std::string a, v;
      ss >> a >> v;
      unsigned addr = strtoul(a.c_str(), 0, 0);
      if (addr < 1024) r.ab->core_state.cpu.eeprom[addr] = (uint8_t)strtoul(v.c_str(), 0, 0);
    } else if (cmd == "reset") {
      // Ardens' reset() wipes EEPROM like loading a fresh program; a power
      // cycle on hardware keeps it, so save and restore it around the reset.
      auto eeprom = r.ab->core_state.cpu.eeprom;
      r.ab->reset();
      r.ab->core_state.cpu.eeprom = eeprom;
      r.ab->peripherals.display.enable_filter = false;
    } else {
      fprintf(stderr, "line %d: unknown command '%s'\n", lineNo, cmd.c_str());
      return 2;
    }
  }
  return 0;
}

int main(int argc, char** argv) {
  Runner r;
  const char* hex = nullptr;
  const char* script = nullptr;
  int plainFrames = 0;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() -> const char* {
      if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); }
      return argv[++i];
    };
    if (a == "--script") script = next();
    else if (a == "--shots") r.shotsDir = next();
    else if (a == "--data-end") r.dataEnd = strtoul(next(), 0, 0);
    else if (a == "--frames") plainFrames = atoi(next());
    else if (a == "--quiet") r.quiet = true;
    else if (a[0] == '-') { fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    else hex = argv[i];
  }
  if (!hex) {
    fprintf(stderr, "usage: ardurun game.hex [--script steps.txt] [--shots DIR] [--data-end N] [--frames N]\n");
    return 2;
  }
  if (!r.load(hex)) return 2;

  if (plainFrames) for (int i = 0; i < plainFrames; i++) r.runFrame(0);
  if (script) {
    std::ifstream in(script);
    if (!in) { fprintf(stderr, "cannot open %s\n", script); return 2; }
    printf("%s on %s\n", script, hex);
    int rc = runScript(r, in);
    if (rc) return rc;
  }
  printf("  %" PRIu64 " frames, lowest SP 0x%X", r.frame, r.minSp);
  if (r.dataEnd) printf(" (%d bytes free above data)", int(r.minSp) - int(r.dataEnd));
  printf("\n");
  if (r.failures) { printf("%d FAILED\n", r.failures); return 1; }
  printf("PASSED\n");
  return 0;
}
