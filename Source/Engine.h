// OmniForge sound engine. Plain C++, no framework, so it can be tested on its own.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace of {

// id, label, min, max, default, step (0 = continuous)
#define OF_PARAMS(X) \
 X(mode,"Engine",0,4,0,1) X(wave1,"Wave 1",0,6,0,1) X(wave2,"Wave 2",0,6,0,1) X(mix,"Osc Mix",0,1,0,0) \
 X(semi2,"Osc2 Pitch",-24,36,0,1) X(detune,"Detune",0,60,8,0) X(unison,"Unison",1,7,1,1) X(spread,"Width",0,1,0.5,0) \
 X(sub,"Sub",0,1,0,0) X(noise,"Noise",0,1,0,0) X(fm,"FM Amount",0,8,0,0) X(ratio,"FM Ratio",0.5,14,1,0) X(fmd,"FM Decay",0.01,8,1,0) \
 X(cut,"Cutoff",30,18000,12000,0) X(res,"Resonance",0,0.95,0.1,0) X(env,"Env Amount",-6,8,0,0) \
 X(fa,"F Attack",0.001,5,0.005,0) X(fd,"F Decay",0.005,8,0.4,0) X(fs,"F Sustain",0,1,0.3,0) X(fr,"F Release",0.005,8,0.3,0) \
 X(a,"Attack",0.001,5,0.003,0) X(d,"Decay",0.005,12,0.5,0) X(s,"Sustain",0,1,0.8,0) X(r,"Release",0.005,8,0.2,0) \
 X(pe,"Pitch Env",-48,48,0,0) X(pd,"Pitch Decay",0.005,1,0.05,0) X(glide,"Glide",0,0.5,0,0) X(mono,"Mono",0,1,0,1) \
 X(lfor,"LFO Rate",0.05,20,5,0) X(lfop,"Vibrato",0,1,0,0) X(lfoc,"LFO Filter",0,4,0,0) \
 X(drive,"Drive",0,1,0,0) X(chorus,"Chorus",0,1,0,0) X(dmix,"Delay",0,1,0,0) X(dtime,"Delay Time",0.05,1,0.375,0) \
 X(rev,"Reverb",0,1,0.1,0) X(size,"Room Size",0,1,0.5,0) X(gain,"Volume",0,1,0.7,0) \
 X(layer,"Synth Layer",0,1,0,0) X(lat,"Layer Attack",0.001,5,0.3,0) X(lcut,"Layer Tone",100,12000,2500,0) X(loct,"Layer Octave",-2,2,0,1)

enum Param {
#define X(id,...) p_##id,
  OF_PARAMS(X)
#undef X
  numParams };

struct ParamInfo { const char* id; const char* label; float lo, hi, def, step; };
inline const ParamInfo& info(int i) {
  static const ParamInfo t[] = {
#define X(id,label,lo,hi,def,step) {#id,label,(float)lo,(float)hi,(float)def,(float)step},
    OF_PARAMS(X)
#undef X
  };
  return t[i];
}
using Values = std::array<float, numParams>;
inline Values defaults() { Values v; for (int i = 0; i < numParams; ++i) v[i] = info(i).def; return v; }

struct Sample { std::vector<float> data; double rate = 44100; };

// One recording. `data` is interleaved stereo.
struct Zone {
  std::vector<int16_t> data; double rate = 44100;
  int frames = 0, root = 60, key = 60, lo = 0, hi = 127, layer = 0, layers = 1, loopStart = 0, loopEnd = 0;
};
struct Instrument {
  std::vector<Zone> zones; float gain = 1; bool drums = false;

