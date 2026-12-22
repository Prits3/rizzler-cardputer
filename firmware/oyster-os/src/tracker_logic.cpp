#include "tracker_logic.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace trk {

const char *const NOTE_NAMES[13] = {"---", "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
const char *const WAVE_NAMES[4] = {"SAW", "SQR", "TRI", "SIN"};

static const float BASE_FREQS[13] = {0.0f,  16.35f, 17.32f, 18.35f, 19.45f, 20.60f, 21.83f,
                                     23.12f, 24.50f, 25.96f, 27.50f, 29.14f, 30.87f};
static constexpr float TWO_PI_F = 6.283185307f;
static constexpr float INV_SR = 1.0f / (float)SAMPLE_RATE;

float noteToFreq(uint8_t note, uint8_t octave) {
  if (note == TN_EMPTY || note > 12 || octave > 10) return 0.0f;
  return BASE_FREQS[note] * (float)(1 << octave);
}

// ---- song edits --------------------------------------------------------------------------------------------------------
static bool okPat(int p) { return p >= 0 && p < NUM_PATTERNS; }
static bool okStep(int s) { return s >= 0 && s < NUM_STEPS; }

void clearCell(Song &s, int pat, int track, int step, uint8_t octave) {
  if (!okPat(pat) || !okStep(step)) return;
  if (track >= 0 && track < NUM_SYNTHS) s.patterns[pat].synth[track][step] = {TN_EMPTY, octave, false, false};
  else if (track == NUM_SYNTHS) s.patterns[pat].drums[step] = {false, false, false, false};
}

void setNote(Song &s, int pat, int track, int step, uint8_t note, uint8_t octave) {
  if (!okPat(pat) || !okStep(step) || track < 0 || track >= NUM_SYNTHS || note > 12) return;
  if (octave < OCT_MIN) octave = OCT_MIN;
  if (octave > OCT_MAX) octave = OCT_MAX;
  s.patterns[pat].synth[track][step] = {note, octave, false, false};
}

void toggleDrum(Song &s, int pat, int step, int lane) {
  if (!okPat(pat) || !okStep(step)) return;
  DrumCell &d = s.patterns[pat].drums[step];
  switch (lane) {
    case 0: d.kick = !d.kick; break;
    case 1: d.snare = !d.snare; break;
    case 2: d.hihat = !d.hihat; break;
    case 3: d.clap = !d.clap; break;
    default: break;
  }
}

void defaultSong(Song &s) {
  std::memset(&s, 0, sizeof s);
  for (auto &p : s.synth) p = {W_SAW, 0.4f, 0.3f, 0.5f, 0.99985f, 0.8f};  // upstream SynthVoice::init()
  s.synth[0] = {W_SAW, 0.3f, 0.4f, 0.6f, 0.99985f, 0.8f};                 // upstream setup() overrides
  s.synth[1] = {W_SQUARE, 0.45f, 0.3f, 0.5f, 0.9998f, 0.6f};
  s.synth[2] = {W_TRI, 0.5f, 0.3f, 0.5f, 0.9997f, 0.5f};
  s.bpm = 128;
  std::strcpy(s.name, "SONG");
}

void loadDemo(Song &s, int pi) {
  if (!okPat(pi)) return;
  std::memset(&s.patterns[pi], 0, sizeof(Pattern));
  Pattern &p = s.patterns[pi];
  s.synth[0].waveform = W_SAW;
  s.synth[0].cutoff = 0.15f;
  s.synth[0].reso = 0.7f;
  s.synth[0].envAmt = 0.7f;
  s.synth[0].ampDecRate = 0.9998f;
  p.synth[0][0] = {TN_C, 3, true, false};
  p.synth[0][1] = {TN_C, 3, false, false};
  p.synth[0][3] = {TN_C, 3, false, true};
  p.synth[0][4] = {TN_DS, 3, true, false};
  p.synth[0][6] = {TN_C, 3, false, false};
  p.synth[0][7] = {TN_G, 2, false, true};
  p.synth[0][8] = {TN_AS, 2, true, false};
  p.synth[0][10] = {TN_C, 3, false, false};
  p.synth[0][12] = {TN_DS, 3, false, true};
  p.synth[0][13] = {TN_F, 3, true, false};
  p.synth[0][14] = {TN_DS, 3, false, true};
  p.synth[0][15] = {TN_C, 3, false, false};

  s.synth[1].waveform = W_SQUARE;
  s.synth[1].cutoff = 0.35f;
  s.synth[1].reso = 0.2f;
  s.synth[1].envAmt = 0.3f;
  s.synth[1].ampDecRate = 0.9996f;
  s.synth[1].volume = 0.45f;
  p.synth[1][0] = {TN_G, 4, false, false};
  p.synth[1][4] = {TN_AS, 4, false, false};
  p.synth[1][8] = {TN_G, 4, true, false};
  p.synth[1][12] = {TN_F, 4, false, false};

  s.synth[2].waveform = W_TRI;
  s.synth[2].cutoff = 0.5f;
  s.synth[2].reso = 0.15f;
  s.synth[2].envAmt = 0.4f;
  s.synth[2].ampDecRate = 0.9993f;
  s.synth[2].volume = 0.35f;
  p.synth[2][0] = {TN_C, 5, false, false};
  p.synth[2][2] = {TN_DS, 5, false, false};
  p.synth[2][4] = {TN_G, 5, false, false};
  p.synth[2][6] = {TN_AS, 5, false, true};
  p.synth[2][7] = {TN_G, 5, false, false};
  p.synth[2][8] = {TN_F, 5, false, false};
  p.synth[2][10] = {TN_DS, 5, false, false};
  p.synth[2][12] = {TN_C, 5, false, true};
  p.synth[2][13] = {TN_DS, 5, false, false};

  for (int i = 0; i < 16; i += 4) p.drums[i].kick = true;
  p.drums[4].snare = true;
  p.drums[12].snare = true;
  for (int i = 2; i < 16; i += 4) p.drums[i].hihat = true;
  p.drums[6].hihat = true;
  p.drums[10].hihat = true;
  p.drums[14].hihat = true;
  p.drums[4].clap = true;
  p.drums[12].clap = true;
}

// ---- friendly helpers + starter beats (new for the beginner interface) -----------------------------------------------------------
void noteLabel(uint8_t note, uint8_t octave, char *out6) {
  if (note == TN_EMPTY || note > TN_B) {
    std::strcpy(out6, "---");
    return;
  }
  int n = 0;
  out6[n++] = NOTE_NAMES[note][0];
  if (NOTE_NAMES[note][1] == '#') out6[n++] = '#';
  out6[n++] = (char)('0' + (octave % 10));
  out6[n] = 0;
}

bool transposeCell(SynthCell &c, int semis) {
  if (c.note == TN_EMPTY || c.note > TN_B) return false;
  int idx = (int)c.octave * 12 + (c.note - 1) + semis;
  if (idx < OCT_MIN * 12 || idx > OCT_MAX * 12 + 11) return false;
  c.octave = (uint8_t)(idx / 12);
  c.note = (uint8_t)(idx % 12 + 1);
  return true;
}

bool cellOn(const Pattern &p, int row, int step) {
  if (step < 0 || step >= NUM_STEPS || row < 0 || row >= NUM_ROWS) return false;
  if (row >= NUM_DRUMS) return p.synth[row - NUM_DRUMS][step].note != TN_EMPTY;
  const DrumCell &d = p.drums[step];
  return row == 0 ? d.kick : row == 1 ? d.snare : row == 2 ? d.hihat : d.clap;
}

static const char *const STARTER_NAME[NUM_STARTERS] = {"Empty", "House", "Hip-hop", "Funk", "Acid"};
static const char *const STARTER_BLURB[NUM_STARTERS] = {"A blank grid. Build your own.", "Steady kick, off-beat hats. 124 BPM", "Slow and heavy. 90 BPM", "Bouncy bass and snare. 108 BPM", "Squelchy bass line. 128 BPM"};
const char *starterName(int i) { return STARTER_NAME[i < 0 || i >= NUM_STARTERS ? 0 : i]; }
const char *starterBlurb(int i) { return STARTER_BLURB[i < 0 || i >= NUM_STARTERS ? 0 : i]; }

// A drum lane written as 16 characters: 'x' = hit, anything else = silent.
static void lane(Pattern &p, int which, const char *pat) {
  for (int i = 0; i < NUM_STEPS && pat[i]; i++) {
    if (pat[i] != 'x') continue;
    DrumCell &d = p.drums[i];
    (which == 0 ? d.kick : which == 1 ? d.snare : which == 2 ? d.hihat : d.clap) = true;
  }
}
static void note(Pattern &p, int synth, int step, uint8_t n, uint8_t oct, bool accent = false, bool slide = false) { p.synth[synth][step] = {n, oct, accent, slide}; }
static void patch(Song &s, int i, uint8_t wave, float cut, float res, float env, float dec, float vol) { s.synth[i] = {wave, cut, res, env, dec, vol}; }

void loadStarter(Song &s, int i) {
  if (i < 0 || i >= NUM_STARTERS) i = 0;
  defaultSong(s);
  Pattern &p = s.patterns[0];
  patch(s, 0, W_SAW, 0.25f, 0.35f, 0.55f, 0.9997f, 0.85f);     // Bass
  patch(s, 1, W_SQUARE, 0.45f, 0.25f, 0.40f, 0.9996f, 0.45f);  // Lead
  patch(s, 2, W_TRI, 0.55f, 0.15f, 0.30f, 0.9993f, 0.30f);     // Bell
  s.bpm = 120;
  switch (i) {
    case 1:  // House: four on the floor, off-beat hats, clap on 2 and 4, bass on the off-beats
      s.bpm = 124;
      lane(p, 0, "x...x...x...x...");
      lane(p, 3, "....x.......x...");
      lane(p, 2, "..x...x...x...x.");
      note(p, 0, 2, TN_C, 2);  note(p, 0, 6, TN_C, 2);  note(p, 0, 10, TN_DS, 2);  note(p, 0, 14, TN_F, 2);
      note(p, 1, 3, TN_G, 4, true);  note(p, 1, 6, TN_AS, 4);  note(p, 1, 11, TN_G, 4);  note(p, 1, 14, TN_F, 4);
      note(p, 2, 0, TN_C, 5);  note(p, 2, 8, TN_DS, 5);  note(p, 2, 12, TN_G, 5);
      break;
    case 2:  // Hip-hop: slow, kick and snare with space between, steady hats
      s.bpm = 90;
      patch(s, 1, W_SINE, 0.6f, 0.1f, 0.3f, 0.9997f, 0.5f);
      lane(p, 0, "x.....x...x.....");
      lane(p, 1, "....x.......x...");
      lane(p, 2, "x.x.x.x.x.x.x.x.");
      note(p, 0, 0, TN_C, 2, true);  note(p, 0, 6, TN_C, 2);  note(p, 0, 10, TN_DS, 2);  note(p, 0, 12, TN_F, 2);
      note(p, 1, 8, TN_G, 4);  note(p, 1, 11, TN_AS, 4);  note(p, 1, 14, TN_G, 4);
      note(p, 2, 0, TN_C, 5);
      break;
    case 3:  // Funk: syncopated kick, bouncy bass, accents
      s.bpm = 108;
      lane(p, 0, "x..x......x.x...");
      lane(p, 1, "....x.......x...");
      lane(p, 2, "x.x.x.x.x.x.x.x.");
      note(p, 0, 0, TN_C, 2, true);  note(p, 0, 3, TN_C, 2);  note(p, 0, 6, TN_DS, 2);  note(p, 0, 8, TN_C, 2, true);
      note(p, 0, 10, TN_F, 2);  note(p, 0, 11, TN_DS, 2);  note(p, 0, 14, TN_G, 2);
      note(p, 1, 4, TN_G, 4, true);  note(p, 1, 7, TN_AS, 4);  note(p, 1, 12, TN_G, 4);  note(p, 1, 15, TN_C, 5);
      break;
    case 4:  // Acid: the upstream demo line, with its drums
      loadDemo(s, 0);
      s.bpm = 128;
      break;
    default:  // Empty
      break;
  }
  std::strncpy(s.name, STARTER_NAME[i], NAME_LEN);
  s.name[NAME_LEN] = 0;
}

// ---- voices (ported from upstream) -------------------------------------------------------------------------------------
void SynthVoice::noteOn(float newFreq, bool acc, bool slide) {
  targetFreq = newFreq;
  accent = acc;
  if (slide && active) {
    slideActive = true;
    filtEnv = 1.0f;
    if (ampEnv < 0.6f) ampEnv = 0.6f;
  } else {
    freq = newFreq;
    slideActive = false;
    ampEnv = 1.0f;
    filtEnv = 1.0f;
    fltLP = 0;
    fltBP = 0;
  }
  active = true;
}

float SynthVoice::render(const SynthParams &p) {
  if (!active) return 0.0f;
  if (slideActive) freq += (targetFreq - freq) * 0.005f;
  else freq = targetFreq;

  phase += freq * INV_SR;
  if (phase >= 1.0f) phase -= 1.0f;

  float osc;
  switch (p.waveform) {
    case W_SAW: osc = 2.0f * phase - 1.0f; break;
    case W_SQUARE: osc = (phase < 0.5f) ? 0.7f : -0.7f; break;
    case W_TRI: osc = (phase < 0.5f) ? (4.0f * phase - 1.0f) : (3.0f - 4.0f * phase); break;
    case W_SINE: osc = sinf(phase * TWO_PI_F); break;
    default: osc = 0.0f; break;
  }

  ampEnv *= p.ampDecRate;
  filtEnv *= 0.9996f;  // upstream filtDecRate is fixed
  if (ampEnv < 0.002f) {
    ampEnv = 0;
    active = false;
    return 0.0f;
  }

  float cutMod = p.cutoff + p.envAmt * filtEnv;
  if (accent) cutMod += 0.12f;
  if (cutMod > 0.8f) cutMod = 0.8f;
  if (cutMod < 0.05f) cutMod = 0.05f;
  float fc = cutMod * 0.45f;
  float f = 2.0f * sinf(3.14159f * fc);
  if (f > 0.85f) f = 0.85f;
  float q = 1.0f - p.reso * 0.85f;
  if (q < 0.1f) q = 0.1f;

  fltLP += f * fltBP;
  fltBP += f * (osc - fltLP - q * fltBP);
  if (fltLP > 3.0f) fltLP = 3.0f;
  else if (fltLP < -3.0f) fltLP = -3.0f;
  if (fltBP > 3.0f) fltBP = 3.0f;
  else if (fltBP < -3.0f) fltBP = -3.0f;

  float out = fltLP * ampEnv * p.volume;
  if (accent) out *= 1.25f;
  return out;
}

void DrumVoice::trigger(DrumType type, uint32_t seed) {
  phase = 0;
  ampEnv = 1.0f;
  active = true;
  noiseSeed = seed * 7u + (uint32_t)type * 13u;
  switch (type) {
    case D_KICK: freq = 50.0f; pitchEnv = 180.0f; decayMul = 0.9996f; pitchDecMul = 0.998f; noiseAmt = 0.05f; toneMix = 1.0f; break;
    case D_SNARE: freq = 170.0f; pitchEnv = 50.0f; decayMul = 0.9992f; pitchDecMul = 0.996f; noiseAmt = 0.7f; toneMix = 0.4f; break;
    case D_HIHAT: freq = 800.0f; pitchEnv = 0.0f; decayMul = 0.9985f; pitchDecMul = 1.0f; noiseAmt = 1.0f; toneMix = 0.0f; break;
    case D_CLAP: freq = 1000.0f; pitchEnv = 0.0f; decayMul = 0.9988f; pitchDecMul = 1.0f; noiseAmt = 0.85f; toneMix = 0.15f; break;
  }
}

float DrumVoice::render() {
  if (!active) return 0.0f;
  float currentFreq = freq + pitchEnv;
  pitchEnv *= pitchDecMul;
  float tone = sinf(phase * TWO_PI_F) * toneMix;
  phase += currentFreq * INV_SR;
  if (phase >= 1.0f) phase -= 1.0f;
  noiseSeed = noiseSeed * 1664525u + 1013904223u;
  float n = (((float)(noiseSeed >> 16) / 32768.0f) - 1.0f) * noiseAmt;
  float out = (tone + n) * ampEnv;
  ampEnv *= decayMul;
  if (ampEnv < 0.002f) {
    ampEnv = 0;
    active = false;
  }
  return out;
}

// ---- engine --------------------------------------------------------------------------------------------------------------
void Engine::init() {
  defaultSong(song);
  for (auto &v : synths) v.reset();
  for (auto &d : drums) d.reset();
  seq.reset();
  playing = false;
  wasPlaying = false;
  curPattern = 0;
  lastStep = 0xFF;
  preview = 0;
  scopeHead = 0;
  std::memset(scope, 0, sizeof scope);
  drumCounter = 0;
  sampleCount = 0;
}

void Engine::triggerStep(uint8_t step) {
  const Pattern &pt = song.patterns[curPattern.load() % NUM_PATTERNS];
  for (int s = 0; s < NUM_SYNTHS; s++) {
    const SynthCell &c = pt.synth[s][step];
    if (c.note != TN_EMPTY) {
      float f = noteToFreq(c.note, c.octave);
      if (f > 10.0f) {
        uint8_t prev = (step == 0) ? NUM_STEPS - 1 : step - 1;
        bool doSlide = pt.synth[s][prev].slide && synths[s].active;
        synths[s].noteOn(f, c.accent, doSlide);
      }
    }
  }
  const DrumCell &dc = pt.drums[step];
  if (dc.kick) drums[D_KICK].trigger(D_KICK, ++drumCounter);
  if (dc.snare) drums[D_SNARE].trigger(D_SNARE, ++drumCounter);
  if (dc.hihat) drums[D_HIHAT].trigger(D_HIHAT, ++drumCounter);
  if (dc.clap) drums[D_CLAP].trigger(D_CLAP, ++drumCounter);
  lastStep = step;
}

void Engine::render(int16_t *out, size_t n) {
  bool pl = playing.load();
  if (pl && !wasPlaying) seq.reset();
  wasPlaying = pl;

  uint32_t pv = preview.exchange(0);
  if (pv & 0x80000000u) {
    int t = (int)((pv >> 16) & 0xFF);
    if (t < NUM_SYNTHS) {
      float f = noteToFreq((uint8_t)((pv >> 8) & 0xFF), (uint8_t)(pv & 0xFF));
      if (f > 10.0f) synths[t].noteOn(f, false, false);
    } else if (t - NUM_SYNTHS < NUM_DRUMS) {
      int lane = t - NUM_SYNTHS;
      drums[lane].trigger((DrumType)lane, ++drumCounter);
    }
  }

  uint16_t bpm = song.bpm;
  if (bpm < BPM_MIN) bpm = BPM_MIN;
  if (bpm > BPM_MAX) bpm = BPM_MAX;

  for (size_t i = 0; i < n; i++) {
    uint8_t st;
    if (pl && seq.tick(bpm, st)) triggerStep(st);

    float mix = 0.0f;
    for (int s = 0; s < NUM_SYNTHS; s++)
      if (!song.synthMute[s]) mix += synths[s].render(song.synth[s]);  // muted voices are frozen, as upstream
    if (!song.drumMute)
      for (int d = 0; d < NUM_DRUMS; d++) mix += drums[d].render() * 0.6f;
    if (mix > 1.0f) mix = 1.0f;
    else if (mix < -1.0f) mix = -1.0f;
    out[i] = (int16_t)(mix * 12000.0f);

    if ((sampleCount++ & 7) == 0) {
      uint16_t h = scopeHead.load(std::memory_order_relaxed);
      scope[h % SCOPE_LEN] = mix;
      scopeHead.store((uint16_t)(h + 1), std::memory_order_release);
    }
  }
}

// ---- file format -----------------------------------------------------------------------------------------------------------
uint32_t crc32(const uint8_t *d, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    c ^= d[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

const char *loadResultText(LoadResult r) {
  switch (r) {
    case LoadResult::Ok: return "ok";
    case LoadResult::TooShort: return "file truncated";
    case LoadResult::TooLong: return "file too large";
    case LoadResult::BadMagic: return "not a tracker file";
    case LoadResult::BadVersion: return "unsupported version";
    case LoadResult::BadLength: return "bad length field";
    case LoadResult::BadCrc: return "checksum mismatch";
    case LoadResult::BadField: return "invalid value";
  }
  return "?";
}

static constexpr uint32_t DEC_LO = 99900000u, DEC_HI = 99999000u;

static void put16(uint8_t *&p, uint16_t v) {
  *p++ = (uint8_t)v;
  *p++ = (uint8_t)(v >> 8);
}
static void put32(uint8_t *&p, uint32_t v) {
  for (int i = 0; i < 4; i++) *p++ = (uint8_t)(v >> (8 * i));
}
static uint16_t get16(const uint8_t *&p) {
  uint16_t v = (uint16_t)(p[0] | (p[1] << 8));
  p += 2;
  return v;
}
static uint32_t get32(const uint8_t *&p) {
  uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
  p += 4;
  return v;
}
static uint16_t toPermille(float x) {
  if (!(x >= 0.0f)) return 0;  // also catches NaN
  if (x > 1.0f) return 1000;
  return (uint16_t)(x * 1000.0f + 0.5f);
}
static uint32_t toDec(float x) {
  double d = (double)x * 1e8 + 0.5;
  if (!(d >= (double)DEC_LO)) return DEC_LO;
  if (d > (double)DEC_HI) return DEC_HI;
  return (uint32_t)d;
}

size_t serialize(const Song &s, uint8_t *out, size_t cap) {
  if (cap < FILE_LEN) return 0;
  uint8_t *p = out;
  std::memcpy(p, "OTRK", 4);
  p += 4;
  *p++ = FILE_VERSION;
  *p++ = 0;
  put16(p, (uint16_t)PAYLOAD_LEN);
  uint16_t bpm = s.bpm < BPM_MIN ? BPM_MIN : (s.bpm > BPM_MAX ? BPM_MAX : s.bpm);
  put16(p, bpm);
  uint8_t fl = 0;
  for (int i = 0; i < NUM_SYNTHS; i++)
    if (s.synthMute[i]) fl |= (uint8_t)(1u << i);
  if (s.drumMute) fl |= 8;
  *p++ = fl;
  char nm[NAME_LEN + 1];
  sanitizeName(s.name, nm);
  for (int i = 0; i < NAME_LEN; i++) *p++ = (uint8_t)nm[i];  // sanitizeName NUL-pads
  for (int i = 0; i < NUM_SYNTHS; i++) {
    const SynthParams &q = s.synth[i];
    *p++ = q.waveform < W_COUNT ? q.waveform : (uint8_t)W_SAW;
    put16(p, toPermille(q.cutoff));
    put16(p, toPermille(q.reso));
    put16(p, toPermille(q.envAmt));
    put16(p, toPermille(q.volume));
    put32(p, toDec(q.ampDecRate));
  }
  for (int pi = 0; pi < NUM_PATTERNS; pi++) {
    for (int t = 0; t < NUM_SYNTHS; t++)
      for (int st = 0; st < NUM_STEPS; st++) {
        const SynthCell &c = s.patterns[pi].synth[t][st];
        uint8_t note = c.note > 12 ? 0 : c.note;
        uint8_t oct = c.octave > OCT_MAX ? OCT_MAX : c.octave;
        if (note && oct < OCT_MIN) oct = OCT_MIN;
        *p++ = note;
        *p++ = oct;
        *p++ = (uint8_t)((c.accent ? 1 : 0) | (c.slide ? 2 : 0));
      }
    for (int st = 0; st < NUM_STEPS; st++) {
      const DrumCell &d = s.patterns[pi].drums[st];
      *p++ = (uint8_t)((d.kick ? 1 : 0) | (d.snare ? 2 : 0) | (d.hihat ? 4 : 0) | (d.clap ? 8 : 0));
    }
  }
  put32(p, crc32(out, (size_t)(p - out)));
  return (size_t)(p - out);
}

LoadResult deserialize(const uint8_t *in, size_t n, Song &out) {
  if (!in || n < HEADER_LEN) return LoadResult::TooShort;
  if (std::memcmp(in, "OTRK", 4) != 0) return LoadResult::BadMagic;
  if (in[4] != FILE_VERSION) return LoadResult::BadVersion;
  const uint8_t *h = in + 6;
  if (get16(h) != PAYLOAD_LEN) return LoadResult::BadLength;
  if (n < FILE_LEN) return LoadResult::TooShort;
  if (n > FILE_LEN) return LoadResult::TooLong;
  const uint8_t *tail = in + FILE_LEN - 4;
  if (get32(tail) != crc32(in, FILE_LEN - 4)) return LoadResult::BadCrc;
  if (in[5] != 0) return LoadResult::BadField;

  Song t;  // everything is decoded into a temporary; `out` is only assigned on full success
  std::memset(&t, 0, sizeof t);
  const uint8_t *p = in + HEADER_LEN;
  t.bpm = get16(p);
  if (t.bpm < BPM_MIN || t.bpm > BPM_MAX) return LoadResult::BadField;
  uint8_t fl = *p++;
  if (fl & ~0x0Fu) return LoadResult::BadField;
  for (int i = 0; i < NUM_SYNTHS; i++) t.synthMute[i] = (fl >> i) & 1;
  t.drumMute = (fl >> 3) & 1;
  bool ended = false;
  for (int i = 0; i < NAME_LEN; i++) {
    uint8_t c = *p++;
    if (c == 0) ended = true;
    else if (ended || c < 0x20 || c > 0x7E) return LoadResult::BadField;
    else t.name[i] = (char)c;
  }
  for (int i = 0; i < NUM_SYNTHS; i++) {
    SynthParams &q = t.synth[i];
    q.waveform = *p++;
    if (q.waveform >= W_COUNT) return LoadResult::BadField;
    uint16_t v[4];
    for (auto &x : v) {
      x = get16(p);
      if (x > 1000) return LoadResult::BadField;
    }
    q.cutoff = v[0] / 1000.0f;
    q.reso = v[1] / 1000.0f;
    q.envAmt = v[2] / 1000.0f;
    q.volume = v[3] / 1000.0f;
    uint32_t dec = get32(p);
    if (dec < DEC_LO || dec > DEC_HI) return LoadResult::BadField;
    q.ampDecRate = (float)((double)dec / 1e8);
  }
  for (int pi = 0; pi < NUM_PATTERNS; pi++) {
    for (int tr = 0; tr < NUM_SYNTHS; tr++)
      for (int st = 0; st < NUM_STEPS; st++) {
        SynthCell &c = t.patterns[pi].synth[tr][st];
        c.note = *p++;
        c.octave = *p++;
        uint8_t b = *p++;
        if (c.note > 12 || c.octave > OCT_MAX || (c.note && c.octave < OCT_MIN) || (b & ~3u)) return LoadResult::BadField;
        c.accent = b & 1;
        c.slide = (b >> 1) & 1;
      }
    for (int st = 0; st < NUM_STEPS; st++) {
      uint8_t b = *p++;
      if (b & ~0x0Fu) return LoadResult::BadField;
      t.patterns[pi].drums[st] = {(bool)(b & 1), (bool)(b & 2), (bool)(b & 4), (bool)(b & 8)};
    }
  }
  out = t;
  return LoadResult::Ok;
}

// ---- slots / names -----------------------------------------------------------------------------------------------------------
bool slotPath(int slot, char *buf, size_t cap) {
  if (slot < 0 || slot >= NUM_SLOTS) return false;
  int n = std::snprintf(buf, cap, "/trk/slot%d.otk", slot);
  return n > 0 && (size_t)n < cap;
}
bool slotTmpPath(int slot, char *buf, size_t cap) {
  if (slot < 0 || slot >= NUM_SLOTS) return false;
  int n = std::snprintf(buf, cap, "/trk/slot%d.tmp", slot);
  return n > 0 && (size_t)n < cap;
}
bool draftPath(char *buf, size_t cap) {
  int n = std::snprintf(buf, cap, "/trk/draft.otk");
  return n > 0 && (size_t)n < cap;
}
bool draftTmpPath(char *buf, size_t cap) {
  int n = std::snprintf(buf, cap, "/trk/draft.tmp");
  return n > 0 && (size_t)n < cap;
}
void defaultName(int slot, char *out13) {
  std::snprintf(out13, NAME_LEN + 1, "SONG %d", slot + 1);
}
void sanitizeName(const char *in, char *out13) {
  std::memset(out13, 0, NAME_LEN + 1);
  int n = 0;
  for (; in && in[n] && n < NAME_LEN; n++) {
    unsigned char c = (unsigned char)in[n];
    out13[n] = (c >= 0x20 && c <= 0x7E) ? (char)c : '?';
  }
  while (n > 0 && out13[n - 1] == ' ') out13[--n] = 0;
}

}  // namespace trk
