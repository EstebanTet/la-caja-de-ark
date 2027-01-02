// The emulator of the app.
//
// Drives the bsnes libretro core (linked statically) on one emulation thread:
// load the ROM, run frames and convert each frame to RGBA. A second thread
// draws the latest one into an ANativeWindow (the top-screen SurfaceView), so
// waiting for the display never delays the sound. Audio goes through a ring buffer
// to an AAudio stream, and the emulation is paced by that buffer (it waits
// while the buffer is full), so sound does not crackle from clock drift. If
// AAudio cannot be opened, frames are paced by the clock instead. Input is a
// button bitmask set from Kotlin. A copy of its memory is left for
// the bottom screen. Save states are taken and restored on the emulation
// thread too, between frames, on request from Kotlin.
//
// The core keeps all of its state, including libco cothreads, on the thread
// that created it, so init, load, run and unload all happen on that thread.

#include <aaudio/AAudio.h>
#include <android/log.h>
#include <android/native_window_jni.h>
#include <jni.h>

#include <algorithm>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "trophies.h"
#include "ark_balance.h"
#include "ark_lamps.h"
#include "ark_panel.h"
#include "ark_pause.h"
#include "light/enlarge.h"
#include "ark_song.h"
#include "ark_talk.h"
#include "ark_words.h"
#include "ark_tell.h"
#include "ark_type.h"
#include "ark_caption.h"
#include "ark_badge.h"
#include "ark_spark.h"
#include "ark_price.h"
#include "ark_reel.h"
#include "ark_count.h"
#include "ark_quill.h"
#include "play_tools.h"
#include "sound_queue.h"
#include "target-libretro/libretro.h"
#ifdef DSNES_SHADERS
#include "shaders/shader_output.h"
#ifdef DSNES_SHADERS
#include <android/bitmap.h>
#include <android/imagedecoder.h>
#include "light/crowd.h"
#include "light/guise.h"
#include "light/painter.h"
#include "light/carried.h"
#include "light/things.h"
#endif
#endif

extern "C" const unsigned char* dsnes_wram();
extern "C" unsigned dsnes_wram_size();
extern "C" unsigned char* dsnes_wram_mut();
extern "C" const unsigned char* dsnes_vram();
extern "C" const unsigned short* dsnes_cgram();
extern "C" int dsnes_screen_light();
extern "C" unsigned char* dsnes_rom_mut();
extern "C" unsigned dsnes_rom_size();
extern "C" const unsigned char* dsnes_sram(unsigned* size);
extern "C" void dsnes_blind(bool on);
extern "C" void dsnes_doze();
extern "C" unsigned char* dsnes_sound_ram();
extern "C" void dsnes_sound_tell(int port, int value);
extern "C" int dsnes_sound_says(int port);
extern "C" int dsnes_sound_register(int which);

#include "ark_plan.h"
#include "wide/wide.h"
#include "wide/fresco.h"

#define LOG_TAG "ArkEmu"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace {

std::string g_saveDir;
std::string g_batteryPath;  // the .srm file the core loads and, on closing, saves
std::string g_systemDir;
std::map<std::string, std::string> g_variables;  // core option defaults

std::atomic<uint32_t> g_buttons{0};  // bit = RETRO_DEVICE_ID_JOYPAD_*
std::atomic<bool> g_running{false};
std::atomic<bool> g_paused{false};

// Only the music of the game is wanted, for the menu before it; see playTheme().
bool g_theme = false;       // set before the thread starts
std::string g_themePath;    // where the moment it begins is kept
uint32_t g_themeButtons = 0;  // emulation thread only
bool g_halted = false;        // emulation thread only: the player has stopped the game with START
int g_themeLoud = 0;          // emulation thread only
int g_songVolume = 100;       // emulation thread only
std::thread g_thread;

std::mutex g_windowMutex;
ANativeWindow* g_window = nullptr;
int g_windowW = 0, g_windowH = 0;

// Stats, read from Kotlin.
std::atomic<float> g_fps{0};          // frames presented per second
std::atomic<float> g_coreMs{0};
std::atomic<int> g_fastVolume{100};  // percent while fast-forwarding (Settings)
std::atomic<int> g_speed{1};          // frames run per paced frame: 1 normal, 2 or 3 fast
std::atomic<bool> g_rewind{false};    // held: play backwards
bool g_skipOutput = false;            // emulation thread only: extra fast-forward frame       // average retro_run time, ms
std::atomic<int> g_frameW{0}, g_frameH{0};
std::atomic<int> g_state{0};          // 0 idle, 1 running, -1 load failed

retro_pixel_format g_pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;

std::atomic<bool> g_cut{false};  // another moment has been loaded

// ---- rewind and cheats ----

constexpr int kRewindEvery = 6;                 // frames between states (0.1 s)
constexpr int kRewindShow = 2;                  // frames each one stays up: 3x speed back
constexpr size_t kRewindBytes = 96u << 20;
dsnes_play::RewindBuffer g_history(kRewindBytes);  // emulation thread only
std::vector<uint8_t> g_historyState;               // emulation thread only
int g_historyWait = 0;
bool g_mute = false;  // emulation thread only: no sound while rewinding

std::mutex g_cheatMutex;
std::vector<dsnes_play::Cheat> g_cheats;
dsnes_play::RomPatches g_romPatches;  // emulation thread only


void applyCheats() {
  std::lock_guard<std::mutex> lock(g_cheatMutex);
  if (!g_cheats.empty()) dsnes_play::applyCheats(g_cheats, dsnes_wram_mut(), dsnes_wram_size());
  g_romPatches.apply(g_cheats, dsnes_rom_mut(), dsnes_rom_size());
}


// Call after each frame of normal play.
void recordHistory() {
  if (++g_historyWait < kRewindEvery) return;
  g_historyWait = 0;
  g_historyState.resize(retro_serialize_size());
  if (g_historyState.empty() ||
      !retro_serialize(g_historyState.data(), g_historyState.size())) return;
  g_history.push(g_historyState.data(), g_historyState.size());
}

ark::Balance g_balance;  // emulation thread only
ark::Talk g_talk;        // too
std::vector<int> g_coming;  // of the word that is being written

void settleWords();
// Shows one earlier frame. At the oldest state the picture stays there.
void rewindFrame() {
  if (g_historyWait > 0) {
    --g_historyWait;
    return;
  }
  g_historyWait = kRewindShow - 1;
  const std::vector<uint8_t>* state = g_history.current();
  if (!state || !retro_unserialize(state->data(), state->size())) return;
  settleWords();
  g_balance.forget();
  g_talk.forget();
  trophies::jump();
  ark_wide_again();
  g_cut = true;
  g_mute = true;
  retro_run();  // draws it; the next step loads an older state anyway
  g_mute = false;
  // retro_run moved one frame on: leave the console exactly at the state.
  retro_unserialize(state->data(), state->size());
  settleWords();
  ark_wide_again();
  g_cut = true;
  g_history.back();
}

// ---- the bottom screen ----
//
// While it looks, the emulation thread leaves here a copy of the memory a few times a second. What it shows is read
// and drawn from the copy, in the thread that asks: the game never waits for a drawing.

ark::Bytes g_romCopy;  // as it was read: the cheats change the other one
ark::Rom g_rom;        // both change only with the emulator stopped
std::atomic<int> g_asked{0};
std::mutex g_shotMutex;
ark::Bytes g_shotRam, g_shotVram;
int g_shotLight = 0;

constexpr int kShotEvery = 6;

void takeShot() {
  std::lock_guard<std::mutex> lock(g_shotMutex);
  g_shotRam.assign(dsnes_wram(), dsnes_wram() + dsnes_wram_size());
  g_shotVram.assign(dsnes_vram(), dsnes_vram() + 0x10000);
  g_shotLight = dsnes_screen_light();
}

void followGame() {
  static int wait = 0;
  if (g_asked <= 0 || --wait > 0) return;
  wait = kShotEvery;
  --g_asked;
  takeShot();
}

bool saveState(const std::string& path);
void saveBattery();
bool handsBusy();

// ---- states saved by themselves ----

std::atomic<bool> g_autosave{false};
std::string g_autosavePrefix;  // files "<prefix>0" to "<prefix>2"; set before starting

// After each frame. On coming to another place, once a minute at most, or after four in the same one; only when
// the player has the control, over the oldest of the three files.
void autosave() {
  static int ticks = 0, saved = -1;
  constexpr int kMinute = 50 * 60;
  ++ticks;
  if (!g_autosave || g_autosavePrefix.empty() || ticks % 10 || ticks < kMinute) return;
  const ark::Game game(g_rom, dsnes_wram());
  if (!game.playing() || game.show() || dsnes_screen_light() < 15 || !game.free() || handsBusy()) return;
  if (game.map() == saved && ticks < 4 * kMinute) return;
  std::string path;
  time_t oldest = 0;
  for (int i = 0; i < 3; ++i) {
    const std::string p = g_autosavePrefix + std::to_string(i);
    struct stat info;
    const time_t when = ::stat(p.c_str(), &info) ? 0 : info.st_mtime;
    if (path.empty() || when < oldest) path = p, oldest = when;
  }
  ticks = 0;
  saved = game.map();
  saveState(path);
  saveBattery();
}

// ---- save states ----

// The game's own save, which the core writes only on closing: Android may not give it the chance.
void saveBattery() {
  if (g_batteryPath.empty()) return;
  unsigned size = 0;
  const unsigned char* data = dsnes_sram(&size);
  if (!data || !size) return;
  const std::vector<unsigned char> now(data, data + size);
  static std::vector<unsigned char> last;
  static std::string lastPath;
  if (now == last && lastPath == g_batteryPath) return;
  const std::string temp = g_batteryPath + ".tmp";
  FILE* f = std::fopen(temp.c_str(), "wb");
  if (!f) return;
  bool ok = std::fwrite(now.data(), 1, now.size(), f) == now.size();
  ok = !std::fclose(f) && ok;
  if (!ok || std::rename(temp.c_str(), g_batteryPath.c_str())) {
    std::remove(temp.c_str());
    return;
  }
  last = now;
  lastPath = g_batteryPath;
}

enum class StateOp { None, Save, Load, Reset, Act };
std::mutex g_stateMutex;
std::condition_variable g_stateCv;
StateOp g_stateOp = StateOp::None;
std::string g_statePath;
bool g_stateOk = false;
std::mutex g_saidMutex;
std::string g_said;  // for who asks
ark::Hands g_hands;  // emulation thread only
ark::Words g_words;  // the Spanish translation, mended
std::atomic<bool> g_wordsAsked{true};
bool g_wordsNow = false;  // emulation thread only
std::mutex g_lookMutex;
ark::Dye g_dyeAsked;
std::shared_ptr<const ark::Face> g_faceAsked;
using Board = std::vector<uint32_t>;  // 1024 x 896, 0xAABBGGRR
std::shared_ptr<const Board> g_boardAsked;
std::atomic<int> g_lookTurn{0};  // grows with each change of those two
int g_lookNow = -1;              // from here on, emulation thread only
ark::Dye g_dye;
std::shared_ptr<const ark::Face> g_face;
std::shared_ptr<const Board> g_board;  // what is behind the list of what is saved
ark::Boxes g_boxes;
ark::Tell g_tell;
std::atomic<int> g_tellAsked{0};  // ark::Tell::Speed, and 8 without the sound of the letters
ark::Type g_type;
std::atomic<int> g_climb{0};
std::atomic<int> g_ease{0};  // bits of ark::Ease
// Whoever is hit is drawn every other frame. A screen that shows one of every two would not show them at all: two and two.
void steadyBlows() {
  static const uint8_t was[] = {0xAD, 0x42, 0x00, 0x4A, 0x90, 0x03, 0x4C, 0xA7, 0xEB, 0x80, 0x0C};
  static const uint8_t is[] = {0xAD, 0x42, 0x00, 0x4A, 0x4A, 0x90, 0x10, 0x4C, 0xA7, 0xEB, 0x0C};
  constexpr size_t at = 0xEB1D;
  uint8_t* rom = dsnes_rom_mut();
  if (rom && dsnes_rom_size() > at + sizeof was && std::equal(was, was + sizeof was, rom + at)) std::copy(is, is + sizeof is, rom + at);
}
void settleWords() { g_words.settle(dsnes_rom_mut(), dsnes_wram_mut()); }
// Emulation thread only. The game and the copy that the panel reads say the same.
void changeLook() {
  if (g_lookNow == g_lookTurn) return;
  {
    std::lock_guard<std::mutex> lock(g_lookMutex);
    g_lookNow = g_lookTurn;
    g_dye = g_dyeAsked;
    g_face = g_faceAsked;
    g_board = g_boardAsked;
  }
  g_boxes.paint(dsnes_rom_mut(), dsnes_rom_size(), g_dye);
  g_tell.set(dsnes_rom_mut(), dsnes_rom_size(), g_tellAsked & 7, g_tellAsked & 8);
}
void changeWords() {
  if (g_wordsNow == g_wordsAsked) return;
  g_wordsNow = !g_wordsNow;
  if (!g_words.put(dsnes_rom_mut(), dsnes_rom_size(), g_wordsNow)) return;
  settleWords();
  g_talk.forget();
  std::lock_guard<std::mutex> lock(g_shotMutex);
  g_words.put(g_romCopy.data(), g_romCopy.size(), g_wordsNow);
}
void forgetGame() {
  g_hands.forget();
  g_balance.forget();
  g_talk.forget();
  trophies::jump();
}
void balance() {
  trophies::frame(dsnes_wram(), dsnes_wram_size());  // before anything here touches it
  g_balance.after(g_rom, dsnes_wram_mut(), (ark::Climb)g_climb.load(), g_ease.load());
  g_talk.after(g_rom, dsnes_wram_mut());
  g_coming = ark::Talk::coming(g_rom, dsnes_wram_mut());
  const auto said = g_talk.take();
  if (said.empty()) return;
  std::lock_guard<std::mutex> lock(g_saidMutex);
  if (g_said.size() > 1u << 16) g_said.clear();  // nobody asks
  for (const auto& l : said) g_said += std::to_string(l.map) + '\t' + l.place + '\t' + l.who + '\t' + l.text + '\n';
}
bool handsBusy() { return g_hands.busy(); }
ark::Deed g_deed;
int g_deedOn = 0, g_answer = 0;
bool g_shotOld = false;  // emulation thread only: paused, and what the panel has is of before