  // Crossfades a loop into a held note so it can sustain for as long as the key is down.
  static void makeLoop(Zone& z) {
    const int n = z.frames, rate = (int)z.rate;
    if (n < rate * 3 / 2) return;
    const int win = rate / 10;
    std::vector<float> level;
    for (int a = 0; a + win <= n; a += win) { double e = 0; for (int i = a; i < a + win; ++i) e += (double)z.data[2*i] * z.data[2*i]; level.push_back((float)std::sqrt(e / win)); }
    auto sorted = level; std::sort(sorted.begin(), sorted.end());
    const float typical = sorted[sorted.size() * 3 / 4];
    int last = (int)level.size() - 1; while (last > 0 && level[(size_t)last] < typical * 0.7f) --last; // skip the release tail
    const int end = std::min((last + 1) * win, n * 85 / 100), start = std::min(n * 30 / 100, end / 2);
    const int fade = std::min({ rate * 6 / 10, (end - start) / 2, start });
    if (fade < rate / 20) return;
    for (int i = 0; i < fade; ++i) {
      const float t = (float)i / fade, out = std::cos(t * 1.5707963f), in = std::sin(t * 1.5707963f);
      for (int c = 0; c < 2; ++c) {
        int16_t& d = z.data[(size_t)(2 * (end - fade + i) + c)];
        const float m = d * out + z.data[(size_t)(2 * (start - fade + i) + c)] * in;
        d = (int16_t)std::max(-32767.f, std::min(32767.f, m));
      }
    }
    z.loopStart = start; z.loopEnd = end;
  }
  // Spreads the recorded notes across the keyboard.
  void mapKeys() {
    std::vector<int> roots; for (auto& z : zones) roots.push_back(z.root);
    std::sort(roots.begin(), roots.end()); roots.erase(std::unique(roots.begin(), roots.end()), roots.end());
    for (auto& z : zones) {
      if (drums) { z.lo = z.hi = z.key; continue; }
      const auto at = (size_t)(std::lower_bound(roots.begin(), roots.end(), z.root) - roots.begin());
      z.lo = at == 0 ? std::max(0, z.root - 7) : (roots[at - 1] + z.root) / 2 + 1;
      z.hi = at + 1 == roots.size() ? std::min(127, z.root + 7) : (z.root + roots[at + 1]) / 2;
    }
  }
};

constexpr float twoPi = 6.283185307f;

struct Env {
  float level = 0; int stage = 0; // 0 idle, 1 attack, 2 decay/sustain, 3 release
  void on() { stage = 1; }
  void off() { if (stage) stage = 3; }
  float tick(float a, float d, float s, float r, float sr) {
    if (stage == 1) { level += 1.f / (a * sr); if (level >= 1) { level = 1; stage = 2; } }
    else if (stage == 2) { level += (s - level) * std::min(1.f, 4.6f / (d * sr)); if (s <= 0 && level < 1e-4f) { level = 0; stage = 0; } }
    else if (stage == 3) { level -= level * std::min(1.f, 4.6f / (r * sr)); if (level < 1e-4f) { level = 0; stage = 0; } }
    return level;
  }
};

struct SVF {
  float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
  void set(float hz, float res, float sr) {
    float g = std::tan(3.14159265f * std::min(hz, sr * 0.45f) / sr);
    k = 2.f - 1.95f * res; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
  }
  // type: 0 low, 1 band, 2 high
  float run(float x, int type = 0) {
    float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
    return type == 0 ? v2 : type == 1 ? v1 : x - k * v1 - v2;
  }
};

inline float blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1; }
  if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
  return 0;
}

