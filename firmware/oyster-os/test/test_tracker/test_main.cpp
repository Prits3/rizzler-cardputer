// Host tests for src/tracker_logic.cpp (save-file format, sequencer timing, DSP sanity, engine behaviour).
#include <unity.h>

#include <cmath>
#include <cstring>
#include <vector>

#include "tracker_logic.h"

using namespace trk;

static std::vector<uint8_t> fileOf(const Song &s) {
  std::vector<uint8_t> v(FILE_LEN);
  TEST_ASSERT_EQUAL_UINT32(FILE_LEN, serialize(s, v.data(), v.size()));
  return v;
}
static void refix(std::vector<uint8_t> &f) {  // recompute CRC so only the field under test is wrong
  uint32_t c = crc32(f.data(), f.size() - 4);
  for (int i = 0; i < 4; i++) f[f.size() - 4 + i] = (uint8_t)(c >> (8 * i));
}
static Song demoSong() {
  Song s;
  defaultSong(s);
  loadDemo(s, 0);
  std::strcpy(s.name, "ACID TEST");
  s.synthMute[1] = true;
  return s;
}
static Song sentinel() {
  Song s;
  defaultSong(s);
  s.bpm = 77;
  std::strcpy(s.name, "UNTOUCHED");
  return s;
}
static void assertUntouched(const Song &s) {
  TEST_ASSERT_EQUAL_UINT16(77, s.bpm);
  TEST_ASSERT_EQUAL_STRING("UNTOUCHED", s.name);
}

// ---- crc / layout ------------------------------------------------------------------------------------------------
static void test_crc32_vector() {
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32((const uint8_t *)"123456789", 9));
  TEST_ASSERT_EQUAL_HEX32(0u, crc32((const uint8_t *)"", 0));
}
static void test_layout_constants() {
  TEST_ASSERT_EQUAL_UINT32(694, PAYLOAD_LEN);
  TEST_ASSERT_EQUAL_UINT32(706, FILE_LEN);
  Song s = demoSong();
  auto f = fileOf(s);
  TEST_ASSERT_EQUAL_MEMORY("OTRK", f.data(), 4);
  TEST_ASSERT_EQUAL_UINT8(1, f[4]);
  TEST_ASSERT_EQUAL_UINT8(0, f[5]);
  TEST_ASSERT_EQUAL_UINT16(694, f[6] | (f[7] << 8));
  uint8_t small[10];
  TEST_ASSERT_EQUAL_UINT32(0, serialize(s, small, sizeof small));
}