// The last picture of the game, 256x224 or, where it is wide, 342x224 in RGB565: goes beside each state, in "<state>.pic".
std::vector<uint16_t> g_lastPicture;  // emulation thread only

void savePicture(const std::string& statePath) {
  const std::string path = statePath + ".pic";
  FILE* f = g_lastPicture.empty() ? nullptr : std::fopen(path.c_str(), "wb");
  if (!f) {
    std::remove(path.c_str());  // an old one would be of another moment
    return;
  }
  std::fwrite(g_lastPicture.data(), 2, g_lastPicture.size(), f);
  std::fclose(f);
}

uint32_t hiddenAt(int x, int y);

void keepPicture(const uint8_t* data, unsigned width, unsigned height, size_t pitch) {
  static int wait = 0;
  if (--wait > 0 || width < 256 || height < 224 || g_pixelFormat != RETRO_PIXEL_FORMAT_XRGB8888) return;
  wait = 10;
  const unsigned times = height / 224, columns = width / times;
  g_lastPicture.resize(columns * 224);
  for (unsigned y = 0; y < 224; ++y) {
    const auto* row = reinterpret_cast<const uint32_t*>(data + y * times * pitch);
    for (unsigned x = 0; x < columns; ++x) {
      const uint32_t own = times == 1 && ark_wide::played && columns <= ark_wide::kView ? hiddenAt((int)x, (int)y) : 0;
      const uint32_t p = own ? own : row[x * times];
      g_lastPicture[y * columns + x] = (uint16_t)((p >> 8 & 0xf800) | (p >> 5 & 0x7e0) | (p >> 3 & 0x1f));
    }
  }
}

// The game's own saves at that moment, in "<state>.sram": loading a state puts them back, so
// the app only offers to go on from it while they are still the same (GameActivity.kt).
void saveSram(const std::string& statePath) {
  unsigned size = 0;
  const unsigned char* data = dsnes_sram(&size);
  FILE* f = data && size ? std::fopen((statePath + ".sram").c_str(), "wb") : nullptr;
  if (!f) return;
  std::fwrite(data, 1, size, f);
  std::fclose(f);
}

// Where he was at that moment, in "<state>.place": what the game calls it, or "*" in the world outside.
std::string g_lastPlace;  // the name that was last seen: the rooms inside have none of their own

void savePlace(const std::string& statePath) {
  const std::string path = statePath + ".place";
  const ark::Game game(g_rom, dsnes_wram());
  std::string name = game.world() ? "*" : game.place();
  if (name.empty()) name = g_lastPlace;
  FILE* f = name.empty() ? nullptr : std::fopen(path.c_str(), "wb");
  if (!f) {
    std::remove(path.c_str());
    return;
  }
  std::fwrite(name.data(), 1, name.size(), f);
  std::fclose(f);
}

bool saveState(const std::string& path) {
  size_t size = retro_serialize_size();
  if (size == 0) return false;
  std::vector<uint8_t> buf(size);
  if (!retro_serialize(buf.data(), size)) return false;
  std::string tmp = path + ".tmp";
  FILE* f = std::fopen(tmp.c_str(), "wb");
  if (!f) return false;
  bool ok = std::fwrite(buf.data(), 1, size, f) == size;
  ok = std::fclose(f) == 0 && ok;
  if (!ok || std::rename(tmp.c_str(), path.c_str()) != 0) {
    std::remove(tmp.c_str());
    return false;
  }
  savePicture(path);
  savePlace(path);
  saveSram(path);
  return true;
}

bool loadState(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  std::vector<uint8_t> buf;
  uint8_t chunk[64 * 1024];
  size_t n;
  while ((n = std::fread(chunk, 1, sizeof chunk, f)) > 0) buf.insert(buf.end(), chunk, chunk + n);
  std::fclose(f);
  if (buf.empty() || !retro_unserialize(buf.data(), buf.size())) return false;
  g_lastPlace.clear();
  if (FILE* said = std::fopen((path + ".place").c_str(), "rb")) {
    char name[64];
    g_lastPlace.assign(name, std::fread(name, 1, sizeof name, said));
    std::fclose(said);
    if (g_lastPlace == "*") g_lastPlace.clear();
  }
  settleWords();
  ark_wide_again();
  g_cut = true;
  return true;
}

// Runs a pending save / load request. Emulation thread only.
void serviceStateRequest() {
  std::lock_guard<std::mutex> lock(g_stateMutex);
  if (g_stateOp == StateOp::None) return;
  if (g_stateOp == StateOp::Reset) {
    retro_reset();  // like the console's reset button
    g_stateOk = true;
    forgetGame();
    LOGI("reset");
  } else if (g_stateOp == StateOp::Act) {
    g_answer = g_hands.act(g_rom, dsnes_wram_mut(), g_deed, g_deedOn);
    g_stateOk = true;
  } else {
    if (g_stateOp == StateOp::Load) forgetGame();
    g_stateOk = g_stateOp == StateOp::Save ? saveState(g_statePath) : loadState(g_statePath);
    LOGI("%s state %s: %s", g_stateOp == StateOp::Save ? "save" : "load", g_statePath.c_str(),
         g_stateOk ? "ok" : "failed");
  }
  g_shotOld = true;
  g_stateOp = StateOp::None;
  g_stateCv.notify_all();
}

// Asks the emulation thread to save or load, and waits (at most 5 s).
bool requestState(StateOp op, std::string path) {
  std::unique_lock<std::mutex> lock(g_stateMutex);
  if (g_state.load() != 1 || g_stateOp != StateOp::None) return false;
  g_stateOp = op;
  g_statePath = std::move(path);
  g_stateOk = false;
  bool done = g_stateCv.wait_for(lock, std::chrono::seconds(5), [] { return g_stateOp == StateOp::None; });
  if (!done) {
    g_stateOp = StateOp::None;
    return false;
  }
  return g_stateOk;
}

// ---- audio (sound_queue.h) ----

constexpr int kSampleRate = dsnes_sound::SoundQueue::kRate;  // bsnes libretro SAMPLERATE
dsnes_sound::SoundQueue g_sound;
AAudioStream* g_stream = nullptr;      // emulation thread only
int g_streamXruns = 0;                 // emulation thread only
std::atomic<bool> g_audioOk{false};
std::atomic<bool> g_audioLost{false};  // the output device changed or vanished: open it again

aaudio_data_callback_result_t audioCallback(AAudioStream*, void*, void* audioData, int32_t numFrames) {
  g_sound.read(static_cast<int16_t*>(audioData), (uint32_t)numFrames);
  return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void audioError(AAudioStream*, void*, aaudio_result_t error) {
  // Paced by the clock until there is another stream; it cannot be closed from here.
  LOGE("AAudio error %d", error);
  g_audioOk = false;
  g_audioLost = true;
}

void openAudio() {
  AAudioStreamBuilder* b = nullptr;
  if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return;
  AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
  AAudioStreamBuilder_setChannelCount(b, 2);
  AAudioStreamBuilder_setSampleRate(b, kSampleRate);
  AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
  AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
  AAudioStreamBuilder_setDataCallback(b, audioCallback, nullptr);
  AAudioStreamBuilder_setErrorCallback(b, audioError, nullptr);
  aaudio_result_t res = AAudioStreamBuilder_openStream(b, &g_stream);
  AAudioStreamBuilder_delete(b);
  if (res != AAUDIO_OK) {
    LOGE("AAudio open failed: %s", AAudio_convertResultToText(res));
    g_stream = nullptr;
    return;
  }
  if (AAudioStream_getSampleRate(g_stream) != kSampleRate) {
    // No resampler yet: without 48 kHz the pitch would be wrong.
    LOGE("AAudio gave %d Hz, not %d", AAudioStream_getSampleRate(g_stream), kSampleRate);
    AAudioStream_close(g_stream);
    g_stream = nullptr;
    return;
  }
  const int burst = std::max(AAudioStream_getFramesPerBurst(g_stream), 1);
  AAudioStream_setBufferSizeInFrames(g_stream, burst * 2);
  g_streamXruns = 0;
  g_sound.open((uint32_t)burst);
  if (AAudioStream_requestStart(g_stream) == AAUDIO_OK) g_audioOk = true;
}

void closeAudio() {
  g_audioOk = false;
  g_audioLost = false;
  if (g_stream) {
    AAudioStream_requestStop(g_stream);
    AAudioStream_close(g_stream);
    g_stream = nullptr;
  }
}

// Once per second of play.
void tendAudio() {
  if (g_audioLost) {
    closeAudio();
    openAudio();
    g_audioLost = !g_audioOk;  // later again
    return;
  }
  if (!g_audioOk) return;
  g_sound.everySecond();
  const int xruns = AAudioStream_getXRunCount(g_stream);  // the callback itself came late
  if (xruns > g_streamXruns) {
    AAudioStream_setBufferSizeInFrames(
        g_stream, AAudioStream_getBufferSizeInFrames(g_stream) + AAudioStream_getFramesPerBurst(g_stream));
  }
  g_streamXruns = xruns;
}

void logPrintf(enum retro_log_level level, const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  int prio = level >= RETRO_LOG_ERROR ? ANDROID_LOG_ERROR
             : level >= RETRO_LOG_WARN ? ANDROID_LOG_WARN
                                        : ANDROID_LOG_INFO;
  __android_log_vprint(prio, "bsnes", fmt, args);
  va_end(args);
}

// The world, that the console draws leaning, with more points than it had: only there, that it costs.
std::atomic<int> g_fine{1};    // points for each one of the console, 1 to 4
std::atomic<int> g_fineMost{4};  // what this machine has shown that it can do
int g_fineNow = 1;             // emulation thread only, as the next one
bool g_newVariables = false;

void setFine(int n) {
  if (n == g_fineNow) return;
  g_fineNow = n;
  g_variables["bsnes_mode7_scale"] = n > 1 ? std::to_string(n) + "x" : "disable";
  g_variables["bsnes_mode7_igwin"] = n > 1 ? "outside" : "none";
  g_newVariables = true;
}

std::atomic<bool> g_frescoes{false};  // the world and the films are painted again (wide/fresco.h), and it is to be seen

void minePicture() {
  const ark::Game game(g_rom, dsnes_wram());
  // where there is a painting, it is worth four points; and the films, the planetarium, the credits and the plane have it too
  const bool painted = g_frescoes && (game.world() || game.film());
  setFine(painted ? std::max(g_fineMost.load(), 2) : game.world() ? std::min(g_fine.load(), g_fineMost.load()) : 1);
}

// What the buttons of the app need to know, at every frame.
std::atomic<int> g_signs{0};
std::atomic<bool> g_handy{false};  // the app shows the things at hand, and the game does not
std::atomic<bool> g_begun{false};  // the player is in it: not before, when the game goes on by itself
void tellSigns() {
  const ark::Game game(g_rom, dsnes_wram());
  if (!game.playing() || game.show()) g_begun = false;
  else if (!game.card() && !(ark_wide::heading.any && !g_begun)) g_begun = true;
  const bool playing = game.playing();
  static int named = -1;
  if (const int name = game.word(0x10806); playing && !game.world() && name != named) {
    named = name;
    if (const std::string place = game.place(); !place.empty()) g_lastPlace = place;
  }
  g_signs = playing | (playing && game.flag(0xFE)) << 1 | (playing && game.word(0x97C) & 0x800 ? 4 : 0) | (playing && g_hands.vain() ? 8 : 0) | (g_begun ? 16 : 0) |
            (playing && ark_wide::slot.hidden && !game.card() ? 32 | ark_wide::slot.bright << 8 : 0);
}

bool environment(unsigned cmd, void* data) {
  switch (cmd) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
      static_cast<retro_log_callback*>(data)->log = logPrintf;
      return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
      auto fmt = *static_cast<const retro_pixel_format*>(data);
      if (fmt > RETRO_PIXEL_FORMAT_RGB565) return false;
      g_pixelFormat = fmt;
      return true;
    }
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
      *static_cast<const char**>(data) = g_saveDir.c_str();
      return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
      *static_cast<const char**>(data) = g_systemDir.c_str();
      return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
      // "Description; default|other|..." -> keep the default.
      for (auto* v = static_cast<const retro_variable*>(data); v && v->key; ++v) {
        std::string value = v->value ? v->value : "";
        auto semi = value.find("; ");
        if (semi != std::string::npos) value = value.substr(semi + 2);
        auto bar = value.find('|');
        if (bar != std::string::npos) value = value.substr(0, bar);
        g_variables[v->key] = value;
      }
#ifdef DSNES_BSNES_HD
      // bsnes-hd defaults to HD Mode 7 at 2x with widescreen: keep the original
      // picture.
      g_variables["bsnes_mode7_scale"] = "disable";
      g_variables["bsnes_mode7_widescreen"] = "none";
      g_variables["bsnes_mode7_wsMode"] = "Mode 7";
      g_variables["bsnes_video_aspectcorrection"] = "ON";
      // bsnes-hd's "off" crops 12 lines (216 left, from line 12); "ON" keeps
      // bsnes's 224 lines from line 8.
      g_variables["bsnes_ppu_show_overscan"] = "ON";
      // No HD smoothing of each line's colors with its neighbours (bsnes has
      // none).
      g_variables["bsnes_mode7_bgGrad"] = "0";
      g_variables["bsnes_mode7_windRad"] = "0";
      // "Ignore window" (default "outside") is a widescreen hack. With HD Mode 7
      // disabled its column is multiplied by a scale of 0, so every line takes
      // the window state of its first pixel, and can go all black.
      g_variables["bsnes_mode7_igwin"] = "none";
#endif
      return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
      auto* v = static_cast<retro_variable*>(data);
      auto it = g_variables.find(v->key ? v->key : "");
      if (it == g_variables.end()) return false;
      v->value = it->second.c_str();
      return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
      *static_cast<bool*>(data) = g_newVariables;
      g_newVariables = false;
      return true;
    case RETRO_ENVIRONMENT_GET_FASTFORWARDING:
      *static_cast<bool*>(data) = false;
      return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
      return true;
    default:
      return false;
  }
}