struct Voice {
  bool active = false, held = false, sustained = false;
  int note = 60; float vel = 1, pitch = 60, target = 60; uint64_t age = 0;
  double time = 0, samplePos = 0;
  Env amp, filt, syn;
  SVF fl, fr, drumF, synF;
  const Zone* zone = nullptr;
  std::array<float, 7> ph1{}, ph2{};
  float subPh = 0, modPh = 0, drumPh = 0;
  std::vector<float> ks; int ksLen = 2, ksPos = 0; float ksFrac = 0;
  uint32_t rng = 22222;
  float white() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(int32_t)rng / 2147483648.f; }

  float osc(int wave, float& ph, float inc, float fmIn) {
    ph += inc; if (ph >= 1) ph -= std::floor(ph);
    float p = ph + fmIn; p -= std::floor(p);
    float dt = std::min(inc, 0.5f);
    switch (wave) {
      case 0: return 2 * p - 1 - blep(p, dt);
      case 1: { float q = p + 0.5f; q -= std::floor(q); return (p < 0.5f ? 1.f : -1.f) + blep(p, dt) - blep(q, dt); }
      case 2: return 4 * std::fabs(p - 0.5f) - 1;
      case 3: return std::sin(twoPi * p);
      case 5: { float q = p + 0.75f; q -= std::floor(q); return (p < 0.25f ? 1.f : -1.f) + blep(p, dt) - blep(q, dt); } // 25% pulse
      case 6: { float o = 0; const float h[] = { 1.f, .2f, .55f, .1f, .35f, .25f }; // digital additive wave
                for (int k = 0; k < 6; ++k) if (inc * (k * 2 + 1) < 0.45f) o += h[k] * std::sin(twoPi * p * (k * 2 + 1));
                return o * 0.7f; }
      default: return white();
    }
  }
};

class Synth {
public:
  static constexpr int maxVoices = 48;
  Values v = defaults();
  std::shared_ptr<const Sample> sample;
  std::shared_ptr<const Instrument> inst;
  float bend = 0, wheel = 0;

  void prepare(double rate) {
    sr = (float)rate;
    for (auto& x : voices) { x = Voice(); x.ks.assign((size_t)(sr / 20) + 4, 0.f); }
    uint32_t seed = 1234; for (auto& x : voices) x.rng = seed += 7919;
    dl.assign((size_t)(sr * 1.5f), 0.f); dr = dl; cl.assign((size_t)(sr * 0.05f), 0.f); cr = cl;
    dpos = cpos = 0; lfo = 0; lastPitch = -1; pedal = false;
  }

  void noteOn(int note, float vel) {
    Voice* x = nullptr;
    const bool drumming = (int)v[p_mode] == 4 && inst && inst->drums;
    const bool mono = v[p_mono] > 0.5f && (int)v[p_mode] != 2 && !drumming;
    if (mono) x = &voices[0];
    else {
      for (auto& c : voices) if (!c.active) { x = &c; break; }
      if (!x) x = &*std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b) { return a.age < b.age; });
    }
    const bool legato = mono && x->active && x->held;
    x->note = note; x->vel = vel; x->target = (float)note; x->age = ++counter;
    x->pitch = (v[p_glide] > 0 && lastPitch >= 0) ? lastPitch : (float)note;
    lastPitch = (float)note;
    x->held = true; x->sustained = false;
    if (legato && (int)v[p_mode] == 0) return;
    x->active = true; x->time = 0; x->samplePos = 0;
    x->amp = {}; x->filt = {}; x->amp.on(); x->filt.on(); x->syn = {}; x->syn.on(); x->synF = {};
    x->zone = (int)v[p_mode] == 4 ? pick(note, vel) : nullptr;
    if (drumming && (note == 42 || note == 44)) for (auto& c : voices) if (&c != x && c.note == 46) c.active = false; // hi-hat choke
    x->fl = {}; x->fr = {}; x->drumF = {}; x->drumPh = x->modPh = x->subPh = 0;
    for (int i = 0; i < 7; ++i) { x->ph1[i] = i ? 0.5f * (x->white() + 1) : 0; x->ph2[i] = i ? 0.5f * (x->white() + 1) : 0; }
    if ((int)v[p_mode] == 1) { // plucked string: fill the loop with filtered noise
      float period = sr / hz((float)note) - 0.5f;
      x->ksLen = std::max(2, std::min((int)period, (int)x->ks.size() - 1));
      x->ksFrac = std::max(0.f, std::min(period - x->ksLen, 1.f));
      float bright = std::min(1.f, v[p_cut] / 9000.f * (0.4f + 0.6f * vel)), lp = 0;
      for (int i = 0; i <= x->ksLen; ++i) { lp += bright * (x->white() - lp); x->ks[i] = lp; }
      x->ksPos = 0;
    }
  }

  void noteOff(int note) {
    for (auto& x : voices) if (x.active && x.held && x.note == note) {
      x.held = false;
      if (pedal) x.sustained = true; else release(x);
    }
  }
  void sustain(bool down) {
    pedal = down;
    if (!down) for (auto& x : voices) if (x.sustained) { x.sustained = false; release(x); }
  }
  void allOff() { for (auto& x : voices) { x.active = false; x.amp = {}; } pedal = false; }

  // Writes (does not add) a stereo block.
  void render(float* L, float* R, int n) {
    std::fill(L, L + n, 0.f); std::fill(R, R + n, 0.f);
    const int mode = (int)v[p_mode];
    for (int start = 0; start < n; start += 32) {
      const int len = std::min(32, n - start);
      lfo += v[p_lfor] * len / sr; lfo -= std::floor(lfo);
      const float l = std::sin(twoPi * lfo);
      for (auto& x : voices) if (x.active) {
        if (mode == 2) drum(x, L + start, R + start, len);
        else if (mode == 4) real(x, L + start, R + start, len, l);
        else tonal(x, L + start, R + start, len, mode, l);
      }
    }
    effects(L, R, n);
  }