// ---- round trips -----------------------------------------------------------------------------------------------------
static void assertSongsMatch(const Song &a, const Song &b) {
  TEST_ASSERT_EQUAL_UINT16(a.bpm, b.bpm);
  TEST_ASSERT_EQUAL_STRING(a.name, b.name);
  TEST_ASSERT_EQUAL_UINT8(a.drumMute, b.drumMute);
  for (int i = 0; i < NUM_SYNTHS; i++) {
    TEST_ASSERT_EQUAL_UINT8(a.synthMute[i], b.synthMute[i]);
    TEST_ASSERT_EQUAL_UINT8(a.synth[i].waveform, b.synth[i].waveform);
    TEST_ASSERT_FLOAT_WITHIN(0.0006f, a.synth[i].cutoff, b.synth[i].cutoff);
    TEST_ASSERT_FLOAT_WITHIN(0.0006f, a.synth[i].reso, b.synth[i].reso);
    TEST_ASSERT_FLOAT_WITHIN(0.0006f, a.synth[i].envAmt, b.synth[i].envAmt);
    TEST_ASSERT_FLOAT_WITHIN(0.0006f, a.synth[i].volume, b.synth[i].volume);
    TEST_ASSERT_FLOAT_WITHIN(2e-8f, a.synth[i].ampDecRate, b.synth[i].ampDecRate);
  }
  for (int p = 0; p < NUM_PATTERNS; p++) {
    for (int t = 0; t < NUM_SYNTHS; t++)
      for (int s = 0; s < NUM_STEPS; s++) {
        TEST_ASSERT_EQUAL_UINT8(a.patterns[p].synth[t][s].note, b.patterns[p].synth[t][s].note);
        TEST_ASSERT_EQUAL_UINT8(a.patterns[p].synth[t][s].octave, b.patterns[p].synth[t][s].octave);
        TEST_ASSERT_EQUAL_UINT8(a.patterns[p].synth[t][s].accent, b.patterns[p].synth[t][s].accent);
        TEST_ASSERT_EQUAL_UINT8(a.patterns[p].synth[t][s].slide, b.patterns[p].synth[t][s].slide);
      }
    for (int s = 0; s < NUM_STEPS; s++) {
      const DrumCell &x = a.patterns[p].drums[s], &y = b.patterns[p].drums[s];
      TEST_ASSERT_TRUE(x.kick == y.kick && x.snare == y.snare && x.hihat == y.hihat && x.clap == y.clap);
    }
  }
}
static void test_roundtrip_demo() {
  Song a = demoSong(), b = sentinel();
  auto f = fileOf(a);
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), b) == LoadResult::Ok);
  assertSongsMatch(a, b);
  auto f2 = fileOf(b);  // idempotent: load then save yields identical bytes
  TEST_ASSERT_TRUE(f == f2);
}
static void test_roundtrip_boundaries() {
  Song a;
  defaultSong(a);
  a.bpm = BPM_MAX;
  std::strcpy(a.name, "123456789012");  // exactly 12 chars
  for (int p = 0; p < NUM_PATTERNS; p++) {
    for (int t = 0; t < NUM_SYNTHS; t++)
      for (int s = 0; s < NUM_STEPS; s++) a.patterns[p].synth[t][s] = {(uint8_t)(1 + (s % 12)), (uint8_t)(s % 2 ? OCT_MAX : OCT_MIN), s % 3 == 0, s % 5 == 0};
    for (int s = 0; s < NUM_STEPS; s++) a.patterns[p].drums[s] = {true, true, true, true};
  }
  a.synth[0] = {W_SINE, 0.0f, 0.0f, 0.0f, DEC_MIN, 0.0f};
  a.synth[1] = {W_SQUARE, 1.0f, 1.0f, 1.0f, DEC_MAX, 1.0f};
  a.synthMute[0] = a.synthMute[1] = a.synthMute[2] = a.drumMute = true;
  Song b = sentinel();
  auto f = fileOf(a);
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), b) == LoadResult::Ok);
  assertSongsMatch(a, b);
  a.bpm = BPM_MIN;
  a.name[0] = 0;  // empty name allowed
  f = fileOf(a);
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), b) == LoadResult::Ok);
  TEST_ASSERT_EQUAL_UINT16(BPM_MIN, b.bpm);
  TEST_ASSERT_EQUAL_STRING("", b.name);
}
static void test_serialize_clamps_garbage_so_output_validates() {
  Song a;
  defaultSong(a);
  a.bpm = 9999;
  a.synth[0] = {9, NAN, 5.0f, -3.0f, 2.0f, INFINITY};
  a.patterns[0].synth[0][0] = {99, 200, true, true};
  a.patterns[0].synth[0][1] = {TN_C, 0, false, false};
  Song b = sentinel();
  auto f = fileOf(a);
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), b) == LoadResult::Ok);
  TEST_ASSERT_EQUAL_UINT16(BPM_MAX, b.bpm);
  TEST_ASSERT_EQUAL_UINT8(0, b.patterns[0].synth[0][0].note);
  TEST_ASSERT_EQUAL_UINT8(OCT_MIN, b.patterns[0].synth[0][1].octave);
  TEST_ASSERT_EQUAL_UINT8(W_SAW, b.synth[0].waveform);
}

