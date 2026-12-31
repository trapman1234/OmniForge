// Factory sounds, the text form of a preset, and VST2-style .fxp / .fxb files.
#pragma once
#include "Engine.h"
#include <cstdlib>
#include <locale>
#include <sstream>
#include <string>

namespace of {

struct Preset { std::string category, name; Values v = defaults(); std::string samplePath; };

inline void applySettings(Values& v, const std::string& settings) {
  std::istringstream in(settings); std::string tok;
  while (in >> tok) {
    const auto eq = tok.find('='); if (eq == std::string::npos) continue;
    for (int i = 0; i < numParams; ++i) if (tok.compare(0, eq, info(i).id) == 0 && eq == std::string(info(i).id).size()) {
      const float f = std::strtof(tok.c_str() + eq + 1, nullptr);
      if (std::isfinite(f)) v[i] = std::min(info(i).hi, std::max(info(i).lo, f));
    }
  }
}

inline std::vector<Preset> factory() {
  struct Family { const char* cat; const char* base; std::vector<std::pair<const char*, const char*>> items; };
  static const std::vector<Family> fam = {
   {"Signature Hybrids", "mode=4 d=12 s=1 r=0.9 cut=18000 rev=0.4 size=0.8 layer=0.5 lat=0.6 lcut=2200 wave1=0 detune=12", {
     {"Aurora Grand","inst=grand layer=0.45 wave1=0 lat=1.2 r=1.8 dmix=0.15"},{"Midnight Keys","inst=epiano wave1=2 chorus=0.5 lcut=1400 rev=0.5"},{"Solar Strings","inst=violins a=0.12 layer=0.55 lcut=3500 r=1.5"},{"Titan Brass","inst=horn layer=0.6 wave1=0 loct=-1 lat=0.05 lcut=1500 drive=0.15"},
     {"Ghost Choir Cello","inst=cellos layer=0.5 wave1=6 loct=1 a=0.15 r=2 rev=0.65"},{"Neon Guitar","inst=gclean layer=0.4 wave1=5 lat=0.4 dmix=0.35"},{"Crystal Harp","inst=harp layer=0.35 wave1=3 loct=1 lat=0.02 rev=0.6"},{"Velvet Flute","inst=flute layer=0.4 wave1=2 loct=-1 a=0.06"},{"Iron Upright","inst=upbass layer=0.7 wave1=3 loct=-1 lat=0.005 lcut=500 rev=0.1 r=0.3"},{"Cathedral Piano","inst=grand layer=0.6 wave1=6 lat=2 r=3 size=0.95 rev=0.7"}}},
   {"Pianos", "mode=4 d=12 s=1 r=0.45 cut=18000 rev=0.22 size=0.6", {
     {"Concert Grand","inst=grand"},{"Intimate Grand","inst=grand cut=4500 rev=0.1"},{"Dark Trap Grand","inst=grand cut=1800 rev=0.45 dmix=0.15"},{"Lofi Grand","inst=grand cut=2200 lfop=0.12 lfor=1.2 chorus=0.35 drive=0.1"},{"Hall Grand","inst=grand size=0.9 rev=0.55 r=1"}}},
   {"Electric Pianos", "mode=4 d=12 s=1 r=0.35 cut=18000 rev=0.18", {
     {"Vintage Tine","inst=epiano"},{"Chorus Tine","inst=epiano chorus=0.6"},{"Neo Soul","inst=epiano cut=3000 chorus=0.3 rev=0.3"},{"Overdriven Tine","inst=epiano drive=0.45"}}},
   {"Pipe Organ", "mode=4 d=1 s=1 r=0.25 cut=18000 rev=0.4 size=0.85", {{"Full Organ","inst=organ"},{"Soft Organ","inst=organ cut=2500"},{"Cathedral","inst=organ rev=0.75 size=0.95 r=1"}}},
   {"Guitars", "mode=4 d=12 s=1 r=0.2 cut=18000 rev=0.18", {
     {"Clean Electric","inst=gclean"},{"Warm Jazz","inst=gblack cut=2500"},{"Bright Electric","inst=gblack"},{"Chorus Electric","inst=gclean chorus=0.6"},{"Ambient Electric","inst=gclean dmix=0.45 rev=0.55 size=0.85"},{"Crunch","inst=gblack drive=0.45 cut=6000"},{"Rock Lead","inst=gblack drive=0.85 cut=5000 dmix=0.2"},{"Muted","inst=gclean d=0.4 s=0 cut=3000"}}},
   {"Basses (real)", "mode=4 d=12 s=1 r=0.12 cut=18000 rev=0.03", {
     {"Electric Finger Bass","inst=ebass"},{"Deep Electric Bass","inst=ebass cut=900"},{"Driven Bass","inst=ebass drive=0.5"},{"Upright Pizzicato","inst=upbass"},{"Upright Lofi","inst=upbass cut=1500 drive=0.15"}}},
   {"Strings", "mode=4 a=0.04 d=1 s=1 r=0.6 cut=18000 rev=0.35 size=0.8", {
     {"Violin Section","inst=violins"},{"Viola Section","inst=violas"},{"Cello Section","inst=cellos"},{"Solo Contrabass","inst=basses"},{"Solo Violin","inst=violin r=0.3"},{"Slow Violins","inst=violins a=0.6 r=1.5"},{"Violin Spiccato","inst=spicc s=1 d=8 r=1"},{"Violin Pizzicato","inst=pizz d=8 r=1"}}},
   {"Brass", "mode=4 a=0.01 d=1 s=1 r=0.25 cut=18000 rev=0.3 size=0.75", {
     {"Trumpet","inst=trumpet"},{"French Horn","inst=horn"},{"Trombone","inst=trombone"},{"Tuba","inst=tuba"},{"Trap Brass Hit","inst=trombone d=0.35 s=0 drive=0.25"}}},
   {"Woodwinds", "mode=4 a=0.02 d=1 s=1 r=0.2 cut=18000 rev=0.3 size=0.7", {
     {"Flute","inst=flute"},{"Trap Flute","inst=flute dmix=0.3 cut=5000"},{"Clarinet","inst=clarinet"},{"Oboe","inst=oboe"},{"Bassoon","inst=bassoon"}}},
   {"Mallets & Harp", "mode=4 d=12 s=1 r=2.5 cut=18000 rev=0.35", {{"Concert Harp","inst=harp"},{"Marimba","inst=marimba"},{"Xylophone","inst=xylo"},{"Glockenspiel","inst=glock"}}},
   {"Acoustic Drums", "mode=4 d=12 s=1 r=1 cut=18000 rev=0.08 size=0.4 gain=0.8", {
     {"Studio Kit","inst=kit"},{"Roomy Rock Kit","inst=kit rev=0.3 size=0.6 drive=0.15"},{"Boom Bap Acoustic","inst=kit semi2=-3 cut=6000 drive=0.3"},{"Lofi Acoustic","inst=kit semi2=-2 cut=3000"}}},
   {"808 & Sub", "wave1=3 pe=18 pd=0.045 d=4 s=0 r=0.15 mono=1 glide=0.08 cut=8000 rev=0 gain=0.8", {
     {"808 Long","d=7"},{"808 Short","d=1.2"},{"808 Punchy","pe=30 pd=0.025 drive=0.25"},{"808 Distorted","drive=0.7"},{"808 Drill Slide","glide=0.2 d=5 drive=0.3"},
     {"808 Triangle","wave1=2 cut=900"},{"808 Phonk","drive=1 cut=3500 d=3"},{"Pure Sub","pe=0 s=1 d=1"}}},
   {"Bass", "wave1=0 mono=1 cut=500 env=3 fd=0.25 fs=0.1 d=1 s=0.7 r=0.08 sub=0.4 rev=0", {
     {"Analog Bass",""},{"Acid 303","res=0.85 cut=300 env=4 glide=0.08 sub=0 drive=0.4"},{"Reese DnB","unison=3 detune=28 cut=900 env=0 s=1 drive=0.3"},{"Wobble Dubstep","wave2=1 mix=0.5 lfoc=2.5 lfor=4 cut=600 res=0.5 env=0 s=1 drive=0.6"},
     {"Funk Square","wave1=1 res=0.5 env=4 fd=0.12"},{"FM House Bass","wave1=3 fm=3 ratio=1 fmd=0.2 cut=4000 env=0"}}},
   {"Synth Bells", "wave1=3 fm=2 ratio=3.5 fmd=1.5 d=3 s=0 r=1.5 cut=16000 rev=0.4", {
     {"Trap Bells",""},{"Music Box","ratio=5 fm=0.8 d=2"},{"Marimba","ratio=4 fm=1.2 fmd=0.05 d=0.8 r=0.4"},{"Vibraphone","ratio=4 fm=0.5 d=4 lfoc=0.3 lfor=5"},{"Glockenspiel","ratio=7 fm=1 d=1.6"},{"Tubular Bells","ratio=1.41 fm=3 fmd=4 d=6"},{"Kalimba","ratio=8 fm=1 fmd=0.03 d=1.1"},{"Steel Drum","ratio=2 fm=1.5 fmd=0.3 d=1.2"}}},
   {"Leads", "wave1=0 wave2=1 mix=0.3 unison=3 detune=12 cut=7000 s=0.9 r=0.15 dmix=0.2 rev=0.2", {
     {"Saw Lead",""},{"Supersaw Lead","unison=7 detune=24 spread=1 mix=0"},{"Square Chip","wave1=1 mix=0 unison=1 dmix=0.1"},{"G-Funk Whine","wave1=0 mix=0 unison=1 mono=1 glide=0.15 lfop=0.15 cut=4000 res=0.3"},
     {"Future Bass Lead","unison=7 detune=20 lfoc=1.2 lfor=6 cut=3000"},{"Hardstyle Screech","drive=0.9 res=0.7 cut=1500 env=3 fs=0.6"},{"Flute Trap Lead","wave1=3 wave2=2 unison=1 noise=0.03 lfop=0.2"},{"Sync Stab","semi2=19 mix=0.6 d=0.35 s=0 env=2 cut=2000"}}},
   {"Pads", "wave1=0 wave2=2 mix=0.4 semi2=12 unison=7 detune=18 spread=1 a=1.2 d=2 s=0.8 r=2.5 cut=2200 chorus=0.5 rev=0.55 size=0.85", {
     {"Warm Pad",""},{"Dark Atmosphere","semi2=-12 cut=700 lfoc=0.8 lfor=0.15"},{"Shimmer Pad","semi2=24 cut=6000 dmix=0.35"},{"Sweep Pad","cut=500 env=4 fa=3 fs=0.5 res=0.4"},{"Ambient Glass","wave1=3 fm=1 ratio=2 fmd=8 cut=9000"},{"80s Poly Pad","wave2=1 semi2=0 cut=3000 a=0.4"}}},
   {"Plucks", "wave1=0 wave2=1 mix=0.3 unison=3 detune=14 cut=600 env=4 fd=0.18 fs=0 d=0.5 s=0 r=0.3 dmix=0.25 rev=0.25", {
     {"EDM Pluck",""},{"Trance Pluck","unison=7 detune=20 dtime=0.33"},{"Deep House Stab","unison=3 cut=400 env=3 semi2=7 mix=0.5"},{"Afrobeat Pluck","wave1=2 wave2=3 semi2=12 fd=0.1"},{"Reggaeton Pluck","wave1=1 res=0.4 d=0.3"},{"Techno Stab","semi2=3 mix=0.5 drive=0.4"}}},
   {"Electronic Drums", "mode=2 d=1 cut=10000 rev=0.05 size=0.3 gain=0.8", {
     {"Trap Kit","d=0.8 cut=13000"},{"808 Kit","d=1.7 semi2=-2"},{"Boom Bap Kit","cut=5000 drive=0.3 semi2=-3"},{"Lofi Kit","cut=3000 drive=0.2"},
     {"House Kit","d=1.1 semi2=1"},{"Techno Kit","drive=0.6 semi2=-1"},{"Rock Kit","d=1.4 rev=0.3 size=0.5"},{"Drill Kit","d=0.7 semi2=2"}}},
   {"FX", "wave1=4 a=1.5 d=3 s=0.5 r=1.5 cut=400 env=6 fa=4 fs=1 res=0.6 rev=0.5", {
     {"Noise Riser",""},{"Downlifter","cut=8000 env=-5 a=0.01"},{"Impact Boom","wave1=3 pe=36 pd=0.3 a=0.001 d=4 s=0 noise=0.3 cut=900 env=0 size=0.95 rev=0.8"},{"Vinyl Hiss","cut=5000 env=0 res=0 a=0.05 s=1 gain=0.25"},{"Laser Zap","wave1=1 pe=48 pd=0.12 a=0.001 d=0.3 s=0 cut=12000 env=0"}}},
   {"Analog Mono Classics", "wave1=0 wave2=1 mix=0.45 semi2=-12 detune=7 unison=2 spread=0.2 mono=1 glide=0.06 cut=900 env=2.5 fd=0.5 fs=0.25 res=0.3 s=0.8 r=0.15 drive=0.2 rev=0.08", {
     {"Fat Ladder Bass",""},{"Model-D Style Lead","semi2=0 cut=3000 lfop=0.1"},{"Taurus-Style Pedals","semi2=-12 cut=350 sub=0.6 r=0.6"},{"Odyssey-Style Sync","semi2=19 cut=4000 res=0.55"},{"Mini Brass Lead","fa=0.09 env=3.5 fs=0.6 semi2=0"},{"Rubber Bass","res=0.6 env=3.5 fd=0.15 fs=0"}}},
   {"Analog Poly Classics", "wave1=0 wave2=1 mix=0.35 unison=2 detune=10 spread=0.7 cut=3200 env=1.5 fd=0.8 fs=0.4 a=0.01 d=1.5 s=0.75 r=0.5 chorus=0.35 rev=0.25", {
     {"Juno-Style Chords","sub=0.35 chorus=0.8"},{"Jupiter-Style Brass","fa=0.06 cut=900 env=3 unison=4"},{"Prophet-Style Keys","wave2=5 cut=2200"},{"OB-Style Jump","mix=0.5 detune=18 unison=5 cut=2800"},{"CS-Style Sweeps","a=0.3 fa=1.2 cut=500 env=3.5 r=1.8"},{"String Machine","a=0.4 cut=6000 env=0 chorus=1 unison=3 r=1.2"},{"Synthwave Poly","cut=2000 dmix=0.3 rev=0.4"},{"West Coast Whistle","wave1=3 mix=0 unison=1 lfop=0.15 glide=0.1 mono=1 cut=12000"}}},
   {"FM Digital", "wave1=3 fm=2.5 ratio=1 fmd=0.6 d=2 s=0.3 r=0.4 cut=16000 chorus=0.3 rev=0.25", {
     {"DX-Style Tine Keys","ratio=14 fm=1 fmd=0.3"},{"DX-Style Solid Bass","fm=3.5 ratio=0.5 fmd=0.15 mono=1 s=0.6 chorus=0"},{"FM Brass","fm=3 fmd=3 a=0.05 s=0.8"},{"FM Clang","ratio=2.76 fm=5 s=0"},{"FM Glass Pad","ratio=3 fm=1.2 fmd=8 a=0.8 s=0.8 r=2 unison=5 detune=10"},{"FM Growl","ratio=0.5 fm=6 fmd=8 mono=1 s=1 drive=0.5 lfoc=1 cut=2500 res=0.4"},{"FM Metal Pluck","ratio=5.3 fm=4 fmd=0.1 d=0.5 s=0"},{"FM Log Drum","ratio=1.5 fm=2 fmd=0.05 pe=12 pd=0.02 d=0.7 s=0 mono=1 drive=0.25"}}},
   {"Chiptune & Retro", "wave1=1 unison=1 cut=18000 s=1 r=0.03 rev=0 gain=0.55", {
     {"Pulse Lead","wave1=5"},{"Square Blip","d=0.12 s=0"},{"Triangle Bass","wave1=2 mono=1"},{"Coin Chirp","pe=-12 pd=0.08 d=0.35 s=0 wave1=5"},{"Duty Chords","wave1=5 wave2=1 mix=0.4 semi2=12"},{"8-Bit Noise Hit","wave1=4 d=0.15 s=0 cut=7000"},{"Retro Vibrato","wave1=5 lfop=0.3 lfor=7 dmix=0.2"}}},
   {"Digital & Wavetable Style", "wave1=6 wave2=0 mix=0.3 unison=5 detune=16 spread=0.9 cut=9000 env=1 fd=0.6 s=0.7 r=0.4 rev=0.25 dmix=0.15", {
     {"Digital Keys","unison=2 d=2 s=0.2"},{"Hyper Stack","unison=7 detune=28 semi2=12"},{"Vowel Motion","res=0.75 cut=900 lfoc=2 lfor=2.5"},{"Neuro Bass","mono=1 unison=3 cut=700 res=0.6 lfoc=2.5 lfor=8 drive=0.8 sub=0.6"},{"Colour Bass","semi2=19 mix=0.5 drive=0.5 lfoc=1.5 lfor=3"},{"Frost Pad","a=1 r=3 semi2=12 wave2=6 rev=0.6"},{"Glitch Pluck","d=0.25 s=0 fm=3 ratio=7 fmd=0.08"},{"Big Room Drop","unison=7 detune=22 pe=-2 pd=0.15 wave2=1 drive=0.3"}}},
   {"Sampler", "mode=3 s=1 r=0.1 cut=18000 rev=0", {{"Load Your Own WAV",""},{"Sample One-Shot","r=4"},{"Sample 808","mono=1 glide=0.08"}}}
  };
  std::vector<Preset> out;
  for (auto& f : fam) for (auto& it : f.items) {
    Preset p; p.category = f.cat; p.name = it.first; applySettings(p.v, f.base); applySettings(p.v, it.second);
    const std::string extra = it.second; const auto at = extra.find("inst=");
    if (at != std::string::npos) p.samplePath = "inst:" + extra.substr(at + 5, extra.find(' ', at) == std::string::npos ? std::string::npos : extra.find(' ', at) - at - 5);
    out.push_back(p);
  }
  return out;
}

inline std::string oneLine(std::string s) { for (auto& c : s) if (c == '\n' || c == '\r') c = ' '; return s; }

inline std::string toText(const Preset& p) {
  std::ostringstream o; o.imbue(std::locale::classic());
  o << "name:" << oneLine(p.name) << "\ncat:" << oneLine(p.category) << "\nsample:" << oneLine(p.samplePath) << "\nset:";
  for (int i = 0; i < numParams; ++i) o << info(i).id << '=' << p.v[i] << ' ';
  o << "\nend\n"; return o.str();
}

inline std::vector<Preset> fromText(const std::string& text) {
  std::vector<Preset> out; std::istringstream in(text); std::string line; Preset p;
  while (std::getline(in, line)) {
    if (line.rfind("name:", 0) == 0) p.name = line.substr(5);
    else if (line.rfind("cat:", 0) == 0) p.category = line.substr(4);
    else if (line.rfind("sample:", 0) == 0) p.samplePath = line.substr(7);
    else if (line.rfind("set:", 0) == 0) applySettings(p.v, line.substr(4));
    else if (line == "end") { out.push_back(p); p = Preset(); }
  }
  return out;
}

// ---- FXP / FXB (opaque-chunk form, all integers big-endian) ----
constexpr uint32_t fourcc(const char (&s)[5]) { return ((uint32_t)s[0] << 24) | ((uint32_t)s[1] << 16) | ((uint32_t)s[2] << 8) | (uint32_t)s[3]; }
constexpr uint32_t pluginCode = fourcc("OmFg");

inline void put32(std::string& s, uint32_t x) { for (int sh = 24; sh >= 0; sh -= 8) s += (char)((x >> sh) & 255); }
inline uint32_t get32(const std::string& s, size_t at) { uint32_t x = 0; for (int i = 0; i < 4; ++i) x = (x << 8) | (uint8_t)s[at + i]; return x; }

inline std::string writeFx(const std::vector<Preset>& list, bool bank) {
  std::string chunk; for (auto& p : list) { chunk += toText(p); if (!bank) break; }
  std::string body; put32(body, bank ? fourcc("FBCh") : fourcc("FPCh"));
  put32(body, 1); put32(body, pluginCode); put32(body, 1); put32(body, bank ? (uint32_t)list.size() : (uint32_t)numParams);
  if (bank) body.append(128, '\0');
  else { std::string n = list.empty() ? "" : list[0].name.substr(0, 27); n.resize(28, '\0'); body += n; }
  put32(body, (uint32_t)chunk.size()); body += chunk;
  std::string out = "CcnK"; put32(out, (uint32_t)body.size()); return out + body;
}

// Returns false and fills `error` if the file cannot be used.
inline bool readFx(const std::string& d, std::vector<Preset>& out, std::string& error) {
  if (d.size() < 28 || d.compare(0, 4, "CcnK") != 0) { error = "This is not an FXP or FXB file."; return false; }
  const uint32_t magic = get32(d, 8), id = get32(d, 16);
  if (id != pluginCode) {
    std::string who = d.substr(16, 4); for (auto& c : who) if (c < 32 || c > 126) c = '?';
    error = "This file was made for a different plugin (ID '" + who + "'). Open it in that plugin; OmniForge cannot convert its sound."; return false;
  }
  const size_t sizeAt = magic == fourcc("FPCh") ? 56 : magic == fourcc("FBCh") ? 156 : 0;
  if (!sizeAt || d.size() < sizeAt + 4) { error = "Unsupported or damaged preset file."; return false; }
  const size_t len = get32(d, sizeAt);
  if (len > d.size() - sizeAt - 4) { error = "The preset file is cut off."; return false; }
  out = fromText(d.substr(sizeAt + 4, len));
  if (out.empty()) { error = "No presets found in the file."; return false; }
  return true;
}
} // namespace of