std::vector<uint32_t> g_rgba;

inline uint32_t toRgba(uint16_t p) {
  uint32_t r, g, b;
  if (g_pixelFormat == RETRO_PIXEL_FORMAT_RGB565) {
    r = (p >> 11) & 0x1f; g = (p >> 5) & 0x3f; b = p & 0x1f;
    r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
  } else {  // 0RGB1555
    r = (p >> 10) & 0x1f; g = (p >> 5) & 0x1f; b = p & 0x1f;
    r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2);
  }
  return 0xff000000u | (b << 16) | (g << 8) | r;  // RGBA_8888 in memory order
}

// One row of the core's picture as RGBA (memory order). [tags]: the alpha says what each point is of (wide/wide.h).
void convertRow(const uint8_t* row, uint32_t* dst, unsigned width, bool tags) {
  if (g_pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888) {
    auto* src = reinterpret_cast<const uint32_t*>(row);
    for (unsigned x = 0; x < width; ++x) {
      uint32_t p = src[x];
      dst[x] = (tags ? p & 0xff000000u : 0xff000000u) | ((p & 0xff) << 16) | (p & 0xff00) | ((p >> 16) & 0xff);
    }
  } else {
    auto* src = reinterpret_cast<const uint16_t*>(row);
    for (unsigned x = 0; x < width; ++x) dst[x] = toRgba(src[x]);
  }
}

// Draws the top screen on its own thread. ANativeWindow_lock waits for the
// display when its buffers are full, and a 60 Hz display does not keep step
// with the console: on the emulation thread that wait held the
// sound back too, until its buffer ran dry about once a second. Here a
// picture the display has no time for is replaced by the next one.
class Presenter {
 public:
  void start() {
    stop_ = false;
    thread_ = std::thread([this] { loop(); });
  }

  void stop() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stop_ = true;
    }
    wake_.notify_one();
    if (thread_.joinable()) thread_.join();
    pending_ = false;
  }

  // Emulation thread: the picture to fill, then handed over by submit().
  std::vector<uint32_t>& buffer() { return back_; }

  void submit(unsigned width, unsigned height) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      back_.swap(ready_);
      readyW_ = width;
      readyH_ = height;
      pending_ = true;
    }
    wake_.notify_one();
  }

  // Runs change() while nothing is being drawn. The thread lets it go first:
  // with a picture always waiting, it could keep the mutex for a long time.
  template <typename F>
  void exclusive(F change) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      ++waiters_;
    }
    {
      std::lock_guard<std::mutex> lock(drawMutex_);
      change();
    }
    {
      std::lock_guard<std::mutex> lock(mutex_);
      --waiters_;
    }
    wake_.notify_one();
  }

 private:
  void loop() {
    std::vector<uint32_t> front;
    for (;;) {
      unsigned w, h;
      {
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait(lock, [this] { return stop_ || (pending_ && waiters_ == 0); });
        if (stop_) return;
        front.swap(ready_);
        w = readyW_;
        h = readyH_;
        pending_ = false;
      }
      std::lock_guard<std::mutex> lock(drawMutex_);
      draw(front, w, h);
    }
  }

  // g_window only changes inside exclusive(), so it is safe to use here.
  static void draw(const std::vector<uint32_t>& rgba, unsigned width, unsigned height) {
    if (!g_window) return;
#ifdef DSNES_SHADERS
    if (dsnes_shader::ownsWindow()) return;
#endif
    if ((int)width != g_windowW || (int)height != g_windowH) {
      ANativeWindow_setBuffersGeometry(g_window, (int32_t)width, (int32_t)height,
                                       WINDOW_FORMAT_RGBX_8888);
      g_windowW = (int)width;
      g_windowH = (int)height;
    }
    ANativeWindow_Buffer buf;
    if (ANativeWindow_lock(g_window, &buf, nullptr) != 0) return;
    const size_t columns = std::min<size_t>(width, (size_t)buf.stride);
    for (unsigned y = 0; y < height && (int)y < buf.height; ++y) {
      std::memcpy(static_cast<uint32_t*>(buf.bits) + (size_t)y * buf.stride,
                  rgba.data() + (size_t)y * width, columns * sizeof(uint32_t));
    }
    ANativeWindow_unlockAndPost(g_window);
  }

  std::thread thread_;
  std::mutex mutex_;      // the fields below
  std::mutex drawMutex_;  // held while drawing, and to change the window
  std::condition_variable wake_;
  std::vector<uint32_t> back_;  // emulation thread only
  std::vector<uint32_t> ready_;
  unsigned readyW_ = 0, readyH_ = 0;
  int waiters_ = 0;
  bool pending_ = false;
  bool stop_ = false;
};

Presenter g_presenter;

// The place for the picture is one of 16:9, and the scenes of 4:3 go in its middle: so the window never changes.
std::atomic<bool> g_wideAllowed{false};

std::atomic<bool> g_wideSeen{false};  // the last picture fills it

#ifdef DSNES_SHADERS
/// A picture in any of the formats that Android knows.
std::vector<uint32_t> openPicture(const std::vector<uint8_t>& file, int& w, int& h, bool whole = false) {  // [whole]: the colours as they are, whatever is seen through them
  std::vector<uint32_t> out;
  AImageDecoder* d = nullptr;
  if (AImageDecoder_createFromBuffer(file.data(), file.size(), &d) != ANDROID_IMAGE_DECODER_SUCCESS) return out;
  const AImageDecoderHeaderInfo* i = AImageDecoder_getHeaderInfo(d);
  w = AImageDecoderHeaderInfo_getWidth(i), h = AImageDecoderHeaderInfo_getHeight(i);
  if (whole) AImageDecoder_setUnpremultipliedRequired(d, true);
  if (w > 0 && h > 0 && w <= 4096 && h <= 4096 && AImageDecoder_setAndroidBitmapFormat(d, ANDROID_BITMAP_FORMAT_RGBA_8888) == ANDROID_IMAGE_DECODER_SUCCESS) {
    out.resize((size_t)w * h);
    if (AImageDecoder_decodeImage(d, out.data(), (size_t)w * 4, out.size() * 4) != ANDROID_IMAGE_DECODER_SUCCESS) out.clear();
  }
  AImageDecoder_delete(d);
  return out;
}
std::vector<uint32_t> openPicture(const std::vector<uint8_t>& file) {
  int w = 0, h = 0;
  auto out = openPicture(file, w, h);
  if (w != 2048 || h != 2048) out.clear();
  return out;
}

ark_light::Follow g_follow;  // the places put on the picture
ark_light::Painter g_painter([](const std::vector<uint8_t>& file) {
  int w = 0, h = 0;
  auto out = openPicture(file, w, h, true);
  if (h != w) out.clear();  // the box is larger than the others
  return out;
});  // the places painted again
std::atomic<bool> g_painted{true};

// Ark painted again. His sheets come from another thread; the emulation one takes them when it can.
struct Dresser {
  std::mutex mutex;
  std::vector<uint8_t> list;  // from here to [now], once
  std::vector<std::shared_ptr<const std::vector<uint32_t>>> sheets;
  ark_light::Figures now;
  uint32_t his[16] = {};
  bool ready = false;

  void cartridge(const ark::Rom& rom) {
    now.cartridge(rom);
    ready = ark_light::Figures::colors(rom, his) && now.ready();
  }
  void service(const ark::Rom& rom) {
    std::unique_lock<std::mutex> lock(mutex, std::try_to_lock);
    if (!lock || list.empty()) return;
    now.read(list);
    list.clear();
    cartridge(rom);
  }
  std::shared_ptr<const std::vector<uint32_t>> sheet(int n) {
    std::lock_guard<std::mutex> lock(mutex);
    return n >= 0 && n < (int)sheets.size() ? sheets[n] : nullptr;
  }
};
Dresser g_dresser;

// The paintings of the world and of the films. They are opened when they are asked for, apart; the small ones stay, and of
// the large ones only those that somebody is looking at, and the last one.
struct Gallery {
  std::mutex mutex;
  std::condition_variable more;
  std::vector<std::vector<uint8_t>> files;
  std::vector<uint8_t> list;  // from here to the PPU, once
  std::map<int, std::weak_ptr<const ark_wide::Canvas>> open;
  std::map<int, std::shared_ptr<const ark_wide::Canvas>> small;
  std::shared_ptr<const ark_wide::Canvas> last;
  std::set<int> wanted, bad;

  void work() {
    std::unique_lock<std::mutex> lock(mutex);
    for (;;) {
      if (wanted.empty()) { more.wait(lock); continue; }
      const int which = *wanted.begin();
      const std::vector<uint8_t> file = files[which];
      lock.unlock();
      auto c = std::make_shared<ark_wide::Canvas>();
      c->points = openPicture(file, c->w, c->h, true);
      lock.lock();
      wanted.erase(which);
      if (c->points.empty()) { bad.insert(which); continue; }
      open[which] = c;
      if (c->points.size() <= 1 << 18) small[which] = c;
      else last = c;
    }
  }
  void give(std::vector<uint8_t> l, std::vector<std::vector<uint8_t>> f) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!files.empty()) return;  // they are always the same
    files = std::move(f), list = std::move(l);
    std::thread([this] { work(); }).detach();
  }
  std::shared_ptr<const ark_wide::Canvas> bring(int n) {
    std::lock_guard<std::mutex> lock(mutex);
    if (n < 0 || n >= (int)files.size() || bad.count(n)) return nullptr;
    if (const auto a = open.find(n); a != open.end()) if (auto c = a->second.lock()) return c;
    if (wanted.insert(n).second) more.notify_one();
    return nullptr;
  }
  void service(bool seen) {
    if (std::unique_lock<std::mutex> lock(mutex, std::try_to_lock); lock && !list.empty()) {
      const auto l = std::move(list);
      list.clear();
      lock.unlock();
      ark_wide::paints(l, [this](int n) { return bring(n); });
      there = true;
    }
    ark_wide::painted(there && seen);
    g_frescoes = there && seen;
  }
  bool there = false;  // emulation thread
};
Gallery& g_gallery = *new Gallery;  // its thread does not end

// The introduction painted again. Its pictures are opened as they come, apart, and there are never more than those of two scenes.
struct Cinema {
  std::mutex mutex;
  std::condition_variable more;
  std::vector<std::vector<uint8_t>> files;
  std::map<int, std::shared_ptr<const ark_light::Over>> open;
  std::set<int> wanted;
  std::vector<uint8_t> list;  // from here to [now], once
  bool there = false;
  ark::Reel now;
  int scene = -1;  // emulation thread; that, while somebody plays

  void work() {
    std::unique_lock<std::mutex> lock(mutex);
    for (;;) {
      int which = -1;
      for (const int n : wanted) if (!open.count(n) && n > 0 && n <= (int)files.size()) { which = n; break; }
      if (which < 0) { more.wait(lock); continue; }
      const std::vector<uint8_t> file = files[which - 1];
      lock.unlock();
      auto o = std::make_shared<ark_light::Over>();
      o->points = openPicture(file, o->w, o->h);
      lock.lock();
      open[which] = o;
    }
  }
  void give(std::vector<uint8_t> l, std::vector<std::vector<uint8_t>> f) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!files.empty()) return;  // they are always the same
    files = std::move(f), list = std::move(l);
    std::thread([this] { work(); }).detach();
  }
  std::shared_ptr<const ark_light::Over> art(int n) {
    std::lock_guard<std::mutex> lock(mutex);
    const auto a = open.find(n);
    return a == open.end() || a->second->points.empty() ? nullptr : a->second;
  }
  void service() {
    std::unique_lock<std::mutex> lock(mutex, std::try_to_lock);
    if (!lock || list.empty()) return;
    there = now.read(list);
    list.clear();
  }
  void wants(int is) {
    if (is == scene) return;
    std::unique_lock<std::mutex> lock(mutex, std::try_to_lock);
    if (!lock) return;
    scene = is;
    wanted = ark::Reel::needs(is);
    for (auto a = open.begin(); a != open.end();) a = wanted.count(a->first) ? std::next(a) : open.erase(a);
    more.notify_one();
  }
};
Cinema& g_cinema = *new Cinema;  // its thread does not end

// And everybody else. Their sheets go after those of Ark.
struct Village {
  static constexpr int kBefore = 4;
  static constexpr int kTown = 5;  // the sheets of people, that are always open; the next ones are of monsters, and the last one of things
  std::vector<std::vector<uint8_t>> files;  // those of monsters, as they come: each one opens when there is somebody of it
  std::mutex mutex;
  std::vector<uint8_t> list;  // from here to [now], once
  std::vector<std::shared_ptr<const std::vector<uint32_t>>> sheets;
  ark_light::Crowd now;
  ark_light::Things things;                      // those of the box have the last sheet
  std::unique_ptr<ark::Actors> actors;           // while there is something to learn
  bool there = false;

  void cartridge(const ark::Rom& rom) {
    now.forget();
    if (!there || !rom.ok()) return;
    things.learn(rom, *sheets.back());
    actors = std::make_unique<ark::Actors>(rom);
  }
  void service(const ark::Rom& rom) {
    if (actors && !now.learn(*actors, 8)) actors = nullptr;
    if (const uint32_t want = now.asked.exchange(0)) openFor(want);
    std::unique_lock<std::mutex> lock(mutex, std::try_to_lock);
    if (!lock || list.empty()) return;
    uint32_t open = 0;
    for (size_t i = 0; i < sheets.size(); ++i) if (sheets[i]) open |= 1u << i;
    now.open = open;
    now.read(list);
    list.clear();
    there = true;
    cartridge(rom);
  }
  /// Only the emulation's thread asks.
  void openFor(uint32_t want) {
    for (int i = 0; i < 32; ++i) {
      if (!(want >> i & 1) || opening >> i & 1) continue;
      std::vector<uint8_t> file;
      {
        std::lock_guard<std::mutex> lock(mutex);
        if (i >= (int)files.size() || files[i].empty()) continue;
        file = std::move(files[i]);
      }
      opening |= 1u << i;
      std::thread([this, i, file = std::move(file)] {
        auto points = openPicture(file);
        if (points.empty()) return;
        {
          std::lock_guard<std::mutex> lock(mutex);
          sheets[i] = std::make_shared<const std::vector<uint32_t>>(std::move(points));
        }
        now.open |= 1u << i;
      }).detach();
    }
  }
  uint32_t opening = 0;
  std::shared_ptr<const std::vector<uint32_t>> sheet(int n) {
    std::lock_guard<std::mutex> lock(mutex);
    return n >= 0 && n < (int)sheets.size() ? sheets[n] : nullptr;
  }
};
Village& g_village = *new Village;  // who opens a sheet may be at it when everything ends
std::atomic<bool> g_dressed{true};