// ---- corruption classes ----------------------------------------------------------------------------------------------
static void test_every_single_byte_corruption_rejected() {
  auto f = fileOf(demoSong());
  for (size_t i = 0; i < f.size(); i++) {
    for (uint8_t x : {(uint8_t)0xFF, (uint8_t)0x01, (uint8_t)0x80}) {
      auto g = f;
      g[i] ^= x;
      Song out = sentinel();
      TEST_ASSERT_FALSE(deserialize(g.data(), g.size(), out) == LoadResult::Ok);
      assertUntouched(out);
    }
  }
}
static void test_truncation_at_every_length() {
  auto f = fileOf(demoSong());
  for (size_t n = 0; n < f.size(); n++) {
    Song out = sentinel();
    TEST_ASSERT_TRUE(deserialize(f.data(), n, out) == LoadResult::TooShort);
    assertUntouched(out);
  }
}
static void test_oversize_and_garbage() {
  auto f = fileOf(demoSong());
  f.push_back(0);
  Song out = sentinel();
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), out) == LoadResult::TooLong);
  std::vector<uint8_t> big(10000, 0xAB);
  TEST_ASSERT_TRUE(deserialize(big.data(), big.size(), out) == LoadResult::BadMagic);
  TEST_ASSERT_TRUE(deserialize(nullptr, 0, out) == LoadResult::TooShort);
  assertUntouched(out);
}
static void test_version_mismatch() {
  for (uint8_t v : {(uint8_t)0, (uint8_t)2, (uint8_t)255}) {
    auto f = fileOf(demoSong());
    f[4] = v;
    refix(f);  // valid CRC, still rejected: unknown versions are never interpreted
    Song out = sentinel();
    TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), out) == LoadResult::BadVersion);
    assertUntouched(out);
  }
}
static void test_bad_length_field_and_crc() {
  auto f = fileOf(demoSong());
  f[6] = 0xFF;
  refix(f);
  Song out = sentinel();
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), out) == LoadResult::BadLength);
  f = fileOf(demoSong());
  f[100] ^= 1;  // payload change, CRC not fixed
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), out) == LoadResult::BadCrc);
  assertUntouched(out);
}

// Offsets into the file for field-level tests.
static constexpr size_t O_BPM = HEADER_LEN, O_FLAGS = HEADER_LEN + 2, O_NAME = HEADER_LEN + 3, O_SYN = O_NAME + NAME_LEN,
                        O_PAT = O_SYN + NUM_SYNTHS * 13;
static void expectBadField(std::vector<uint8_t> f) {
  refix(f);
  Song out = sentinel();
  TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), out) == LoadResult::BadField);
  assertUntouched(out);  // nothing applied even though earlier fields were valid
}
static void test_field_validation() {
  const auto base = fileOf(demoSong());
  auto g = base;
  g[O_BPM] = 39; g[O_BPM + 1] = 0; expectBadField(g);
  g = base; g[O_BPM] = 0x2D; g[O_BPM + 1] = 0x01; expectBadField(g);        // 301
  g = base; g[O_FLAGS] = 0x10; expectBadField(g);                            // reserved flag bit
  g = base; g[O_NAME] = 0x07; expectBadField(g);                             // control char in name
  g = base; g[O_NAME + 11] = 'X'; expectBadField(g);                         // text after NUL padding
  g = base; g[5] = 1; expectBadField(g);                                     // reserved header byte
  g = base; g[O_SYN] = 4; expectBadField(g);                                 // waveform
  g = base; g[O_SYN + 1] = 0xE9; g[O_SYN + 2] = 0x03; expectBadField(g);     // cutoff 1001
  g = base; g[O_SYN + 9] = 0; g[O_SYN + 10] = 0; g[O_SYN + 11] = 0; g[O_SYN + 12] = 0; expectBadField(g);  // decay 0
  g = base; g[O_PAT] = 13; expectBadField(g);                                // note 13
  g = base; g[O_PAT] = 1; g[O_PAT + 1] = 8; expectBadField(g);               // octave 8
  g = base; g[O_PAT] = 1; g[O_PAT + 1] = 1; expectBadField(g);               // octave below 2 on a real note
  g = base; g[O_PAT + 2] = 4; expectBadField(g);                             // unknown cell bit
  g = base; g[O_PAT + 48] = 0x10; expectBadField(g);                         // unknown drum bit
  g = base; g[FILE_LEN - 4 - 1] = 0x20; expectBadField(g);                   // bad byte in the very LAST pattern
}

