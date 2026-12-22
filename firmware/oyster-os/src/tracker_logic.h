// Tracker logic: synth/drum DSP, sequencer timing, song model and the save-file format.
// Pure C++ (no Arduino/ESP headers) so it compiles and is unit-tested on the host (pio test -e native).
//
// Derived from Cardputer-Adv-Tracker (MIT, commit 5c7e4f7a): voice DSP, drum synthesis, note table, demo pattern and
// default patch values are ported from CardputerTracker.ino. See THIRD_PARTY.md. Differences from upstream:
//   * voice parameters live in the Song (single source of truth) instead of inside each voice;
//   * the sequencer runs per audio sample (integer accumulator) instead of a millis() poll in the UI loop;
//   * save/load (versioned, CRC-protected file format) is new.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace trk {

constexpr int SAMPLE_RATE = 22050;
constexpr int NUM_SYNTHS = 3, NUM_DRUMS = 4, NUM_STEPS = 16, NUM_PATTERNS = 4, NUM_SLOTS = 8;
constexpr int BPM_MIN = 40, BPM_MAX = 300, OCT_MIN = 2, OCT_MAX = 7;
constexpr int NAME_LEN = 12;

// (named TN_* because Arduino.h already defines NOTE_C etc. for the LEDC tone API)
enum Note : uint8_t { TN_EMPTY = 0, TN_C, TN_CS, TN_D, TN_DS, TN_E, TN_F, TN_FS, TN_G, TN_GS, TN_A, TN_AS, TN_B };
enum Wave : uint8_t { W_SAW = 0, W_SQUARE, W_TRI, W_SINE, W_COUNT };
enum DrumType : uint8_t { D_KICK = 0, D_SNARE, D_HIHAT, D_CLAP };

extern const char *const NOTE_NAMES[13];
extern const char *const WAVE_NAMES[4];

// Frequency of a note (C0 = 16.35 Hz table, doubled per octave). 0 for empty / invalid notes.
float noteToFreq(uint8_t note, uint8_t octave);

// ---- song model ---------------------------------------------------------------------------------------------
struct SynthCell {
  uint8_t note;    // 0 = empty, 1..12
  uint8_t octave;  // 2..7 for real notes
  bool accent;
  bool slide;  // glide into the next step's note
};
struct DrumCell {
  bool kick, snare, hihat, clap;
};
struct Pattern {
  SynthCell synth[NUM_SYNTHS][NUM_STEPS];
  DrumCell drums[NUM_STEPS];
};
struct SynthParams {
  uint8_t waveform;   // Wave
  float cutoff;       // 0..1
  float reso;         // 0..1
  float envAmt;       // 0..1
  float ampDecRate;   // per-sample multiplier, 0.999 (short) .. 0.99999 (long)
  float volume;       // 0..1
};
struct Song {
  Pattern patterns[NUM_PATTERNS];
  SynthParams synth[NUM_SYNTHS];
  uint16_t bpm;
  bool synthMute[NUM_SYNTHS];
  bool drumMute;
  char name[NAME_LEN + 1];
};

constexpr float DEC_MIN = 0.999f, DEC_MAX = 0.99999f;

void defaultSong(Song &s);                 // upstream power-on patch + empty patterns
void loadDemo(Song &s, int patternIndex);  // upstream "acid house" demo into one pattern (+ patches, as upstream)
void clearCell(Song &s, int pat, int track, int step, uint8_t octave);
void setNote(Song &s, int pat, int track, int step, uint8_t note, uint8_t octave);  // synth tracks only
void toggleDrum(Song &s, int pat, int step, int lane);                              // lane 0..3 = K S H C

// ---- friendly helpers for the beginner interface ---------------------------------------------------------------------
void noteLabel(uint8_t note, uint8_t octave, char *out6);        // "C4", "C#4", "---" for an empty cell
bool transposeCell(SynthCell &c, int semitones);                 // moves a note up/down, crossing octaves; false (unchanged) if it would leave OCT_MIN..OCT_MAX
bool cellOn(const Pattern &p, int row, int step);                // rows: 0 Kick, 1 Snare, 2 Hi-hat, 3 Clap, 4 Bass, 5 Lead, 6 Bell
constexpr int NUM_ROWS = NUM_DRUMS + NUM_SYNTHS;

// Starter beats (pattern A of a fresh song, with matching sounds and speed). Index 0 is an empty grid.
constexpr int NUM_STARTERS = 5;
const char *starterName(int i);   // <= NAME_LEN chars: "Empty", "House", "Hip-hop", "Funk", "Acid"
const char *starterBlurb(int i);  // <= 38 chars, shown in the New-beat list
void loadStarter(Song &s, int i); // whole song reset: sounds, speed, name, pattern A; parts B-D empty

// ---- sequencer timing ---------------------------------------------------------------------------------------
// 16th notes. Integer accumulator: every audio sample adds bpm*4; a step is due when it reaches SAMPLE_RATE*60.
// reset() makes the very next tick fire step 0 immediately. No swing exists (none in upstream either).
struct Sequencer {
  static constexpr uint64_t THRESH = (uint64_t)SAMPLE_RATE * 60;
  uint64_t acc = 0;
  uint8_t next = 0;
  bool pending = true;
  void reset() {
    acc = 0;
    next = 0;
    pending = true;
  }
  bool tick(uint16_t bpm, uint8_t &stepOut) {
    if (pending) {
      pending = false;
      acc = 0;
    } else {
      acc += (uint64_t)bpm * 4;
      if (acc < THRESH) return false;
      acc -= THRESH;
    }
    stepOut = next;
    next = (uint8_t)((next + 1) % NUM_STEPS);
    return true;
  }
};