bool findArk(const ark_wide::Sprite* sprites, const uint16_t* video, unsigned base, unsigned base2, ark_wide::Found& out) {
  if (!g_dresser.ready || !dsnes_shader::ownsWindow()) return false;
  out.stays = !g_dressed || g_theme || !dsnes_shader::wantsTags();  // and even so where he is makes the motion smooth
  return g_dresser.now.find(sprites, video, base, base2, out);
}

int findOthers(const ark_wide::Sprite* sprites, const uint16_t* video, const uint16_t* cgram, unsigned base, unsigned base2, int first, int from, int to, int columns, ark_wide::Found* out, int most) {
  if (!g_village.now.ready() || !g_dressed || g_theme || !dsnes_shader::ownsWindow() || !dsnes_shader::wantsTags()) return 0;
  return g_village.now.find(sprites, video, cgram, base, base2, first, from, to, columns, out, most);
}

int whichThing(const uint8_t* which, const uint32_t* colors, float* bright) { return g_village.things.of(which, colors, bright); }

/// Those who are not in the picture, the ones behind first.
std::vector<int> apart() {
  std::vector<int> all;
  for (int i = 0; i < ark_wide::crowd; ++i) if (ark_wide::heroes[i].on) all.push_back(i);
  std::sort(all.begin(), all.end(), [](int a, int b) { return ark_wide::heroes[a].found.from > ark_wide::heroes[b].found.from; });
  return all;
}

/// What the console would have there of one of them, 0 if nothing.
uint32_t hiddenAt(int x, int y) {
  uint32_t p = 0;
  int first = 128;
  for (int i = 0; i < ark_wide::crowd; ++i) {
    const auto& h = ark_wide::heroes[i];
    if (h.on && h.found.from < first && x >= h.left && x < h.right && y >= h.top && y < h.bottom && h.was[y][x]) p = h.was[y][x], first = h.found.from;
  }
  return p;
}

// What the light has to know of the picture that has just been made: [columns] wide, with [side] of them empty at each side.
ark_light::Moment moment(unsigned times, unsigned columns, unsigned side) {
  static int place = -1;
  const ark::Game g(g_rom, dsnes_wram());
  ark_light::Moment m;
  m.times = (int)times;
  m.bright = ark_wide::letters.bright;
  const bool box = g.playing() && ark_wide::boxed;
  const int now = box ? ark_light::Redrawn::kBox : g.playing() ? g.map() : -1;
  m.cut = now != place || g_cut.exchange(false);
  place = now;
  m.flat = now < 0 || g.world() || g.film();  // no shafts of light nor sparks over a sky or a map
  if (m.flat) return m;
  m.scrollX = (int16_t)g.word(0x81E) - (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : (int)side);
  m.scrollY = (int16_t)g.word(0x822);
  if (box) {  // four torches in each of its rooms
    static constexpr int kTorch[4][2] = {{35, 30}, {19, 62}, {219, 30}, {235, 62}};
    const int room[2] = {(int)m.scrollX & ~255, (int)m.scrollY & ~255};
    for (const auto& t : kTorch) m.glows.push_back({(int16_t)(room[0] + t[0] - (int)m.scrollX), (int16_t)(room[1] + t[1] - (int)m.scrollY), ark_light::Glow::kFlame});
    m.heroX = m.heroY = -1;
    return m;
  }
  static ark::Lamps lamps;
  const int over = m.scrollX - (int16_t)g.word(0x81E), left[2] = {(int)m.scrollX, (int16_t)g.word(0x820) + over}, top[2] = {(int)m.scrollY, (int16_t)g.word(0x824)};
  for (const auto& l : lamps.near(g_rom, g, dsnes_wram(), left, top, (int)columns, 5)) m.glows.push_back({(int16_t)l.x, (int16_t)l.y, (uint8_t)l.what});
  const auto& gone = ark_wide::motion;
  m.moves = gone.known && times == 1 && !m.cut && !g_rewind;
  if (m.moves) {
    std::memcpy(m.ground, gone.ground, sizeof m.ground);
    m.floor = gone.floor;
    std::memcpy(m.groundWas, gone.groundWas, sizeof m.groundWas);
    m.actors.assign((size_t)columns * 224 * 4, 0);
    for (int y = 0; y < 224; ++y) std::memcpy(&m.actors[((size_t)y * columns + side) * 4], gone.actors[y * gone.width], (size_t)gone.width * 4);
  }
  const int p = g.player();
  m.heroX = (g.word(p) - m.scrollX) / columns;
  m.heroY = (g.word(p + 2) - 16 - m.scrollY) / 224;
  if (m.heroX < 0 || m.heroX > 1 || m.heroY < 0 || m.heroY > 1) m.heroX = m.heroY = -1;
  return m;
}
#endif

#ifdef DSNES_SHADERS
bool readsTitle(const uint16_t rows[][16], int count) {
  for (int i = 0; i < count; ++i) if (g_type.code(rows[i]) < 0) return false;
  return true;
}

constexpr int kKeysDown = 4;  // the first line of the letters to choose from is below the roll of the parchment
/// The title and the feather of the screen of what is saved. [side]: where the 256 columns of the console begin.
void heading(ark_light::Moment& m, const ark_wide::Heading& h, int side) {
  static std::shared_ptr<const ark_light::Over> title, feather;
  static std::vector<int> last;
  static uint32_t color = 0;
  static float bright = -1;
  static std::shared_ptr<const ark::Face> face;
  if (h.count && g_face) {
    std::vector<int> codes;
    for (int i = 0; i < h.count; ++i) codes.push_back(g_type.code(h.letter[i]));
    const auto light = [](uint32_t c) { return (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff); };
    if (h.naming) {
      const auto& l = ark_wide::loose;
      std::vector<ark::Type::Put> all{{ark::Type::spell(g_rom.language() == ark::Language::kSpanish ? "Escribe tu nombre" : "Write your name"), 128, h.y, light(h.color)}};
      ark::Type::Put name{{}, 128, 32, 0xFFFFFF};
      std::vector<std::pair<int, int>> his;  // the last one is the first sprite
      int odd = 0, row = -999;
      for (int i = 0; i < l.count; ++i) {
        const auto& a = l.all[i];
        if (a.kind == ark_wide::Loose::kName) his.emplace_back(a.x, g_type.code(a.is)), name.color = light(a.color);
        if (a.kind < ark_wide::Loose::kKey || a.y < 74 || a.y > 190) continue;
        if (a.y != row) odd = 0, row = a.y;
        const int key = a.kind == ark_wide::Loose::kKey ? g_type.code(a.is) : -1;  // the game has two more, for taking one out and for the end
        all.push_back({{key > 0x20 ? key : odd++ ? ark::Type::kDone : ark::Type::kBack}, a.x + 7.f, a.y + kKeysDown, light(a.color)});
      }
      std::sort(his.begin(), his.end());
      for (size_t i = 0; i < his.size(); ++i) {
        if (i && his[i].first - his[i - 1].first > 16) name.codes.push_back(0x20);
        name.codes.push_back(his[i].second);
      }
      all.push_back(name);
      static std::vector<ark::Type::Put> was;
      const auto same = [](const ark::Type::Put& a, const ark::Type::Put& b) { return a.codes == b.codes && a.x == b.x && a.y == b.y && a.color == b.color; };
      if (!title || title->h != 224 || title->x != side || face != g_face || was.size() != all.size() || !std::equal(all.begin(), all.end(), was.begin(), same)) {
        auto o = std::make_shared<ark_light::Over>();
        o->x = side, o->w = 256, o->h = 224;
        o->points = *ark::Type::screen(all, *g_face, 224);
        title = o, was = all, face = g_face;
        last.clear();
      }
    } else if (!title || codes != last || color != h.color || face != g_face || title->x != side || title->y != h.y - 4) {
      auto o = std::make_shared<ark_light::Over>();
      o->x = side, o->y = h.y - 4, o->w = 256, o->h = 24;
      o->points = *ark::Type::title(codes, (h.color & 0xff) << 16 | (h.color & 0xff00) | (h.color >> 16 & 0xff), *g_face, g_rom.language() == ark::Language::kSpanish);
      title = o, last = codes, color = h.color, face = g_face;
    }
    m.title = title;
    if (h.alone && g_board) {
      static std::shared_ptr<const ark_light::Over> board;
      static std::shared_ptr<const Board> of;
      static float lit = -1;
      if (!board || of != g_board || lit != h.bright || board->x != side) {
        auto o = std::make_shared<ark_light::Over>();
        o->x = side, o->y = 0, o->w = 256, o->h = 224;
        o->points = *g_board;
        const uint32_t much = (uint32_t)std::lround(h.bright * 256);
        if (much < 256) for (uint32_t& c : o->points) c = 0xFF000000 | ((c & 0xFF00FF) * much >> 8 & 0xFF00FF) | ((c & 0xFF00) * much >> 8 & 0xFF00);
        board = o, of = g_board, lit = h.bright;
      }
      m.board = board;
    }
  }
  if (h.quill) {
    const int over = h.naming ? 9 : 5, down = h.naming ? kKeysDown : 0;  // a whole letter would be below it
    if (!feather || bright != h.bright || feather->x != h.quillX + side - over || feather->y != h.quillY + down) {
      auto o = std::make_shared<ark_light::Over>();
      o->x = h.quillX + side - over, o->y = h.quillY + down, o->w = o->h = 16;
      o->points = ark::quill(h.bright);
      feather = o, bright = h.bright;
    }
    m.quill = feather;
  }
}
#endif

/// Who draws the picture will not draw him: he goes where the console had him.
void putArkBack(const ark_wide::Hero& h, uint32_t* picture, unsigned line, unsigned side) {
  for (int y = h.top; y < h.bottom; ++y) {
    for (int x = h.left; x < h.right; ++x) {
      const uint32_t p = h.was[y][x];
      if (p) picture[(size_t)y * line + side + x] = (p & 0xff00ff00u) | (p & 0xff) << 16 | (p >> 16 & 0xff);
    }
  }
}

/// Who draws the picture will not draw the letters: they go where the console had them.
void putBack(uint32_t* picture, unsigned line, unsigned side, unsigned times) {
  const ark_wide::Letters& l = ark_wide::letters;
  const int first = (int)(side / times) + l.left + (g_wideSeen ? ark_wide::kSide : 0);
  for (int y = 0; y < l.rows * 8 && l.top + y < 224; ++y) {
    for (int x = 0; x < l.columns * 8; ++x) {
      const uint32_t p = l.point[y * ark_wide::Letters::kW + x];
      if (!p) continue;
      for (unsigned i = 0; i < times * times; ++i) {
        picture[((size_t)(l.top + y) * times + i / times) * line + (size_t)(first + x) * times + i % times] = 0xff000000u | (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff);
      }
    }
  }
}

std::atomic<float> g_letters{1};  // how big is what somebody says, of what the console did; 1: as it was, in the picture

#ifdef DSNES_SHADERS
std::shared_ptr<const std::vector<uint32_t>> g_over;  // the letters of another kind, if there are any now

/// The window with what somebody says, over a picture of [columns] with the 256 of the console from [side] on.
ark_light::Words words(unsigned columns, unsigned side) {
  const ark_wide::Letters& l = ark_wide::letters;
  ark_light::Words s;
  s.w = l.columns * 8;
  s.h = l.rows * 8;
  s.over = g_over;
  s.points.resize((size_t)s.w * s.h);
  for (unsigned y = 0; y < s.h; ++y) {
    for (unsigned x = 0; x < s.w; ++x) {
      const uint32_t p = l.point[y * ark_wide::Letters::kW + x];
      s.points[(size_t)y * s.w + x] = p ? 3u << 24 | (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff) : 1u << 24;
    }
  }
  // It gets small towards the edge of the picture it is near.
  const float k = l.menu ? 1 : (float)g_letters, w = s.w * k, h = s.h * k, middle = side + l.left + s.w / 2.f;
  const bool below = !l.menu && l.top + s.h / 2 >= 112;
  s.x = (middle - w / 2) / columns;
  s.y = (below ? std::min(l.top + s.h, 220u) - h : std::max(l.top, 4)) / 224;
  s.wide = w / columns;
  s.high = h / 224;
  return s;
}
#endif

#ifdef DSNES_SHADERS
/// What is seen through over the ground, apart; and the ground of the picture, without it.
std::shared_ptr<const ark_light::Haze> haze(uint32_t* picture, unsigned line, unsigned rows, unsigned side) {
  const ark_wide::Veil& v = ark_wide::veil;
  const auto turned = [](uint32_t c) { return (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff); };
  auto h = std::make_shared<ark_light::Haze>();
  h->w = (int)line, h->h = (int)rows, h->less = v.less;
  for (int c = 0; c < 2; ++c) h->off[c] = v.off[c], h->v[c] = v.v[c], h->w0[c] = v.w[c];
  h->points.assign((size_t)line * rows, 0xff000000);
  const unsigned wide = std::min<unsigned>(line - 2 * side, ark_wide::kView);
  for (unsigned y = 0; y < rows && y < 224; ++y) {
    if (!v.row[y]) continue;
    for (unsigned x = 0; x < wide; ++x) {
      const size_t i = (size_t)y * line + side + x;
      const uint32_t tag = picture[i] >> 24 & 15;
      if (v.bare[y][x] >> 24 && (tag == 1 || tag == 2 || tag == 7)) picture[i] = (picture[i] & 0xff000000) | turned(v.bare[y][x]);
      else if (tag == 1 || tag == 2 || tag == 7) continue;  // the console does not mix it
      h->points[i] = (v.adds[y][x] & 0xff000000) | turned(v.adds[y][x]);
    }
  }
  return h;
}
#endif