private:
  float sr = 44100, lfo = 0, lastPitch = -1; bool pedal = false; uint64_t counter = 0;
  std::array<Voice, maxVoices> voices;
  std::vector<float> dl, dr, cl, cr; size_t dpos = 0, cpos = 0;
  static float hz(float note) { return 440.f * std::pow(2.f, (note - 69) / 12.f); }
  std::array<unsigned, 128> turns{};

  void release(Voice& x) {
    if ((int)v[p_mode] == 4 && inst && inst->drums) return; // drum hits ring out
    x.amp.off(); x.filt.off(); x.syn.off();
  }

  // The recording for this key and velocity; repeated notes take turns between takes.
  const Zone* pick(int note, float vel) {
    if (!inst) return nullptr;
    int key = note;
    if (inst->drums) { // nearest equivalents for keys without their own recording
      if (key == 39) key = 40; if (key == 45) key = 43; if (key == 47) key = 48;
      if (key == 52) key = 57; if (key == 55) key = 49; if (key == 59) key = 51;
    }
    std::array<const Zone*, 8> found{}; unsigned n = 0;
    for (auto& z : inst->zones)
      if (key >= z.lo && key <= z.hi && z.layer == std::min(z.layers - 1, (int)(vel * z.layers)) && n < found.size()) found[n++] = &z;
    return n ? found[turns[(size_t)(note & 127)]++ % n] : nullptr;
  }

  // Recorded instrument, with an optional synth layer underneath.
  void real(Voice& x, float* L, float* R, int len, float l) {
    const Zone* z = x.zone;
    const bool drums = inst && inst->drums;
    const float layer = drums ? 0.f : v[p_layer];
    const float shift = bend * 2 + l * (v[p_lfop] + wheel) * 0.5f;
    if (v[p_glide] > 0) x.pitch += (x.target - x.pitch) * std::min(1.f, len / (v[p_glide] * sr * 0.3f)); else x.pitch = x.target;
    double step = 0;
    if (z) step = z->rate / sr * std::pow(2.0, drums ? v[p_semi2] / 12.0 : (x.pitch - z->root + shift) / 12.0);
    float cut = v[p_cut];
    if (z && z->layers == 1) cut *= 0.4f + 0.6f * x.vel; // soft notes are duller
    x.fl.set(cut, v[p_res] * 0.6f, sr); x.fr.set(cut, v[p_res] * 0.6f, sr);
    x.synF.set(v[p_lcut], 0.15f, sr);
    const float inc = hz(x.pitch + shift + 12 * v[p_loct]) / sr;
    const float det = std::pow(2.f, std::max(6.f, v[p_detune]) / 1200.f);
    const float velGain = z && z->layers > 1 ? 0.55f + 0.45f * x.vel : 0.2f + 0.8f * x.vel;
    for (int i = 0; i < len; ++i) {
      const float a = x.amp.tick(v[p_a], v[p_d], v[p_s], v[p_r], sr);
      float sl = 0, srr = 0;
      if (z) {
        if (z->loopEnd > 0 && x.samplePos >= z->loopEnd) x.samplePos -= z->loopEnd - z->loopStart;
        const int p = (int)x.samplePos;
        if (p + 1 < z->frames) {
          const float f = (float)(x.samplePos - p), k = inst->gain / 32768.f;
          sl = (z->data[2*p] + f * (z->data[2*p+2] - z->data[2*p])) * k;
          srr = (z->data[2*p+1] + f * (z->data[2*p+3] - z->data[2*p+1])) * k;
          x.samplePos += step;
        } else z = x.zone = nullptr;
      }
      float outL = x.fl.run(sl) * a * velGain * 0.42f, outR = x.fr.run(srr) * a * velGain * 0.42f;
      if (layer > 0) {
        const float g = x.syn.tick(v[p_lat], 4.f, 0.75f, v[p_r] + 0.2f, sr) * layer * velGain * 0.11f;
        const int wave = (int)v[p_wave1];
        const float o1 = x.osc(wave, x.ph1[0], inc * det, 0), o2 = x.osc(wave, x.ph2[0], inc / det, 0);
        const float o = x.synF.run(o1 + o2);
        outL += (o + 0.4f * (o1 - o2) * v[p_spread] * 0.3f) * g; outR += (o - 0.4f * (o1 - o2) * v[p_spread] * 0.3f) * g;
      }
      L[i] += outL; R[i] += outR;
      x.time += 1.0 / sr;
      if (!x.amp.stage || (!z && (layer <= 0 || !x.syn.stage))) { x.active = false; break; }
    }
  }

  void tonal(Voice& x, float* L, float* R, int len, int mode, float l) {
    if (v[p_glide] > 0) x.pitch += (x.target - x.pitch) * std::min(1.f, len / (v[p_glide] * sr * 0.3f));
    else x.pitch = x.target;
    const float t = (float)x.time;
    const float pitch = x.pitch + bend * 2 + l * (v[p_lfop] + wheel) * 0.5f + v[p_pe] * std::exp(-t / v[p_pd]);
    const float base = hz(pitch), inc = base / sr;
    const float fenv = x.filt.level;
    const float cut = std::max(20.f, v[p_cut] * std::pow(2.f, v[p_env] * fenv + v[p_lfoc] * l));
    x.fl.set(cut, v[p_res], sr); x.fr.set(cut, v[p_res], sr);
    const int uni = (int)v[p_unison], w1 = (int)v[p_wave1], w2 = (int)v[p_wave2];
    const float norm = 1.f / std::sqrt((float)uni);
    float inc1[7], inc2[7], gl[7], gr[7];
    for (int u = 0; u < uni; ++u) {
      const float pos = uni > 1 ? 2.f * u / (uni - 1) - 1 : 0;
      const float det = std::pow(2.f, pos * v[p_detune] / 1200.f);
      inc1[u] = inc * det; inc2[u] = inc * det * std::pow(2.f, v[p_semi2] / 12.f);
      gl[u] = norm * (1 - std::max(0.f, pos * v[p_spread])); gr[u] = norm * (1 + std::min(0.f, pos * v[p_spread]));
    }
    const float fmNow = v[p_fm] * std::exp(-t / v[p_fmd]) / twoPi;
    for (int i = 0; i < len; ++i) {
      const float a = x.amp.tick(v[p_a], v[p_d], v[p_s], v[p_r], sr);
      x.filt.tick(v[p_fa], v[p_fd], v[p_fs], v[p_fr], sr);
      float sl = 0, srr = 0;
      if (mode == 1) {
        const int next = (x.ksPos + 1) % (x.ksLen + 1);
        const float out = x.ks[x.ksPos];
        // loop gain sets how long the string rings (Decay knob, halved after key release)
        const float ring = x.amp.stage == 3 ? v[p_r] : v[p_d];
        const float g = std::pow(0.001f, 1.f / std::max(1.f, ring * base));
        const float avg = 0.5f * (out + x.ks[next]);
        x.ks[x.ksPos] = g * (avg + x.ksFrac * 0.02f * (out - avg));
        x.ksPos = next; sl = srr = out * 1.6f;
      } else if (mode == 3) {
        if (sample && sample->data.size() > 1) {
          const size_t p = (size_t)x.samplePos;
          if (p + 1 < sample->data.size()) {
            const float f = (float)(x.samplePos - p);
            sl = srr = sample->data[p] + f * (sample->data[p + 1] - sample->data[p]);
            x.samplePos += hz(pitch) / hz(60) * sample->rate / sr; // root key = C5 in FL (MIDI 60)
          } else x.amp.stage = 0;
        }
      } else {
        x.modPh += inc * v[p_ratio]; x.modPh -= std::floor(x.modPh);
        const float m = fmNow > 0 ? std::sin(twoPi * x.modPh) * fmNow : 0;
        for (int u = 0; u < uni; ++u) {
          float o = (1 - v[p_mix]) * x.osc(w1, x.ph1[u], inc1[u], m);
          if (v[p_mix] > 0) o += v[p_mix] * x.osc(w2, x.ph2[u], inc2[u], 0);
          sl += o * gl[u]; srr += o * gr[u];
        }
        x.subPh += inc * 0.5f; x.subPh -= std::floor(x.subPh);
        const float extra = v[p_sub] * std::sin(twoPi * x.subPh) + v[p_noise] * x.white();
        sl += extra; srr += extra;
      }
      // Plucked strings decay by themselves; the envelope only tidies up the release.
      float g = a;
      if (mode == 1) g = x.amp.stage == 3 || x.amp.stage == 0 ? std::sqrt(a) : 1.f;
      g *= 0.25f + 0.75f * x.vel;
      L[i] += x.fl.run(sl) * g * 0.35f; R[i] += x.fr.run(srr) * g * 0.35f;
      x.time += 1.0 / sr;
      if (!x.amp.stage) { x.active = false; break; }
    }
  }

  // General MIDI drum layout. Cutoff sets brightness, Decay length, Osc2 Pitch tuning.
  void drum(Voice& x, float* L, float* R, int len) {
    const int n = x.note;
    const float tune = std::pow(2.f, v[p_semi2] / 12.f), dec = v[p_d], bright = std::min(1.5f, v[p_cut] / 10000.f);
    for (int i = 0; i < len; ++i) {
      const float t = (float)x.time;
      float out = 0, life = 0.3f, pan = 0;
      auto tone = [&](float f) { x.drumPh += f * tune / sr; x.drumPh -= std::floor(x.drumPh); return std::sin(twoPi * x.drumPh); };
      auto noise = [&](float f, int type, float q) { if (i == 0) x.drumF.set(f * bright * tune, q, sr); return x.drumF.run(x.white(), type); };
      if (n <= 36) { // kick
        life = 0.45f * dec; out = tone(48 + 160 * std::exp(-t / 0.035f)) * std::exp(-t / (life * 0.4f)) * 1.4f;
        if (t < 0.004f) out += x.white() * 0.4f * bright;
      } else if (n == 37) { life = 0.06f; out = tone(1700) * std::exp(-t / 0.012f) + noise(3000, 1, .5f) * std::exp(-t / .01f);
      } else if (n == 38 || n == 40) { life = 0.3f * dec; out = tone(185 + 90 * std::exp(-t / .02f)) * std::exp(-t / .06f) * .7f + noise(1800, 2, .2f) * std::exp(-t / (life * .35f));
      } else if (n == 39) { life = 0.3f * dec; const float burst = t < 0.03f ? std::exp(-std::fmod(t, 0.01f) / 0.003f) : std::exp(-(t - 0.03f) / (life * .3f)); out = noise(1200, 1, .6f) * burst * 1.8f;
      } else if (n == 42 || n == 44 || n == 46) { // hats
        life = (n == 46 ? 0.5f : 0.08f) * dec; out = noise(8000, 2, .5f) * std::exp(-t / (life * .35f)) * .7f; pan = 0.25f;
      } else if (n == 49 || n == 57 || n == 52 || n == 55) { life = 1.8f * dec; out = noise(5000, 2, .2f) * std::exp(-t / (life * .3f)) * .7f; pan = -0.35f;
      } else if (n == 51 || n == 53 || n == 59) { life = 0.9f * dec; out = (noise(7000, 1, .8f) * .5f + tone(n == 53 ? 900.f : 520.f) * .25f) * std::exp(-t / (life * .3f)); pan = 0.35f;
      } else if (n == 56) { life = 0.3f * dec; out = (tone(560) > 0 ? .4f : -.4f) * std::exp(-t / .08f) + tone(560) * 0;
      } else if (n >= 41 && n <= 50) { // toms
        life = 0.4f * dec; const float f = 80 + (n - 41) * 17.f; out = tone(f * (1 + 0.6f * std::exp(-t / .03f))) * std::exp(-t / (life * .35f)); pan = (n - 45) * 0.08f;
      } else { // hand percussion for every other key
        life = 0.18f * dec; const float f = 180 + (n % 24) * 28.f; out = (tone(f) * .8f + noise(f * 6, 1, .7f) * .4f) * std::exp(-t / (life * .3f)); pan = -0.2f;
      }
      out *= (0.25f + 0.75f * x.vel) * 0.6f;
      L[i] += out * (1 - std::max(0.f, pan)); R[i] += out * (1 + std::min(0.f, pan));
      x.time += 1.0 / sr;
      if (x.time > life * 2) { x.active = false; break; }
    }
  }

  void effects(float* L, float* R, int n) {
    const float drv = 1 + v[p_drive] * 8, comp = 1 / std::sqrt(drv);
    const size_t dn = dl.size(), cn = cl.size();
    const size_t dlen = std::min(dn - 1, (size_t)(v[p_dtime] * sr));
    for (int i = 0; i < n; ++i) {
      float l = L[i], r = R[i];
      if (v[p_drive] > 0) { l = std::tanh(l * drv) * comp; r = std::tanh(r * drv) * comp; }
      cl[cpos] = l; cr[cpos] = r;
      const float ph = lfoC += 0.7f / sr; if (lfoC >= 1) lfoC -= 1;
      const float o1 = sr * (0.012f + 0.004f * std::sin(twoPi * ph)), o2 = sr * (0.015f + 0.004f * std::cos(twoPi * ph));
      auto tap = [&](const std::vector<float>& b, float off) { float p = (float)cpos - off; if (p < 0) p += cn; size_t a = (size_t)p % cn; return b[a] + (p - std::floor(p)) * (b[(a + 1) % cn] - b[a]); };
      l += v[p_chorus] * tap(cl, o1) * 0.7f; r += v[p_chorus] * tap(cr, o2) * 0.7f;
      cpos = (cpos + 1) % cn;
      const size_t rd = (dpos + dn - dlen) % dn;
      const float el = dl[rd], er = dr[rd];
      dl[dpos] = l * v[p_dmix] + er * 0.4f; dr[dpos] = r * v[p_dmix] + el * 0.4f; // ping-pong feedback
      dpos = (dpos + 1) % dn;
      const float g = v[p_gain] * 1.4f;
      L[i] = (l + el) * g; R[i] = (r + er) * g;
    }
  }
  float lfoC = 0;
};
} // namespace of