// ---- slots / names ------------------------------------------------------------------------------------------------------
static void test_slots_and_names() {
  char b[32];
  TEST_ASSERT_TRUE(slotPath(0, b, sizeof b));
  TEST_ASSERT_EQUAL_STRING("/trk/slot0.otk", b);
  TEST_ASSERT_TRUE(slotPath(NUM_SLOTS - 1, b, sizeof b));
  TEST_ASSERT_EQUAL_STRING("/trk/slot7.otk", b);
  TEST_ASSERT_FALSE(slotPath(NUM_SLOTS, b, sizeof b));
  TEST_ASSERT_FALSE(slotPath(-1, b, sizeof b));
  TEST_ASSERT_FALSE(slotPath(3, b, 5));  // too small a buffer
  TEST_ASSERT_TRUE(slotTmpPath(3, b, sizeof b));
  TEST_ASSERT_EQUAL_STRING("/trk/slot3.tmp", b);
  char n[NAME_LEN + 1];
  defaultName(2, n);
  TEST_ASSERT_EQUAL_STRING("SONG 3", n);
  sanitizeName("a very long song name indeed", n);
  TEST_ASSERT_EQUAL_STRING("a very long", n);  // 12 chars cut, trailing space trimmed
  sanitizeName("tab\there\xC3\xA9", n);
  TEST_ASSERT_EQUAL_STRING("tab?here??", n);
  sanitizeName("   ", n);
  TEST_ASSERT_EQUAL_STRING("", n);
  sanitizeName(nullptr, n);
  TEST_ASSERT_EQUAL_STRING("", n);
}

// ---- sequencer ---------------------------------------------------------------------------------------------------------
static int countSteps(Sequencer &q, uint16_t bpm, size_t samples, std::vector<uint8_t> *seen = nullptr) {
  int c = 0;
  uint8_t st;
  for (size_t i = 0; i < samples; i++)
    if (q.tick(bpm, st)) {
      c++;
      if (seen) seen->push_back(st);
    }
  return c;
}
static void test_sequencer_8_steps_per_second_at_120() {
  Sequencer q;
  q.reset();
  TEST_ASSERT_EQUAL_INT(8, countSteps(q, 120, SAMPLE_RATE));  // first step fires on the first sample
}
static void test_sequencer_first_tick_fires_step0_and_wraps() {
  Sequencer q;
  q.reset();
  std::vector<uint8_t> seen;
  countSteps(q, 300, SAMPLE_RATE * 4, &seen);
  TEST_ASSERT_TRUE(seen.size() > 40);
  TEST_ASSERT_EQUAL_UINT8(0, seen[0]);
  for (size_t i = 0; i < seen.size(); i++) TEST_ASSERT_EQUAL_UINT8(i % 16, seen[i]);
}
static void test_sequencer_long_run_is_exact_for_every_bpm() {
  for (uint16_t bpm : {(uint16_t)40, (uint16_t)128, (uint16_t)133, (uint16_t)300}) {
    Sequencer q;
    q.reset();
    size_t n = (size_t)SAMPLE_RATE * 30;
    // exact count: first step at tick 0, then floor((n-1)*bpm*4 / (rate*60))
    uint64_t expect = 1 + ((uint64_t)(n - 1) * bpm * 4) / Sequencer::THRESH;
    TEST_ASSERT_EQUAL_UINT64(expect, (uint64_t)countSteps(q, bpm, n));
  }
}
static void test_sequencer_bpm_change_and_restart() {
  Sequencer q;
  q.reset();
  int a = countSteps(q, 60, SAMPLE_RATE * 2);   // 4 steps/s
  int b = countSteps(q, 240, SAMPLE_RATE * 2);  // 16 steps/s
  TEST_ASSERT_EQUAL_INT(8, a);
  TEST_ASSERT_INT_WITHIN(1, 32, b);
  q.reset();  // restart: immediate step 0 again
  uint8_t st = 99;
  TEST_ASSERT_TRUE(q.tick(128, st));
  TEST_ASSERT_EQUAL_UINT8(0, st);
}