void videoRefresh(const void* data, unsigned width, unsigned height, size_t pitch) {
  if (g_theme) return;
  if (!data || g_skipOutput) return;  // duplicate or fast-forward frame: keep the last one
  keepPicture(static_cast<const uint8_t*>(data), width, height, pitch);
  g_wideSeen = ark_wide_on();
  const unsigned times = height / 224;
  const unsigned side = g_wideAllowed && !g_wideSeen && width == 256 * times ? ark_wide::kSide * times : 0;
  const unsigned line = width + 2 * side;
  g_frameW = (int)width;
  g_frameH = (int)height;
#ifdef DSNES_SHADERS
  const bool tags = dsnes_shader::wantsTags();
#else
  const bool tags = false;
#endif
#ifdef DSNES_SHADERS
  dsnes_shader::setTape(g_rewind ? (float)side / (float)line : -1);
#endif
  std::vector<uint32_t>& picture = g_presenter.buffer();
  picture.assign((size_t)line * height, 0xFF000000u);
  for (unsigned y = 0; y < height; ++y) {
    convertRow(static_cast<const uint8_t*>(data) + y * pitch, picture.data() + (size_t)y * line + side, width, tags);
  }
  g_halted = !g_theme && ark::Game(g_rom, dsnes_wram()).playing() && ark::Game(g_rom, dsnes_wram()).halted();
  ark_wide::Letters& said = ark_wide::letters;
#ifdef DSNES_SHADERS
  g_over = nullptr;
#endif
  if (said.on && (g_dye.paper || g_dye.ink != 0xFFFFFF || g_face)) {
    ark::Dye dye = g_dye;
    if (said.menu) {
      dye.paper = tags && g_face && g_board && ark_wide::heading.alone;
      dye.ink = dye.paper ? ark::look::mix(0, 0x3A2412, ark_wide::heading.bright) : 0xFFFFFF;
    }
    const auto over = g_type.dress(said.point, ark_wide::Letters::kW, said.columns * 8, said.rows * 8, said.plain, dye, tags ? g_face : nullptr, said.menu, &g_coming, said.menu ? 1 : said.bright);
#ifdef DSNES_SHADERS
    g_over = over;
#endif
  }
#ifdef DSNES_SHADERS
  const bool hidden = ark_wide::played && times == 1;
  {
    std::lock_guard<std::mutex> lock(g_windowMutex);
    if (dsnes_shader::ownsWindow()) {  // a shader draws the top screen (cpp/shaders/)
      ark_light::Moment m = moment(times, line / times, side / times);
      ark_wide::filmed();
      g_cinema.wants(tags && g_painted && m.flat ? ark_wide::film.scene : -1);
      if (tags && times == 1 && m.flat && g_cinema.there && g_painted) {
        m.reel = g_cinema.now.make(ark_wide::film, picture.data(), (int)line, (int)side);
        if (ark_wide::film.count || ark_wide::film.lines) m.title = g_cinema.now.words(ark_wide::film, (int)side, g_type, g_face);
      }
      // Who made it, before it begins.
      if (tags && times == 1 && m.flat && g_painted && ark_wide::film.scene == ark_wide::Film::kNone && ark::Game(g_rom, dsnes_wram()).map() <= 1) {
        static ark::Badge badge;
        m.title = badge.take(picture.data(), (int)line, (int)side, 0, 0, 256, 224, .62f, g_face.get());
      }
      if (said.on && tags) m.words = words(line / times, side / times + (g_wideSeen ? ark_wide::kSide : 0));
      else if (said.on) putBack(picture.data(), line, side, times);
      const int inside = (int)(side / times) + (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : 0);
      if (const auto& t = ark_wide::things; t.layer >= 0 && tags && times == 1) {
        for (int i = 0; i < t.count; ++i) {
          if (auto g = ark_light::Things::guise(t.all[i].id, Village::kBefore + (int)g_village.sheets.size() - 1, t.all[i].x + inside, t.all[i].y, t.all[i].bright, (int)line, 224)) m.guises.push_back(g);
        }
      }
      if (const auto& c = ark_wide::carried; c.on && c.thing && tags && times == 1) {
        if (auto g = ark_light::Things::guise(c.thing, Village::kBefore + (int)g_village.sheets.size() - 1, (int)c.x + inside, (int)c.y, c.bright * c.lit, (int)line, 224)) m.guises.push_back(g);
      }
      if (hidden) {
        for (const int i : apart()) {
          const auto& h = ark_wide::heroes[i];
          std::shared_ptr<const ark_light::Guise> g;
          const int first = ark_wide::now.margin - ark_wide::now.crop;
          if (tags && !i) {
            std::lock_guard<std::mutex> hold(g_dresser.mutex);
            g = ark_light::guise(h, g_dresser.now.figure(h.found.figure), nullptr, g_dresser.his, g_dresser.sheets, 0, first, (int)side, (int)line, m);
          } else if (tags) {
            const auto& v = g_village;
            std::lock_guard<std::mutex> hold(g_village.mutex);
            g = ark_light::guise(h, v.now.figure(h.found.figure), v.now.painted(h.found.figure), v.now.worn(h.found.step), v.sheets, Village::kBefore, first, (int)side, (int)line, m);
          }
          if (g && !ark_light::missing(g->sheet)) {
            m.guises.push_back(g);
            continue;
          }
          putArkBack(h, picture.data(), line, side);
          for (int y = h.top; h.moves && !m.actors.empty() && y < h.bottom; ++y) {
            const int8_t goes[4] = {(int8_t)h.vx, (int8_t)h.vy, (int8_t)h.wx, (int8_t)h.wy};
            for (int x = h.left; x < h.right; ++x) if (h.was[y][x]) std::copy(goes, goes + 4, &m.actors[((size_t)y * line + side + x) * 4]);
          }
        }
      }
      if (const auto& h = ark_wide::heading; h.count || h.quill) heading(m, h, (int)(side / times) + (g_wideSeen ? ark_wide::kSide : 0));
      if (g_halted && tags && g_face) {
        static std::shared_ptr<ark_light::Over> sign;
        static std::shared_ptr<const ark::Face> with;
        static ark::Language in;
        if (!sign || with != g_face || in != g_rom.language()) sign = std::make_shared<ark_light::Over>(*ark::pauseSign(*g_face, g_rom.language() == ark::Language::kSpanish)), with = g_face, in = g_rom.language();
        const int x = ((int)(line / times) - sign->w) / 2, y = ((int)(height / times) - sign->h) / 2;
        if (sign->x != x || sign->y != y) sign = std::make_shared<ark_light::Over>(*sign), sign->x = x, sign->y = y;
        m.title = sign;
      }
      for (int i = 0; i < ark_wide::falls.count; ++i) {
        const auto& f = ark_wide::falls.all[i];
        const int here = (int)(side / times) + (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : 0);
        m.falls.push_back({f.x + here, f.y, f.wide, (float)f.vx, (float)f.vy, (float)f.wx, (float)f.wy});
      }
      if (ark_wide::hits.count && tags && g_face) {
        static ark::Count count;
        static std::map<const void*, std::shared_ptr<const ark_light::Over>> tens;
        const int here = (int)(side / times) + (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : 0);
        for (int i = 0; i < ark_wide::hits.count; ++i) {
          const auto& h = ark_wide::hits.all[i];
          const auto ten = count.ten(h.color, g_face);
          auto& over = tens[ten.get()];
          if (!over || over->from != ten) {
            if (tens.size() > 40) tens.clear();
            auto o = std::make_shared<ark_light::Over>();
            o->w = ten->w, o->h = ten->h, o->points = ten->points, o->from = ten;
            tens[ten.get()] = o;
          }
          ark_light::Hit one;
          one.ten = tens[ten.get()], one.what = h.what, one.x = (float)(h.x + here), one.y = (float)h.y;
          one.vx = (float)h.vx, one.vy = (float)h.vy, one.wx = (float)h.wx, one.wy = (float)h.wy;
          m.hits.push_back(one);
        }
      }
      if (ark_wide::staff.count && tags && g_face) {
        static ark::Count count;
        static std::map<const void*, std::shared_ptr<const ark_light::Over>> letters;
        const int here = (int)(side / times) + (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : 0);
        for (int i = 0; i < ark_wide::staff.count; ++i) {
          const auto& l = ark_wide::staff.all[i];
          const auto all = count.staff(l.color, g_face);
          auto& over = letters[all.get()];
          if (!over || over->from != all) {
            if (letters.size() > 20) letters.clear();
            auto o = std::make_shared<ark_light::Over>();
            o->w = all->w, o->h = all->h, o->points = all->points, o->from = all;
            letters[all.get()] = o;
          }
          ark_light::Hit one;
          one.ten = letters[all.get()], one.many = ark::Count::kMany, one.what = (int)(std::strchr(ark::Count::kStaff, l.is) - ark::Count::kStaff);
          one.x = (float)(l.x + here), one.y = (float)l.y;
          m.hits.push_back(one);
        }
      }
      if (tags && g_face) {
        static ark::Caption caption;
        const ark::Game game(g_rom, dsnes_wram());
        caption.draw(m.hits, ark_wide::caption, game.cutPlace(), game.place(), (int)(side / times) + (g_wideSeen ? ark_wide::kSide : 0), g_rom, g_type, g_face);
        caption.flying(m.hits, ark_wide::loose, (int)(side / times) + (g_wideSeen ? ark_wide::kSide : 0), g_rom, g_type, g_face);
      }
      if (const auto& l = ark_wide::spark; l.on && tags) {
        static std::shared_ptr<const ark_light::Over> light;
        static float bright = -1;
        if (!light || bright != l.bright) light = ark::spark(l.bright), bright = l.bright;
        ark_light::Hit one;
        one.ten = light, one.many = 1, one.left = one.top = ark::kSparkHalf;
        one.x = l.x + (int)(side / times) + (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : 0), one.y = l.y;
        one.vx = l.vx, one.vy = l.vy, one.wx = l.wx, one.wy = l.wy;
        m.hits.push_back(one);
      }
      if (const auto& s = ark_wide::price; s.count && tags) {
        static std::shared_ptr<const ark_light::Over> signs;
        static float bright = -1;
        if (!signs || bright != s.bright) signs = ark::priceSigns(bright = s.bright);
        for (int i = 0; i < s.count; ++i) {
          ark_light::Hit one;
          one.ten = signs, one.what = s.all[i].what, one.many = 3;
          one.x = (float)(s.all[i].x + inside), one.y = (float)s.all[i].y - (one.what == ark_wide::Price::kCoin ? 3 : 0);  // level with the numbers
          m.hits.push_back(one);
        }
      }
      if (ark_wide::marks.on && tags) {
        static ark::Count count;
        static std::shared_ptr<const ark::Count::Seen> last;
        static std::shared_ptr<const ark_light::Over> over;
        static int from = 0;
        const int here = (int)(side / times) + (g_wideSeen ? ark_wide::kSide : 0);  // in the middle, wherever the scene is
        const auto seen = count.draw(ark_wide::marks, g_face, g_rom.language() == ark::Language::kSpanish, ark_wide::heading.alone && g_board ? ark_wide::heading.bright : 0);
        if (seen && (seen != last || from != here)) {
          auto o = std::make_shared<ark_light::Over>();
          o->x = seen->x + here, o->y = seen->y, o->w = seen->w, o->h = seen->h;
          o->points = seen->points;
          last = seen, from = here, over = o;
        }
        m.marks = seen ? over : nullptr;
      }
      if (ark_wide::veil.on && tags && times == 1 && !m.flat) m.haze = haze(picture.data(), line, height, side);
      if (g_painted && tags && times == 1 && !m.flat) {
        const bool box = ark_wide::boxed;
        const auto still = g_painter.at(box ? ark_light::Redrawn::kBox : ark::Game(g_rom, dsnes_wram()).map(), m.cut, dsnes_wram());
        const auto place = box ? still : g_painter.living(still, dsnes_vram(), dsnes_cgram(), dsnes_wram());
        // While the camera moves, the picture is of where it was. The console begins at its second line.
        static ark_light::Redrawn::From before{0, 0};
        const ark_light::Redrawn::From now{(int16_t)ark::Game(g_rom, dsnes_wram()).word(0x81E), (int)m.scrollY + 1};
        const int over = (int)m.scrollX - now.first;
        std::vector<ark_light::Redrawn::From> from{{now.first + over, now.second}};
        if (before != now) from.push_back({before.first + over, before.second});
        before = now;
        m.dress = g_follow.dress(place, picture.data(), (int)line, (int)height, from);
        static uint64_t tried = 0, drawn = 0;  // its number, and the sheet it was looked for in
        static int in = 0;
        static std::shared_ptr<const ark_light::Over> mine, lit;
        static float bright = 1;
        static bool flip = false;
        auto& c = ark_wide::carried;
        if (c.on && !c.thing && place && place->sheet && c.is != drawn && (tried != c.is || in != place->sheet)) {
          tried = c.is, in = place->sheet;
          const auto sheet = g_painter.sheet(place->sheet);
          if (auto o = sheet ? ark_light::carried(c.points, *place, *sheet) : nullptr) mine = lit = o, bright = 1, flip = false, drawn = c.is;
        }
        c.known = drawn;
        if (c.on && !c.thing && drawn && c.is == drawn) {
          if (c.bright != bright || c.flip != flip) {
            auto o = std::make_shared<ark_light::Over>(*mine);
            for (auto& v : o->points) {
              const uint32_t was = v;
              v &= 0xFF000000;
              for (int k = 0; k < 3; ++k) v |= (uint32_t)((was >> 8 * k & 255) * c.bright) << 8 * k;
            }
            for (int y = 0, n = o->w * 4; c.flip && y < n; ++y) std::reverse(o->points.begin() + y * n, o->points.begin() + (y + 1) * n);
            lit = o, bright = c.bright, flip = c.flip;
          }
          ark_light::Hit one;
          one.ten = lit, one.many = 1, one.left = one.top = ark_light::kCarriedEdge;
          one.x = c.x + (int)(side / times) + (g_wideSeen ? ark_wide::now.margin - ark_wide::now.crop : 0), one.y = c.y;
          one.vx = c.vx, one.vy = c.vy, one.wx = c.wx, one.wy = c.wy;
          m.hits.push_back(one);
        }
      } else {
        ark_wide::carried.known = 0;
      }
      dsnes_shader::tell(m);
      dsnes_shader::submit(picture.data(), line, height, line);
      return;
    }
  }
  if (hidden) for (const int i : apart()) putArkBack(ark_wide::heroes[i], picture.data(), line, side);
#endif
  if (said.on) putBack(picture.data(), line, side, times);
  g_presenter.submit(line, height);
}