// ---- voices ---------------------------------------------------------------------------------------------------
struct SynthVoice {
  float phase = 0, freq = 0, targetFreq = 0;
  float fltLP = 0, fltBP = 0;
  float ampEnv = 0, filtEnv = 0;
  bool accent = false, active = false, slideActive = false;
  void reset() { *this = SynthVoice(); }
  void noteOn(float newFreq, bool acc, bool slide);
  float render(const SynthParams &p);
};
struct DrumVoice {
  float phase = 0, freq = 60, pitchEnv = 0, ampEnv = 0, decayMul = 0.9995f, pitchDecMul = 0.999f, noiseAmt = 0, toneMix = 1;
  bool active = false;
  uint32_t noiseSeed = 12345;
  void reset() { *this = DrumVoice(); }
  void trigger(DrumType type, uint32_t seed);
  float render();
};

// ---- engine: everything the audio task runs ---------------------------------------------------------------------
// Threading: the audio task is the only writer of voice state and calls render(). The UI thread edits `song` fields and
// the atomics below. Torn reads of a song cell can at worst play a wrong note once; nothing can crash.
constexpr int SCOPE_LEN = 128;
struct Engine {
  Song song;
  SynthVoice synths[NUM_SYNTHS];
  DrumVoice drums[NUM_DRUMS];
  Sequencer seq;
  std::atomic<bool> playing{false};
  std::atomic<uint8_t> curPattern{0};
  std::atomic<uint8_t> lastStep{0xFF};   // step most recently triggered (0xFF = none)
  std::atomic<uint32_t> preview{0};      // request: 0x80000000 | track<<16 | note<<8 | octave
  std::atomic<uint16_t> scopeHead{0};
  float scope[SCOPE_LEN] = {0};
  uint32_t drumCounter = 0;
  uint32_t sampleCount = 0;
  bool wasPlaying = false;

  void init();                           // defaults + silence
  // track 0..2 = synth (note, octave); track NUM_SYNTHS + lane = a drum hit (note and octave ignored)
  void requestPreview(int track, uint8_t note, uint8_t octave) {
    preview.store(0x80000000u | ((uint32_t)track << 16) | ((uint32_t)note << 8) | octave, std::memory_order_release);
  }
  // Fill n samples (mono int16). Sequencer steps trigger at their exact sample position.
  void render(int16_t *out, size_t n);
  void triggerStep(uint8_t step);
};

// ---- save file ------------------------------------------------------------------------------------------------------
// File layout (little endian), version 1:
//   0   "OTRK"            magic
//   4   u8 version = 1
//   5   u8 reserved = 0
//   6   u16 payloadLen = PAYLOAD_LEN
//   8   payload (below)
//   8+payloadLen  u32 CRC-32 (IEEE) of every byte before it
// payload: u16 bpm | u8 flags (bit0..2 synth mutes, bit3 drum mute, rest 0) | char name[12] (printable ASCII, NUL padded) |
//   3 x { u8 wave | u16 cutoff | u16 reso | u16 envAmt | u16 volume (per-mille 0..1000) | u32 decay (rate*1e8) } |
//   4 patterns x { 3 x 16 x { u8 note | u8 octave | u8 bits (b0 accent, b1 slide) } | 16 x u8 drums (b0..b3 K S H C) }
constexpr size_t HEADER_LEN = 8;
constexpr size_t PAYLOAD_LEN = 2 + 1 + NAME_LEN + NUM_SYNTHS * 13 + NUM_PATTERNS * (NUM_SYNTHS * NUM_STEPS * 3 + NUM_STEPS);
constexpr size_t FILE_LEN = HEADER_LEN + PAYLOAD_LEN + 4;
constexpr uint8_t FILE_VERSION = 1;

enum class LoadResult : uint8_t { Ok = 0, TooShort, TooLong, BadMagic, BadVersion, BadLength, BadCrc, BadField };
const char *loadResultText(LoadResult r);

uint32_t crc32(const uint8_t *data, size_t n);
// Returns FILE_LEN, or 0 if cap < FILE_LEN. Out-of-range values are clamped so the output always validates.
size_t serialize(const Song &s, uint8_t *out, size_t cap);
// Validates everything first; `out` is modified only when the result is Ok (never partially applied).
LoadResult deserialize(const uint8_t *in, size_t n, Song &out);

// ---- slots / names ----------------------------------------------------------------------------------------------------
bool slotPath(int slot, char *buf, size_t cap);     // "/trk/slotN.otk"
bool slotTmpPath(int slot, char *buf, size_t cap);  // "/trk/slotN.tmp"
bool draftPath(char *buf, size_t cap);               // "/trk/draft.otk": unsaved work kept when you leave
bool draftTmpPath(char *buf, size_t cap);            // "/trk/draft.tmp"
void defaultName(int slot, char *out13);             // "SONG n"
void sanitizeName(const char *in, char *out13);      // printable ASCII, <= 12 chars, trailing spaces trimmed

}  // namespace trk