// ---- voices -------------------------------------------------------------------------------------------------------------
static void test_note_table() {
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 440.0f, noteToFreq(TN_A, 4));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 16.35f * 4, noteToFreq(TN_C, 2));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, noteToFreq(TN_EMPTY, 4));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, noteToFreq(13, 4));
}
static void test_synth_voices_bounded_and_decay() {
  for (uint8_t w = 0; w < W_COUNT; w++) {
    SynthParams p = {w, 0.5f, 1.0f, 1.0f, 0.9990f, 1.0f};  // max resonance, fastest decay
    SynthVoice v;
    v.noteOn(noteToFreq(TN_A, 4), true, false);
    float peak = 0;
    int n = 0;
    while (v.active && n < SAMPLE_RATE * 5) {
      float x = v.render(p);
      TEST_ASSERT_TRUE(std::isfinite(x));
      if (std::fabs(x) > peak) peak = std::fabs(x);
      n++;
    }
    TEST_ASSERT_FALSE(v.active);  // decayed to silence
    TEST_ASSERT_TRUE(peak > 0.05f && peak < 4.0f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, v.render(p));
  }
}
static void test_slide_glides_instead_of_retriggering() {
  SynthParams p = {W_SAW, 0.5f, 0.3f, 0.5f, 0.99985f, 0.8f};
  SynthVoice v;
  v.noteOn(100.0f, false, false);
  for (int i = 0; i < 100; i++) v.render(p);
  v.ampEnv = 0.9f;
  v.noteOn(200.0f, false, true);
  TEST_ASSERT_TRUE(v.slideActive);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, v.freq);
  for (int i = 0; i < 4000; i++) v.render(p);
  TEST_ASSERT_TRUE(v.freq > 190.0f && v.freq <= 200.0f);
  v.noteOn(300.0f, false, false);  // hard note: jump immediately
  TEST_ASSERT_EQUAL_FLOAT(300.0f, v.freq);
  TEST_ASSERT_FALSE(v.slideActive);
}
static void test_drums_trigger_and_decay() {
  for (int t = 0; t < 4; t++) {
    DrumVoice d;
    d.trigger((DrumType)t, 1);
    TEST_ASSERT_TRUE(d.active);
    float peak = 0;
    int n = 0;
    while (d.active && n < SAMPLE_RATE * 5) {
      float x = d.render();
      TEST_ASSERT_TRUE(std::isfinite(x));
      if (std::fabs(x) > peak) peak = std::fabs(x);
      n++;
    }
    TEST_ASSERT_FALSE(d.active);
    TEST_ASSERT_TRUE(peak > 0.05f && peak < 2.0f);
  }
}