void audioSample(int16_t, int16_t) {}

size_t audioSampleBatch(const int16_t* data, size_t frames) {
  if (g_theme) for (size_t i = 0; i < frames * 2; ++i) g_themeLoud = std::max(g_themeLoud, std::abs((int)data[i]));
  if (!g_audioOk || g_skipOutput || g_mute) return frames;
  // Fast-forward: the game's sound speeds up with it, so it can be made
  // quieter or silent. Silence is still written, it paces the frames.
  const int vol = g_theme ? g_songVolume : g_halted ? 0 : g_speed > 1 ? g_fastVolume.load(std::memory_order_relaxed) : 100;
  g_sound.write(data, (uint32_t)frames, vol);
  return frames;
}
uint32_t g_pressed = 0;  // emulation thread only
void inputPoll() {
  if (g_theme) {
    g_pressed = g_themeButtons;
    return;
  }
  uint32_t held = g_buttons.load(std::memory_order_relaxed);
  if (g_ease & ark::kRun) held = ark::run(g_rom, dsnes_wram_mut(), held);
  g_pressed = g_hands.buttons(dsnes_wram_mut(), held);
}

int16_t inputState(unsigned port, unsigned device, unsigned, unsigned id) {
  if (port != 0 || device != RETRO_DEVICE_JOYPAD) return 0;
  const uint32_t b = g_pressed;
  if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return (int16_t)(b & 0xffff);
  return id < 16 && (b & (1u << id)) ? 1 : 0;
}

// Before the frames that are only there to go faster: the sound comes first.
bool soundLow() { return g_audioOk && g_sound.low(); }

// A frame of the game that is neither seen nor heard.
void hiddenFrame() {
  applyCheats();
  g_skipOutput = true;
  dsnes_blind(true);
  retro_run();
  dsnes_blind(false);
  g_skipOutput = false;
  balance();
  recordHistory();
}

// The first time: Start past the names and the story, up to the box of the saved games, which has its own music.
bool reachTheme() {
  constexpr int kFrom = 200, kThere = 740, kMost = 1100;  // frames; both versions of the game
  for (int i = 0; g_running && i < kMost; ++i) {
    g_themeButtons = i >= kFrom && i % 100 < 4 ? 1u << RETRO_DEVICE_ID_JOYPAD_START : 0;
    g_themeLoud = 0;
    g_skipOutput = true;
    dsnes_blind(i < kThere);  // blind, it makes no sound either
    retro_run();
    dsnes_blind(false);
    g_skipOutput = false;
    if (g_themeLoud < 200) continue;
    g_themeButtons = 0;
    return true;
  }
  g_themeButtons = 0;
  return false;
}

// ---- the player: the songs of the game one by one ----

constexpr int kNoSong = -2, kMenuSong = -1;
constexpr int kFadeMs = 5000, kKeepMs = 5000;
std::atomic<int> g_songAsked{kNoSong};  // a song, or kMenuSong
std::atomic<int> g_songUntil{0};        // where it fades out and ends, in ms; 0: it goes on for ever
std::atomic<int> g_songSeek{-1};
std::atomic<bool> g_songHold{false};
std::atomic<int> g_songNow{kMenuSong}, g_songMs{0};
std::atomic<bool> g_songEnded{false};
std::atomic<int> g_songLevel[8];

// Emulation thread only.
class SongPlayer {
 public:
  SongPlayer(double fps, std::vector<uint8_t> base) : fps_(fps), base_(std::move(base)) {}

  void begin(int song) {
    kept_.clear();
    frames_ = 0;
    g_songVolume = 100;
    g_songNow = -3;
    g_songEnded = false;
    retro_unserialize(base_.data(), base_.size());
    if (song >= 0) {
      dsnes_doze();
      const ark::Songs songs(g_rom);
      // As the game does it: silence, with room for the echo of the one that comes, and then the start.
      tell(0xF0, songs.echo(song));
      until([] { return dsnes_sound_says(0) == 0xF0; });
      tell(0, 0);
      until([] { return dsnes_sound_says(0) == 0; });
      if (songs.load(song, dsnes_sound_ram())) tell(0xF4, 0);
      until([] { return dsnes_sound_says(0) == 0xF4; });
    }
    g_sound.drop();
    g_songMs = 0;
    g_songNow = song;
  }

  /// Goes to where it is asked: back at once, forward as fast as it can.
  void seek() {
    const int to = g_songSeek;
    if (to < 0) return;
    if (g_songNow < 0) {
      g_songSeek = -1;
      return;
    }
    g_songEnded = false;
    if (to < ms() || to > ms() + kKeepMs) {
      const std::pair<int, std::vector<uint8_t>>* best = nullptr;
      for (const auto& k : kept_) if (ms(k.first) <= to && (!best || k.first > best->first)) best = &k;
      if (best && (to < ms() || best->first > frames_)) {
        frames_ = best->first;
        retro_unserialize(best->second.data(), best->second.size());
      }
    }
    g_sound.drop();
    for (int i = 0; i < 25 && ms() < to; ++i) quiet();
    if (ms() >= to) g_songSeek = -1;
    tellNow();
  }

  void frame() {
    fade();
    retro_run();
    count();
    tellNow();
    if (g_songNow >= 0 && ((frames_ > 50 && !dsnes_sound_says(2)) || (g_songUntil > 0 && ms() >= g_songUntil))) g_songEnded = true;
  }

 private:
  static void tell(int command, int with) {
    dsnes_sound_tell(1, with);
    dsnes_sound_tell(0, command);
  }
  void run() {
    dsnes_blind(true);
    retro_run();
    dsnes_blind(false);
  }
  void quiet() {
    run();
    count();
  }
  template <class Done>
  void until(Done done) {
    for (int i = 0; i < 200 && g_running; ++i) {
      run();
      if (done()) return;
    }
  }
  int ms(int frames) const { return (int)(frames * 1000.0 / fps_); }
  int ms() const { return ms(frames_); }
  void count() {
    if (g_songNow < 0) return;
    const int every = (int)(kKeepMs * fps_ / 1000);
    if (frames_ % every == 0 && kept_.size() < 48 && (kept_.empty() || kept_.back().first < frames_)) {
      std::vector<uint8_t> state(retro_serialize_size());
      if (retro_serialize(state.data(), state.size())) kept_.emplace_back(frames_, std::move(state));
    }
    ++frames_;
  }
  void fade() {
    const int end = g_songUntil;
    g_songVolume = g_songNow < 0 || end <= 0 ? 100 : std::clamp((end - ms()) * 100 / kFadeMs, 0, 100);
  }
  void tellNow() {
    g_songMs = ms();
    for (int v = 0; v < 8; ++v) {
      const auto at = [v](int r) { return dsnes_sound_register(v * 16 + r); };
      const int loud = std::max(std::abs((int8_t)at(0)), std::abs((int8_t)at(1)));
      g_songLevel[v] = std::min(127, (at(8) & 127) * loud / 40);
    }
  }

  const double fps_;
  const std::vector<uint8_t> base_;                          // the game's own menu, with its music just begun
  std::vector<std::pair<int, std::vector<uint8_t>>> kept_;  // the way already gone, to go back
  int frames_ = 0;
};

// The music of the game's own menu, for ours, and then whatever is asked for. Nothing is seen, saved nor told of this game.
void playTheme(double fps) {
  std::vector<uint8_t> base(retro_serialize_size());
  if (!loadState(g_themePath)) {
    if (!reachTheme()) return;
    const std::string temp = g_themePath + ".tmp";
    FILE* f = retro_serialize(base.data(), base.size()) ? std::fopen(temp.c_str(), "wb") : nullptr;
    if (f) {
      const bool ok = std::fwrite(base.data(), 1, base.size(), f) == base.size();
      if (std::fclose(f) || !ok || std::rename(temp.c_str(), g_themePath.c_str())) std::remove(temp.c_str());
    }
  }
  if (!retro_serialize(base.data(), base.size())) return;
  SongPlayer player(fps, std::move(base));
  g_sound.forget();
  openAudio();
  bool held = false;
  const auto frame = std::chrono::duration<double>(1 / fps);
  for (int n = 1; g_running; ++n) {
    const int asked = g_songAsked.exchange(kNoSong);
    if (asked != kNoSong) player.begin(asked);
    player.seek();
    if (g_songHold || g_songEnded) {
      if (!held) closeAudio();
      held = true;
      std::this_thread::sleep_for(std::chrono::milliseconds(8));
      continue;
    }
    if (g_songSeek >= 0) continue;  // still on the way
    if (held) openAudio();
    held = false;
    player.frame();
    if (n % 50 == 0) tendAudio();
    if (!g_audioOk) std::this_thread::sleep_for(frame);
    const auto silent = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (g_running && g_audioOk && g_sound.full()) {
      std::this_thread::sleep_for(std::chrono::microseconds(500));
      if (std::chrono::steady_clock::now() > silent) audioError(g_stream, nullptr, AAUDIO_ERROR_TIMEOUT);
    }
  }
  closeAudio();
}

void emuThread(std::string romPath) {
  retro_set_environment(environment);
  retro_set_video_refresh(videoRefresh);
  retro_set_audio_sample(audioSample);
  retro_set_audio_sample_batch(audioSampleBatch);
  retro_set_input_poll(inputPoll);
  retro_set_input_state(inputState);
  retro_init();

  retro_game_info game{};
  game.path = romPath.c_str();
  if (!retro_load_game(&game)) {
    LOGE("retro_load_game failed: %s", romPath.c_str());
    if (!g_theme) g_state = -1;
    retro_deinit();
    g_running = false;
    return;
  }
  retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);

  retro_system_av_info av{};
  retro_get_system_av_info(&av);
  double fps = av.timing.fps > 0 ? av.timing.fps : 60.0;
  LOGI("loaded %s, %.4f fps", romPath.c_str(), fps);
  if (g_theme) {
    g_romPatches.forget();
    g_fineNow = 1;
    g_romCopy.assign(dsnes_rom_mut(), dsnes_rom_mut() + dsnes_rom_size());
    g_rom = ark::Rom(g_romCopy.data(), g_romCopy.size());
    steadyBlows();
    playTheme(fps);
    retro_unload_game();
    retro_deinit();
    g_running = false;
    return;
  }
  g_presenter.start();
  setpriority(PRIO_PROCESS, gettid(), -10);  // the sound waits for this thread, and only for it
  g_sound.forget();
  openAudio();
#ifdef DSNES_SHADERS
  g_dresser.cartridge(g_rom);
  ark_wide::draws(findArk);
  ark_wide::drawsOthers(findOthers);
  ark_wide::headings([](const uint16_t rows[][16], int count) { return g_face && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags() && readsTitle(rows, count); });
#endif
  bool wasPaused = false;
  bool wasRewinding = false;
  g_history.clear();
  g_historyWait = 0;
  forgetGame();
  g_fineNow = 1;
  g_newVariables = false;
  g_begun = false;
  g_signs = 0;
  g_romPatches.forget();
  g_wordsNow = g_wordsAsked;
  if (g_wordsNow) g_words.put(dsnes_rom_mut(), dsnes_rom_size(), true);
  g_romCopy.assign(dsnes_rom_mut(), dsnes_rom_mut() + dsnes_rom_size());
  g_rom = ark::Rom(g_romCopy.data(), g_romCopy.size());
  steadyBlows();
  g_boxes.forget();
  g_tell.forget();
  g_type.learn(g_rom);
#ifdef DSNES_SHADERS
  g_painter.cartridge(g_romCopy.data(), g_romCopy.size());
  g_village.cartridge(g_rom);