// ---- engine --------------------------------------------------------------------------------------------------------------
static int peakOf(const std::vector<int16_t> &v) {
  int p = 0;
  for (int16_t x : v) p = std::max(p, std::abs((int)x));
  return p;
}
static void renderChunks(Engine &e, std::vector<int16_t> &out, size_t total, size_t chunk) {
  out.assign(total, 0);
  for (size_t i = 0; i < total; i += chunk) e.render(out.data() + i, std::min(chunk, total - i));
}
static void test_engine_idle_is_silent() {
  Engine e;
  e.init();
  loadDemo(e.song, 0);
  std::vector<int16_t> o;
  renderChunks(e, o, 4096, 256);
  TEST_ASSERT_EQUAL_INT(0, peakOf(o));
  TEST_ASSERT_EQUAL_UINT8(0xFF, e.lastStep.load());
}
static void test_engine_plays_demo_and_stays_in_range() {
  Engine e;
  e.init();
  loadDemo(e.song, 0);
  e.playing = true;
  std::vector<int16_t> o;
  renderChunks(e, o, SAMPLE_RATE * 2, 256);
  int pk = peakOf(o);
  TEST_ASSERT_TRUE(pk > 1000);
  TEST_ASSERT_TRUE(pk <= 12000);  // soft clip ceiling
  TEST_ASSERT_TRUE(e.lastStep.load() < 16);
}
static void test_engine_chunk_size_independent() {
  Engine a, b;
  a.init(); b.init();
  loadDemo(a.song, 0); loadDemo(b.song, 0);
  a.playing = b.playing = true;
  std::vector<int16_t> x, y;
  renderChunks(a, x, 8192, 256);
  renderChunks(b, y, 8192, 37);  // odd chunking must not change the audio
  TEST_ASSERT_TRUE(x == y);
}
static void test_engine_mutes_stop_and_pattern_select() {
  Engine e;
  e.init();
  loadDemo(e.song, 0);
  e.song.synthMute[0] = e.song.synthMute[1] = e.song.synthMute[2] = true;
  e.song.drumMute = true;
  e.playing = true;
  std::vector<int16_t> o;
  renderChunks(e, o, SAMPLE_RATE, 256);
  TEST_ASSERT_EQUAL_INT(0, peakOf(o));
  e.song.drumMute = false;
  renderChunks(e, o, SAMPLE_RATE, 256);
  TEST_ASSERT_TRUE(peakOf(o) > 500);            // drums only
  e.curPattern = 1;                              // pattern B is empty: tails decay then silence
  renderChunks(e, o, SAMPLE_RATE * 4, 256);
  std::vector<int16_t> tail(o.end() - 2000, o.end());
  TEST_ASSERT_EQUAL_INT(0, peakOf(tail));
}
static void test_engine_step_timing_inside_buffers() {
  // kick only on step 1 at 120 BPM: it must start at sample ~2757 (= 2756.25 rounded up), not at a 256-sample buffer edge
  Engine e;
  e.init();
  e.song.patterns[0].drums[1].kick = true;
  e.song.bpm = 120;
  e.playing = true;
  std::vector<int16_t> o;
  renderChunks(e, o, 4000, 256);
  size_t first = 0;
  while (first < o.size() && o[first] == 0) first++;
  TEST_ASSERT_TRUE(first >= 2750 && first <= 2775);
  TEST_ASSERT_TRUE(first % 256 != 0);
  TEST_ASSERT_EQUAL_UINT8(1, e.lastStep.load());
}
static void test_engine_preview_note_plays_when_stopped() {
  Engine e;
  e.init();
  e.requestPreview(0, TN_A, 4);
  std::vector<int16_t> o;
  renderChunks(e, o, 2048, 256);
  TEST_ASSERT_TRUE(peakOf(o) > 500);
  Engine f;
  f.init();
  f.requestPreview(7, TN_A, 4);  // invalid track ignored
  renderChunks(f, o, 2048, 256);
  TEST_ASSERT_EQUAL_INT(0, peakOf(o));
  TEST_ASSERT_EQUAL_UINT32(0, f.preview.load());  // request consumed either way
}

// ---- beginner interface helpers and starter beats ---------------------------------------------------------------------------------
static void test_note_labels_and_transpose() {
  char b[8];
  noteLabel(TN_C, 4, b);   TEST_ASSERT_EQUAL_STRING("C4", b);
  noteLabel(TN_CS, 3, b);  TEST_ASSERT_EQUAL_STRING("C#3", b);
  noteLabel(TN_B, 7, b);   TEST_ASSERT_EQUAL_STRING("B7", b);
  noteLabel(TN_EMPTY, 4, b); TEST_ASSERT_EQUAL_STRING("---", b);
  SynthCell c = {TN_B, 3, false, false};
  TEST_ASSERT_TRUE(transposeCell(c, 1));  // B3 up one semitone is C4
  TEST_ASSERT_EQUAL_UINT8(TN_C, c.note);
  TEST_ASSERT_EQUAL_UINT8(4, c.octave);
  TEST_ASSERT_TRUE(transposeCell(c, -1));
  TEST_ASSERT_EQUAL_UINT8(TN_B, c.note);
  TEST_ASSERT_EQUAL_UINT8(3, c.octave);
  SynthCell lo = {TN_C, OCT_MIN, false, false};
  TEST_ASSERT_FALSE(transposeCell(lo, -1));  // refuses, unchanged
  TEST_ASSERT_EQUAL_UINT8(TN_C, lo.note);
  TEST_ASSERT_EQUAL_UINT8(OCT_MIN, lo.octave);
  SynthCell hi = {TN_B, OCT_MAX, false, false};
  TEST_ASSERT_FALSE(transposeCell(hi, 1));
  SynthCell e = {TN_EMPTY, 0, false, false};
  TEST_ASSERT_FALSE(transposeCell(e, 1));
}