#endif
  g_lookNow = -1;
  changeLook();
  g_lastPicture.clear();
  g_state = 1;

  using clock = std::chrono::steady_clock;
  const auto frameTime = std::chrono::duration_cast<clock::duration>(
      std::chrono::duration<double>(1.0 / fps));
  auto next = clock::now();
  auto statStart = clock::now();
  int frames = 0;
  double coreTotal = 0;

  while (g_running) {
#ifdef DSNES_SHADERS
    g_dresser.service(g_rom);
    g_village.service(g_rom);
    g_cinema.service();
    g_gallery.service(g_painted && !g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags());
    ark_wide::films(g_cinema.there && g_painted && !g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags() ? readsTitle : nullptr);
    ark_wide::isThing = g_painted && g_village.things.count() && !g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags() ? whichThing : nullptr;
    ark_wide::shades(!g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags());
    ark_wide::veils(!g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags());
    ark_wide::hands(g_handy && g_face && !g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags());
    ark_wide::counts(g_face && !g_theme && dsnes_shader::ownsWindow() && dsnes_shader::wantsTags());
#endif
    serviceStateRequest();
    if (g_paused) {
      if (!wasPaused) closeAudio();  // some phones do not go on well with a stream left waiting
      if (!wasPaused) saveBattery();  // the system may close the app from here on
      if (!wasPaused) g_shotOld = true;
      wasPaused = true;
      if (g_shotOld && g_asked > 0) {
        g_shotOld = false;
        takeShot();
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(16));
      next = clock::now();
      continue;
    }
    if (wasPaused) {
      wasPaused = false;
      openAudio();
    }
    auto t0 = clock::now();
    changeWords();
    changeLook();
    const bool rewinding = g_rewind;
    if (rewinding != wasRewinding) {
      wasRewinding = rewinding;
      g_historyWait = 0;
      g_sound.drop();
    }
    if (rewinding) {
      rewindFrame();
    } else {
      // Fast-forward x2 / x3: extra frames neither drawn nor heard, so the audio clock
      // still paces one shown frame. A phone that cannot keep up runs fewer of them.
      for (int extra = g_speed - 1; extra > 0 && !soundLow(); --extra) {
        hiddenFrame();
        ++frames;
      }
      applyCheats();
      minePicture();
      retro_run();
      balance();
      autosave();
      recordHistory();
    }
    followGame();
    tellSigns();
    coreTotal += std::chrono::duration<double, std::milli>(clock::now() - t0).count();
    ++frames;

    auto now = clock::now();
    double elapsed = std::chrono::duration<double>(now - statStart).count();
    if (elapsed >= 1.0) {
      g_fps = (float)(frames / elapsed);
      g_coreMs = (float)(coreTotal / frames);
      // Better a plainer world than one that goes by jerks.
      if (g_fineNow > 1 && g_speed == 1 && g_coreMs > 15) g_fineMost = g_fineNow - 1;
      frames = 0;
      coreTotal = 0;
      statStart = now;
      tendAudio();
    }

    if (g_audioOk && !rewinding) {
      // Audio pacing: the sound card's clock decides the speed.
      const auto silent = clock::now() + std::chrono::seconds(1);
      while (g_running && !g_paused && g_audioOk && g_sound.full()) {
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        if (clock::now() > silent) audioError(g_stream, nullptr, AAUDIO_ERROR_TIMEOUT);  // it asks for nothing
      }
      next = clock::now();
    } else {
      next += frameTime;
      if (next < now - frameTime * 4) next = now;  // too far behind: resync
      std::this_thread::sleep_until(next);
    }
  }

  closeAudio();
  g_presenter.stop();
  {
    // Wake a request that came in while stopping.
    std::lock_guard<std::mutex> lock(g_stateMutex);
    g_state = 0;
    g_stateOp = StateOp::None;
    g_stateOk = false;
    g_stateCv.notify_all();
  }
  g_history.clear();
  retro_unload_game();  // writes battery saves (.srm)
  retro_deinit();
  g_state = 0;
}

}  // namespace

#ifdef DSNES_SHADERS
namespace {
std::vector<uint8_t> bytesOf(JNIEnv* env, jbyteArray a) {
  std::vector<uint8_t> l((size_t)env->GetArrayLength(a));
  env->GetByteArrayRegion(a, 0, (jsize)l.size(), reinterpret_cast<jbyte*>(l.data()));
  return l;
}
std::vector<std::vector<uint8_t>> filesOf(JNIEnv* env, jobjectArray files) {
  std::vector<std::vector<uint8_t>> all;
  for (jsize i = 0; i < env->GetArrayLength(files); ++i) {
    const auto one = (jbyteArray)env->GetObjectArrayElement(files, i);
    all.push_back(bytesOf(env, one));
    env->DeleteLocalRef(one);
  }
  return all;
}
}  // namespace
#endif