static void test_starter_beats_are_valid_and_audible() {
  TEST_ASSERT_EQUAL_INT(7, NUM_ROWS);
  for (int i = 0; i < NUM_STARTERS; i++) {
    Song s;
    loadStarter(s, i);
    TEST_ASSERT_TRUE(std::strlen(starterName(i)) > 0 && std::strlen(starterName(i)) <= (size_t)NAME_LEN);
    TEST_ASSERT_EQUAL_STRING(starterName(i), s.name);
    TEST_ASSERT_TRUE(std::strlen(starterBlurb(i)) > 0 && std::strlen(starterBlurb(i)) <= 38);
    TEST_ASSERT_TRUE(s.bpm >= BPM_MIN && s.bpm <= BPM_MAX);
    // every starter round-trips through the save format unchanged
    std::vector<uint8_t> f = fileOf(s);
    Song back;
    TEST_ASSERT_TRUE(deserialize(f.data(), f.size(), back) == LoadResult::Ok);
    TEST_ASSERT_EQUAL_MEMORY(f.data(), fileOf(back).data(), f.size());
    // notes stay inside the playable range, parts B-D are empty
    int on = 0;
    for (int r = 0; r < NUM_ROWS; r++)
      for (int st = 0; st < NUM_STEPS; st++) on += cellOn(s.patterns[0], r, st);
    for (int pi = 1; pi < NUM_PATTERNS; pi++)
      for (int r = 0; r < NUM_ROWS; r++)
        for (int st = 0; st < NUM_STEPS; st++) TEST_ASSERT_FALSE(cellOn(s.patterns[pi], r, st));
    for (int t = 0; t < NUM_SYNTHS; t++)
      for (int st = 0; st < NUM_STEPS; st++) {
        const SynthCell &c = s.patterns[0].synth[t][st];
        if (c.note != TN_EMPTY) TEST_ASSERT_TRUE(c.note <= TN_B && c.octave >= OCT_MIN && c.octave <= OCT_MAX);
      }
    if (i == 0) {
      TEST_ASSERT_EQUAL_INT(0, on);
      continue;
    }
    TEST_ASSERT_TRUE(on >= 12);
    for (int st = 0; st < NUM_STEPS; st += 4) TEST_ASSERT_TRUE(i == 2 || i == 3 || cellOn(s.patterns[0], 0, st));  // house and acid: kick on every beat
    // it makes sound when played
    Engine e;
    e.init();
    e.song = s;
    e.playing = true;
    std::vector<int16_t> o;
    renderChunks(e, o, 44100 * 2, 256);
    TEST_ASSERT_TRUE(peakOf(o) > 2000);
    TEST_ASSERT_TRUE(peakOf(o) <= 12000);
  }
  Song bad;
  loadStarter(bad, 99);  // out of range falls back to Empty
  TEST_ASSERT_EQUAL_STRING("Empty", bad.name);
}

static void test_drum_preview_and_draft_paths() {
  for (int lane = 0; lane < NUM_DRUMS; lane++) {
    Engine e;
    e.init();
    e.requestPreview(NUM_SYNTHS + lane, 0, 0);
    std::vector<int16_t> o;
    renderChunks(e, o, 4096, 256);
    TEST_ASSERT_TRUE_MESSAGE(peakOf(o) > 300, "drum preview is silent");
  }
  char p[40], t[40];
  TEST_ASSERT_TRUE(draftPath(p, sizeof p) && draftTmpPath(t, sizeof t));
  TEST_ASSERT_EQUAL_STRING("/trk/draft.otk", p);
  TEST_ASSERT_EQUAL_STRING("/trk/draft.tmp", t);
  TEST_ASSERT_FALSE(draftPath(p, 5));
}