extern "C" {

static jboolean begin(JNIEnv* env, jstring rom, jstring saveDir, jstring systemDir, jstring theme) {
  if (g_running || g_thread.joinable()) return JNI_FALSE;
  auto str = [env](jstring s) {
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out(c);
    env->ReleaseStringUTFChars(s, c);
    return out;
  };
  g_theme = theme != nullptr;
  if (theme) g_themePath = str(theme);
  g_songAsked = kNoSong;
  g_songHold = false;
  g_songSeek = -1;
  g_songNow = kMenuSong;
  g_songEnded = false;
  g_saveDir = str(saveDir);
  g_systemDir = str(systemDir);
  g_variables.clear();
  g_state = 0;
  g_fps = 0;
  g_coreMs = 0;
  g_paused = false;
  g_speed = 1;
  g_rewind = false;
  {
    std::lock_guard<std::mutex> lock(g_cheatMutex);
    g_cheats.clear();
  }
  g_running = true;
  const std::string path = str(rom), file = path.substr(path.rfind('/') + 1);
  g_batteryPath = g_saveDir + '/' + file.substr(0, file.rfind('.')) + ".srm";
  g_thread = std::thread(emuThread, path);
  return JNI_TRUE;
}

JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_start(JNIEnv* env, jclass, jstring rom, jstring saveDir, jstring systemDir) {
  return begin(env, rom, saveDir, systemDir, nullptr);
}

// While theme() goes on: a song, or -1 for that of the menu. [until]: where it fades out, in ms; 0 for never.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_play(JNIEnv*, jclass, jint song, jint until) {
  if (song < kMenuSong || song >= ark::Songs::kSongs) return;
  g_songUntil = until;
  g_songHold = false;
  g_songEnded = false;
  g_songSeek = -1;
  g_songAsked = song;
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_hold(JNIEnv*, jclass, jboolean on) { g_songHold = on == JNI_TRUE; }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_until(JNIEnv*, jclass, jint ms) { g_songUntil = ms; }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_seek(JNIEnv*, jclass, jint ms) { g_songSeek = std::max(0, (int)ms); }

// The song (-3 until the one asked for begins), ms, whether it has ended, whether it is on its way to another place;
// how loud each of the eight voices is, 0 to 127.
JNIEXPORT jintArray JNICALL
Java_com_lacajadeark_Core_sounding(JNIEnv* env, jclass) {
  jint v[12] = {g_songAsked != kNoSong ? -3 : g_songNow.load(), g_songMs, g_songEnded, g_songSeek >= 0};
  for (int i = 0; i < 8; ++i) v[4 + i] = g_songLevel[i];
  jintArray out = env->NewIntArray(12);
  if (out) env->SetIntArrayRegion(out, 0, 12, v);
  return out;
}

// The music of the game alone. [saveDir] is not that of the games: this one leaves its empty battery there.
JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_theme(JNIEnv* env, jclass, jstring rom, jstring saveDir, jstring systemDir, jstring kept) {
  return begin(env, rom, saveDir, systemDir, kept);
}
// Where the states saved by themselves go: "<prefix>0" to "<prefix>2". Before nativeStart.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setAutosavePrefix(JNIEnv* env, jclass, jstring prefix) {
  const char* c = env->GetStringUTFChars(prefix, nullptr);
  g_autosavePrefix = c;
  env->ReleaseStringUTFChars(prefix, c);
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setAutosave(JNIEnv*, jclass, jboolean on) { g_autosave = on == JNI_TRUE; }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_stop(JNIEnv*, jclass) {
  g_running = false;
  if (g_thread.joinable()) g_thread.join();
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_pause(JNIEnv*, jclass, jboolean paused) {
  g_paused = paused == JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setSurface(JNIEnv* env, jclass, jobject surface) {
  g_presenter.exclusive([&] {
    std::lock_guard<std::mutex> lock(g_windowMutex);
    /* surfaceChanged hands over the window surfaceCreated already gave: restarting the shader
       output for it would rebuild the whole filter chain for nothing. */
    if (surface && g_window) {
      ANativeWindow* same = ANativeWindow_fromSurface(env, surface);
      const bool unchanged = same == g_window;
      ANativeWindow_release(same);
      if (unchanged) {
        g_windowW = g_windowH = 0;
        return;
      }
    }
#ifdef DSNES_SHADERS
    dsnes_shader::setWindow(nullptr);
#endif
    if (g_window) {
      ANativeWindow_release(g_window);
      g_window = nullptr;
    }
    g_windowW = g_windowH = 0;
    if (surface) g_window = ANativeWindow_fromSurface(env, surface);
#ifdef DSNES_SHADERS
    if (g_window) dsnes_shader::setWindow(g_window);  // takes it over only with a preset set
#endif
  });
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setSpeed(JNIEnv*, jclass, jint speed) {
  g_speed = std::clamp((int)speed, 1, 3);
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setRewind(JNIEnv*, jclass, jboolean on) {
  g_rewind = on == JNI_TRUE;
}

// [codes]: offset and value of each byte, in pairs (see dsnes_play::Cheat). Replaces the list.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setCheats(JNIEnv* env, jclass, jintArray codes) {
  std::vector<jint> raw((size_t)env->GetArrayLength(codes));
  env->GetIntArrayRegion(codes, 0, (jsize)raw.size(), raw.data());
  std::vector<dsnes_play::Cheat> cheats;
  for (size_t i = 0; i + 1 < raw.size(); i += 2) {
    cheats.push_back({(uint32_t)raw[i], (uint16_t)raw[i + 1]});
  }
  std::lock_guard<std::mutex> lock(g_cheatMutex);
  g_cheats.swap(cheats);
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setFastForwardVolume(JNIEnv*, jclass, jint percent) {
  g_fastVolume = std::clamp((int)percent, 0, 100);
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setButtons(JNIEnv*, jclass, jint mask) {
  g_buttons = (uint32_t)mask;
}

JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_saveState(JNIEnv* env, jclass, jstring path) {
  const char* c = env->GetStringUTFChars(path, nullptr);
  std::string p(c);
  env->ReleaseStringUTFChars(path, c);
  return requestState(StateOp::Save, p) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_loadState(JNIEnv* env, jclass, jstring path) {
  const char* c = env->GetStringUTFChars(path, nullptr);
  std::string p(c);
  env->ReleaseStringUTFChars(path, c);
  return requestState(StateOp::Load, p) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_reset(JNIEnv*, jclass) {
  return requestState(StateOp::Reset, std::string()) ? JNI_TRUE : JNI_FALSE;
}

// What: 0 use, 1 wear, 2 throw away, 3 cast. The answers are those of ark_hands.h.
JNIEXPORT jint JNICALL
Java_com_lacajadeark_Core_act(JNIEnv*, jclass, jint what, jint thing) {
  if (what < 0 || what > 3) return ark::kNotNow;
  {
    std::lock_guard<std::mutex> lock(g_stateMutex);
    if (g_stateOp != StateOp::None) return ark::kNotNow;
    g_deed = (ark::Deed)what;
    g_deedOn = thing;
  }
  return requestState(StateOp::Act, std::string()) ? g_answer : ark::kNotNow;
}

// 1 playing, 2 the box is there, 4 inside the game's own box, 8 the last thing used did nothing.
JNIEXPORT jint JNICALL
Java_com_lacajadeark_Core_signs(JNIEnv*, jclass) { return g_state.load() == 1 ? g_signs.load() : 0; }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setClimb(JNIEnv*, jclass, jint how) { g_climb = std::clamp((int)how, 0, 2); }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setEase(JNIEnv*, jclass, jint which) { g_ease = (int)which; }

// The list of what is mended, see ark_words.h: before the first look().
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_mend(JNIEnv* env, jclass, jbyteArray list) {
  std::vector<uint8_t> all((size_t)env->GetArrayLength(list));
  env->GetByteArrayRegion(list, 0, (jsize)all.size(), reinterpret_cast<jbyte*>(all.data()));
  g_words.read(all.data(), all.size());
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setMended(JNIEnv*, jclass, jboolean on) { g_wordsAsked = ark::Rom::wholeNames = on; }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setFine(JNIEnv*, jclass, jint times) {
  g_fine = std::clamp((int)times, 1, 4);
  g_fineMost = 4;
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setHandy(JNIEnv*, jclass, jboolean on) { g_handy = on; }

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setWide(JNIEnv*, jclass, jboolean on) {
  g_wideAllowed = on;
  ark_wide_allow(on);
}

static void apartNow() {
  std::lock_guard<std::mutex> lock(g_lookMutex);
  ark_wide_letters(true);
}

/// What is behind the list of what is saved, 1024 x 896 as a Bitmap gives it; another size, that of the game.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setBoard(JNIEnv* env, jclass, jintArray points) {
  ark::quill();  // its first time takes several frames
  std::shared_ptr<Board> board;
  if (env->GetArrayLength(points) == 1024 * 896) {
    board = std::make_shared<Board>(1024 * 896);
    env->GetIntArrayRegion(points, 0, 1024 * 896, reinterpret_cast<jint*>(board->data()));
    for (uint32_t& c : *board) c = 0xFF000000 | (c >> 16 & 0xFF) | (c & 0xFF00) | (c & 0xFF) << 16;
  }
  std::lock_guard<std::mutex> lock(g_lookMutex);
  g_boardAsked = std::move(board);
  ++g_lookTurn;
}

/// How big is what somebody says, in hundredths of what the console did. Only the pictures drawn bigger know how.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setLetters(JNIEnv*, jclass, jint size) {
  g_letters = std::clamp((int)size, 50, 100) / 100.f;
  apartNow();
}

/// The colours of the windows, see ark::Dye; [box] 0 those of the game, 1 dark, 2 light.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setWindows(JNIEnv*, jclass, jint box, jint from, jint to, jint menuFrom, jint menuTo, jint ink) {
  {
    std::lock_guard<std::mutex> lock(g_lookMutex);
    g_dyeAsked = {box != 0, box == 2, (uint32_t)from & 0xFFFFFF, (uint32_t)to & 0xFFFFFF, (uint32_t)menuFrom & 0xFFFFFF, (uint32_t)menuTo & 0xFFFFFF, (uint32_t)ink & 0xFFFFFF};
    ++g_lookTurn;
  }
  apartNow();
}

/// The sheets of the places painted again, see light/redrawn.h. With the emulator stopped.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setSheets(JNIEnv* env, jclass, jbyteArray keys, jobjectArray files) {
#ifdef DSNES_SHADERS
  std::vector<uint32_t> k((size_t)env->GetArrayLength(keys) / 4);
  env->GetByteArrayRegion(keys, 0, (jsize)k.size() * 4, reinterpret_cast<jbyte*>(k.data()));
  std::vector<std::vector<uint8_t>> all((size_t)env->GetArrayLength(files));
  for (size_t i = 0; i < all.size(); ++i) {
    const auto one = (jbyteArray)env->GetObjectArrayElement(files, (jsize)i);
    all[i].resize((size_t)env->GetArrayLength(one));
    env->GetByteArrayRegion(one, 0, (jsize)all[i].size(), reinterpret_cast<jbyte*>(all[i].data()));
    env->DeleteLocalRef(one);
  }
  g_painter.sheets(k, std::move(all));
  dsnes_shader::setSheets([](int n) { return g_painter.sheet(n); });
#endif
}

#ifdef DSNES_SHADERS
}  // extern "C"
namespace {
/// The pictures of some sheets, none if one of them cannot be read.
std::vector<std::shared_ptr<const std::vector<uint32_t>>> openSheets(JNIEnv* env, jobjectArray files, std::vector<std::vector<uint8_t>>* later = nullptr) {
  std::vector<std::shared_ptr<const std::vector<uint32_t>>> all;
  for (jsize i = 0; i < env->GetArrayLength(files); ++i) {
    const auto one = (jbyteArray)env->GetObjectArrayElement(files, i);
    std::vector<uint8_t> file((size_t)env->GetArrayLength(one));
    env->GetByteArrayRegion(one, 0, (jsize)file.size(), reinterpret_cast<jbyte*>(file.data()));
    env->DeleteLocalRef(one);
    if (later) later->emplace_back();
    if (later && i >= Village::kTown && i + 1 < env->GetArrayLength(files)) {
      later->back() = std::move(file);
      all.push_back(nullptr);
      continue;
    }
    auto points = openPicture(file);
    if (points.empty()) return {};
    all.push_back(std::make_shared<const std::vector<uint32_t>>(std::move(points)));
  }
  return all;
}

std::shared_ptr<const std::vector<uint32_t>> sheetOf(int n) { return n < Village::kBefore ? g_dresser.sheet(n) : g_village.sheet(n - Village::kBefore); }
}  // namespace
extern "C" {
#endif

/// Ark painted again, see light/figures.h: the list, and the pictures of its sheets.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setHero(JNIEnv* env, jclass, jbyteArray list, jobjectArray files) {
#ifdef DSNES_SHADERS
  if (g_dresser.sheet(0)) return;  // they are always the same
  std::vector<uint8_t> l((size_t)env->GetArrayLength(list));
  env->GetByteArrayRegion(list, 0, (jsize)l.size(), reinterpret_cast<jbyte*>(l.data()));
  auto all = openSheets(env, files);
  if (all.empty()) return;
  {
    std::lock_guard<std::mutex> lock(g_dresser.mutex);
    g_dresser.sheets = std::move(all);
    g_dresser.list = std::move(l);
  }
  dsnes_shader::setGuises(sheetOf);
#endif
}

/// The same, with everybody else (light/crowd.h).
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setCrowd(JNIEnv* env, jclass, jbyteArray list, jobjectArray files) {
#ifdef DSNES_SHADERS
  if (g_village.sheet(0)) return;  // they are always the same
  std::vector<std::vector<uint8_t>> later;
  auto all = openSheets(env, files, &later);
  if (all.empty()) return;
  std::vector<uint8_t> l((size_t)env->GetArrayLength(list));
  env->GetByteArrayRegion(list, 0, (jsize)l.size(), reinterpret_cast<jbyte*>(l.data()));
  {
    std::lock_guard<std::mutex> lock(g_village.mutex);
    g_village.sheets = std::move(all);
    g_village.files = std::move(later);
    g_village.list = std::move(l);
  }
  dsnes_shader::setGuises(sheetOf);
#endif
}

/// The introduction painted again (ark_reel.h): how bright its scenes are, and its pictures.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setReel(JNIEnv* env, jclass, jbyteArray list, jobjectArray files) {
#ifdef DSNES_SHADERS
  g_cinema.give(bytesOf(env, list), filesOf(env, files));
  dsnes_shader::setArts([](int n) { return g_cinema.art(n); });
#endif
}

/// The world and the films painted again (wide/fresco.h): what each painting is of, and the paintings.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setVideo(JNIEnv* env, jclass, jbyteArray list, jobjectArray files) {
#ifdef DSNES_SHADERS
  g_gallery.give(bytesOf(env, list), filesOf(env, files));
#endif
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setDressed(JNIEnv*, jclass, jboolean on) {
#ifdef DSNES_SHADERS
  g_dressed = on;
#endif
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setPainted(JNIEnv*, jclass, jboolean on) {
#ifdef DSNES_SHADERS
  g_painted = on;
#endif
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setTelling(JNIEnv*, jclass, jint speed, jboolean mute) {
  g_tellAsked = std::clamp((int)speed, 0, 3) | (mute ? 8 : 0);
  ++g_lookTurn;
}

/// Other letters, see ark::Face; empty, those of the game.
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setFace(JNIEnv* env, jclass, jbyteArray much, jintArray wide) {
  std::shared_ptr<ark::Face> face;
  constexpr int kAll = 128 * ark::Face::kW * ark::Face::kH;
  if (env->GetArrayLength(much) == kAll && env->GetArrayLength(wide) == 128) {
    face = std::make_shared<ark::Face>();
    face->much.resize(kAll);
    env->GetByteArrayRegion(much, 0, kAll, reinterpret_cast<jbyte*>(face->much.data()));
    env->GetIntArrayRegion(wide, 0, 128, reinterpret_cast<jint*>(face->wide.data()));
  }
  {
    std::lock_guard<std::mutex> lock(g_lookMutex);
    g_faceAsked = std::move(face);
    ++g_lookTurn;
  }
  apartNow();
}

JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_wide(JNIEnv*, jclass) { return g_state.load() > 0 && g_wideSeen; }

// [state, fps, coreMs, frameWidth, frameHeight, audioOk, underruns]
JNIEXPORT jfloatArray JNICALL
Java_com_lacajadeark_Core_stats(JNIEnv* env, jclass) {
  jfloat v[7] = {(float)g_state.load(), g_fps.load(), g_coreMs.load(),
                 (float)g_frameW.load(), (float)g_frameH.load(),
                 g_audioOk ? 1.f : 0.f, (float)g_sound.shorts()};
  jfloatArray arr = env->NewFloatArray(7);
  env->SetFloatArrayRegion(arr, 0, 7, v);
  return arr;
}

// ---- for the panel ----

// 0 idle, 1 playing, 2 paused.
JNIEXPORT jint JNICALL
Java_com_lacajadeark_Core_state(JNIEnv*, jclass) {
  if (g_state.load() != 1) return 0;
  return g_paused ? 2 : 1;
}

// What the panel shows of the game, in lines of fields split by tabs (ark_panel.h). Empty: nothing yet.
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_game(JNIEnv* env, jclass) {
  g_asked = 10;
  std::string out;
  if (g_state.load() == 1) {
    std::lock_guard<std::mutex> lock(g_shotMutex);
    if (!g_shotRam.empty()) out = ark::panelText(g_rom, g_shotRam.data(), g_shotVram.data(), g_shotLight, g_begun);
  }
  return env->NewStringUTF(out.c_str());
}

// What has been said since the last time, a line for each one: map, place, who and what.
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_heard(JNIEnv* env, jclass) {
  std::string out;
  {
    std::lock_guard<std::mutex> lock(g_saidMutex);
    out.swap(g_said);
  }
  return env->NewStringUTF(out.c_str());
}

// The game whose pictures are asked for: known before it is played, for the menus.
struct Art {
  ark::Bytes data;
  ark::Rom rom;
  std::unique_ptr<const ark::Planner> planner;
};
std::mutex g_artMutex;
std::shared_ptr<const Art> g_art;

// Takes the ROM in [path] for the pictures. "es" or "en"; empty, and nothing taken, when it is not the game.
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_look(JNIEnv* env, jclass, jstring path) {
  const char* c = env->GetStringUTFChars(path, nullptr);
  FILE* f = std::fopen(c, "rb");
  env->ReleaseStringUTFChars(path, c);
  auto art = std::make_shared<Art>();
  if (f) {
    art->data.resize(0x400000);
    const size_t n = std::fread(art->data.data(), 1, art->data.size(), f);
    if (g_wordsAsked) g_words.put(art->data.data(), n, true);
    if (n == art->data.size()) art->rom = ark::Rom(art->data.data(), n);
    std::fclose(f);
  }
  if (!art->rom.ok()) return env->NewStringUTF("");
  art->planner = std::make_unique<const ark::Planner>(art->rom);
  const bool spanish = art->rom.language() == ark::Language::kSpanish;
  std::lock_guard<std::mutex> lock(g_artMutex);
  g_art = std::move(art);
  return env->NewStringUTF(spanish ? "es" : "en");
}

// What the game says of a thing, see ark_hands.h.
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_tell(JNIEnv* env, jclass, jint thing) {
  std::lock_guard<std::mutex> lock(g_artMutex);
  return env->NewStringUTF(g_art ? ark::describe(g_art->rom, thing).c_str() : "");
}

// For the museum, see ark_museum.h: "actor:<set>" or "monster:<number>".
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_about(JNIEnv* env, jclass, jstring name) {
  std::shared_ptr<const Art> art;
  {
    std::lock_guard<std::mutex> lock(g_artMutex);
    art = g_art;
  }
  const char* c = env->GetStringUTFChars(name, nullptr);
  const std::string what = c;
  env->ReleaseStringUTFChars(name, c);
  std::string out;
  if (art && what.rfind("actor:", 0) == 0) out = ark::Actors(art->rom).about(std::atoi(what.c_str() + 6));
  if (art && what.rfind("monster:", 0) == 0) out = ark::Actors(art->rom).monster(std::atoi(what.c_str() + 8));
  return env->NewStringUTF(out.c_str());
}

// The plan of where the game is, see ark_plan.h. Not from the main thread.
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_paths(JNIEnv* env, jclass) {
  std::shared_ptr<const Art> art;
  {
    std::lock_guard<std::mutex> lock(g_artMutex);
    art = g_art;
  }
  ark::Bytes ram;
  if (g_state.load() == 1) {
    std::lock_guard<std::mutex> lock(g_shotMutex);
    if (g_shotLight > 11) ram = g_shotRam;  // not halfway from one place to another
  }
  return env->NewStringUTF(art && !ram.empty() ? ark::planText(art->rom, *art->planner, ram.data()).c_str() : "");
}

// Of the game that look() has read, a line for each song: ms until its end, ms where it goes back to, or -1.
JNIEXPORT jstring JNICALL
Java_com_lacajadeark_Core_songs(JNIEnv* env, jclass) {
  std::shared_ptr<const Art> art;
  {
    std::lock_guard<std::mutex> lock(g_artMutex);
    art = g_art;
  }
  std::string out;
  if (art) {
    const ark::Songs songs(art->rom);
    for (int i = 0; i < ark::Songs::kSongs; ++i) {
      const auto l = songs.length(i);
      out += std::to_string((int)(l.once * 1000)) + '\t' + std::to_string(l.loops ? (int)(l.again * 1000) : -1) + '\n';
    }
  }
  return env->NewStringUTF(out.c_str());
}

// What was seen in a saved moment, from its "<state>.pic".
static ark::Picture savedPicture(const std::string& path) {
  ark::Picture p;
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), {});
  const int across = b.size() == 256 * 224 * 2 ? 256 : b.size() == (size_t)ark_wide::kView * 224 * 2 ? ark_wide::kView : 0;
  if (!across) return p;
  p.w = across;
  p.h = 224;
  for (size_t i = 0; i + 1 < b.size(); i += 2) {
    const uint32_t v = b[i] | b[i + 1] << 8, red = v >> 11, green = v >> 5 & 63, blue = v & 31;
    p.rgba.push_back((red << 3 | red >> 2) | (green << 2 | green >> 4) << 8 | (blue << 3 | blue >> 2) << 16 | 0xFF000000u);
  }
  return p;
}

// A picture, from the ROM ("icon:16", "box"...) or from the game ("area", "world"): width and height, four bytes
// each, and RGBA. Null when there is none. It may take some milliseconds: not from the main thread.
JNIEXPORT jbyteArray JNICALL
Java_com_lacajadeark_Core_pixels(JNIEnv* env, jclass, jstring name) {
  std::shared_ptr<const Art> art;
  {
    std::lock_guard<std::mutex> lock(g_artMutex);
    art = g_art;
  }
  if (!art) return nullptr;
  const char* c = env->GetStringUTFChars(name, nullptr);
  const std::string what = c;
  env->ReleaseStringUTFChars(name, c);
  ark::Bytes ram, vram;
  if (g_state.load() == 1) {
    std::lock_guard<std::mutex> lock(g_shotMutex);
    ram = g_shotRam;
    vram = g_shotVram;
  }
  // "x2:", "x4:", "x8:" or "x16:" before the name: so many times as big, by the network of light/ and what follows it.
  int times = 1;
  for (int n : {2, 4, 8, 16}) if (what.rfind("x" + std::to_string(n) + ":", 0) == 0) times = n;
  const std::string plain = times > 1 ? what.substr(what.find(':') + 1) : what;
  ark::Picture p = plain.rfind("shot:", 0) == 0 ? savedPicture(plain.substr(5)) : ark::panelPicture(art->rom, plain, ram, vram);
  if (p.rgba.empty()) return nullptr;
  if (times > 1) {
    p.rgba = ark_light::enlarge(p.rgba, p.w, p.h, plain == "hero" || plain.rfind("actor:", 0) == 0);
    p.w *= 4;
    p.h *= 4;
    if (times == 2) {
      p.rgba = ark_light::halve(p.rgba, p.w, p.h);
      p.w /= 2;
      p.h /= 2;
    } else if (times > 4) {
      p.rgba = ark_light::crisp(p.rgba, p.w, p.h, times / 4);
      p.w *= times / 4;
      p.h *= times / 4;
    }
  }
  const int32_t head[2] = {p.w, p.h};
  jbyteArray out = env->NewByteArray((jsize)(sizeof head + p.rgba.size() * 4));
  if (!out) return nullptr;
  env->SetByteArrayRegion(out, 0, sizeof head, reinterpret_cast<const jbyte*>(head));
  env->SetByteArrayRegion(out, sizeof head, (jsize)(p.rgba.size() * 4), reinterpret_cast<const jbyte*>(p.rgba.data()));
  return out;
}

}  // extern "C"