static void test_edit_helpers_bounds() {
  Song s;
  defaultSong(s);
  setNote(s, 0, 0, 3, TN_G, 99);
  TEST_ASSERT_EQUAL_UINT8(TN_G, s.patterns[0].synth[0][3].note);
  TEST_ASSERT_EQUAL_UINT8(OCT_MAX, s.patterns[0].synth[0][3].octave);
  setNote(s, 9, 0, 3, TN_C, 3);   // bad pattern
  setNote(s, 0, 5, 3, TN_C, 3);   // bad track
  setNote(s, 0, 0, 16, TN_C, 3);  // bad step
  setNote(s, 0, 0, 4, 20, 3);       // bad note
  TEST_ASSERT_EQUAL_UINT8(0, s.patterns[0].synth[0][4].note);
  toggleDrum(s, 0, 2, 1);
  TEST_ASSERT_TRUE(s.patterns[0].drums[2].snare);
  toggleDrum(s, 0, 2, 1);
  TEST_ASSERT_FALSE(s.patterns[0].drums[2].snare);
  toggleDrum(s, 0, 2, 9);  // bad lane: no change
  clearCell(s, 0, 0, 3, 4);
  TEST_ASSERT_EQUAL_UINT8(0, s.patterns[0].synth[0][3].note);
  TEST_ASSERT_EQUAL_UINT8(4, s.patterns[0].synth[0][3].octave);
}
static void test_demo_matches_upstream_shape() {
  Song s;
  defaultSong(s);
  loadDemo(s, 2);
  int kicks = 0, snares = 0, hats = 0, claps = 0, n0 = 0;
  for (int i = 0; i < 16; i++) {
    kicks += s.patterns[2].drums[i].kick;
    snares += s.patterns[2].drums[i].snare;
    hats += s.patterns[2].drums[i].hihat;
    claps += s.patterns[2].drums[i].clap;
    n0 += s.patterns[2].synth[0][i].note != 0;
  }
  TEST_ASSERT_EQUAL_INT(4, kicks);
  TEST_ASSERT_EQUAL_INT(2, snares);
  TEST_ASSERT_EQUAL_INT(4, hats);  // upstream sets 2,6,10,14 and then re-sets 6,10,14: 4 distinct
  TEST_ASSERT_EQUAL_INT(2, claps);
  TEST_ASSERT_EQUAL_INT(12, n0);
  TEST_ASSERT_EQUAL_UINT8(0, s.patterns[0].synth[0][0].note);  // other patterns untouched
}
static void test_result_texts_distinct() {
  for (int a = 0; a < 8; a++)
    for (int b = a + 1; b < 8; b++) TEST_ASSERT_TRUE(std::strcmp(loadResultText((LoadResult)a), loadResultText((LoadResult)b)) != 0);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_vector);
  RUN_TEST(test_layout_constants);
  RUN_TEST(test_roundtrip_demo);
  RUN_TEST(test_roundtrip_boundaries);
  RUN_TEST(test_serialize_clamps_garbage_so_output_validates);
  RUN_TEST(test_every_single_byte_corruption_rejected);
  RUN_TEST(test_truncation_at_every_length);
  RUN_TEST(test_oversize_and_garbage);
  RUN_TEST(test_version_mismatch);
  RUN_TEST(test_bad_length_field_and_crc);
  RUN_TEST(test_field_validation);
  RUN_TEST(test_slots_and_names);
  RUN_TEST(test_sequencer_8_steps_per_second_at_120);
  RUN_TEST(test_sequencer_first_tick_fires_step0_and_wraps);
  RUN_TEST(test_sequencer_long_run_is_exact_for_every_bpm);
  RUN_TEST(test_sequencer_bpm_change_and_restart);
  RUN_TEST(test_note_table);
  RUN_TEST(test_synth_voices_bounded_and_decay);
  RUN_TEST(test_slide_glides_instead_of_retriggering);
  RUN_TEST(test_drums_trigger_and_decay);
  RUN_TEST(test_engine_idle_is_silent);
  RUN_TEST(test_engine_plays_demo_and_stays_in_range);
  RUN_TEST(test_engine_chunk_size_independent);
  RUN_TEST(test_engine_mutes_stop_and_pattern_select);
  RUN_TEST(test_engine_step_timing_inside_buffers);
  RUN_TEST(test_engine_preview_note_plays_when_stopped);
  RUN_TEST(test_note_labels_and_transpose);
  RUN_TEST(test_starter_beats_are_valid_and_audible);
  RUN_TEST(test_drum_preview_and_draft_paths);
  RUN_TEST(test_edit_helpers_bounds);
  RUN_TEST(test_demo_matches_upstream_shape);
  RUN_TEST(test_result_texts_distinct);
  return UNITY_END();
}
