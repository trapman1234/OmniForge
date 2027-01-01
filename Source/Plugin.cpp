#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "Presets.h"

using namespace juce;

static File userBankFile() {
  return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("OmniForge/userbank.fxb");
}
static std::string readBytes(const File& f) {
  MemoryBlock m; if (f.getSize() > 16 * 1024 * 1024 || !f.loadFileAsData(m)) return {};
  return std::string((const char*)m.getData(), m.getSize());
}

static File soundsFolder() {
  const auto env = SystemStats::getEnvironmentVariable("OMNIFORGE_SOUNDS", {});
  if (env.isNotEmpty()) return File(env);
  const auto inBundle = File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getSiblingFile("Resources").getChildFile("Sounds");
  if (inBundle.isDirectory()) return inBundle;
  return File::getSpecialLocation(File::commonApplicationDataDirectory).getChildFile("OmniForge/Sounds");
}

// Reads one instrument's recordings; instances of the plugin share them.
static std::shared_ptr<const of::Instrument> loadInstrument(const String& id) {
  static CriticalSection guard; static std::map<String, std::weak_ptr<const of::Instrument>> cache;
  const ScopedLock sl(guard);
  if (auto have = cache[id].lock()) return have;
  const auto dir = soundsFolder().getChildFile(id);
  StringArray lines; dir.getChildFile("map.txt").readLines(lines);
  AudioFormatManager fm; fm.registerBasicFormats();
  auto inst = std::make_shared<of::Instrument>(); inst->drums = id == "kit" || id == "tropkit" || id == "hit_impacts";
  const bool layered = id.startsWith("hit_"); // recordings on the same key are mixed into one sound
  std::map<int, std::vector<float>> mixes;
  const bool sustaining = StringArray({ "organ", "violins", "violas", "cellos", "basses", "violin", "trumpet", "horn",
                                        "trombone", "tuba", "flute", "clarinet", "oboe", "bassoon", "recorder", "ocarina" }).contains(id) || id.startsWith("choir_");
  float peak = 0.001f;
  for (auto& line : lines) {
    auto part = StringArray::fromTokens(line, " ", "");
    if (part.size() < 5) continue;
    const auto name = part.joinIntoString(" ", 4).trim();
    std::unique_ptr<AudioFormatReader> r(fm.createReaderFor(dir.getChildFile(name)));
    if (r == nullptr) continue;
    const int len = (int)jmin(r->lengthInSamples, (int64)(r->sampleRate * (inst->drums ? 7 : 14)));
    if (len < 64) continue;
    AudioBuffer<float> b(2, len); r->read(&b, 0, len, 0, true, true);
    const float top = b.getMagnitude(0, len);
    int first = 0; while (first < len - 64 && std::abs(b.getSample(0, first)) < top * 0.02f && std::abs(b.getSample(1, first)) < top * 0.02f) ++first;
    first = jmax(0, first - 32); // drop the silence before the note starts
    if (layered) {
      const int root = part[0].getIntValue(), key = part[1].getIntValue();
      const double step = r->sampleRate / 44100.0 * std::pow(2.0, (key - root) / 12.0);
      const int frames = jmin((int)((len - first - 1) / step), 44100 * 9);
      auto& mix = mixes[key];
      if ((int)mix.size() < frames * 2) mix.resize((size_t)frames * 2, 0.f);
      for (int i = 0; i < frames; ++i) {
        const double at = first + i * step; const int p = (int)at; const float f = (float)(at - p);
        for (int c = 0; c < 2; ++c) mix[(size_t)(2 * i + c)] += b.getSample(c, p) + f * (b.getSample(c, p + 1) - b.getSample(c, p));
      }
      continue;
    }
    of::Zone z; z.rate = r->sampleRate; z.frames = len - first;
    z.root = part[0].getIntValue(); z.key = part[1].getIntValue(); z.layer = part[2].getIntValue(); z.layers = jmax(1, part[3].getIntValue());
    z.data.resize((size_t)z.frames * 2);
    for (int i = 0; i < z.frames; ++i)
      for (int c = 0; c < 2; ++c) z.data[(size_t)(2 * i + c)] = (int16_t)(jlimit(-1.f, 1.f, b.getSample(c, first + i)) * 32767.f);
    if (sustaining) of::Instrument::makeLoop(z);
    peak = jmax(peak, top); inst->zones.push_back(std::move(z));
  }
  for (auto& [key, mix] : mixes) {
    float top = 0.001f; for (float s : mix) top = jmax(top, std::abs(s));
    of::Zone z; z.frames = (int)mix.size() / 2; z.root = z.key = key; z.data.resize(mix.size());
    for (size_t i = 0; i < mix.size(); ++i) z.data[i] = (int16_t)(mix[i] / top * 0.9f * 32767.f);
    peak = 0.9f; inst->zones.push_back(std::move(z));
  }
  if (inst->zones.empty()) return nullptr;
  inst->gain = jmin(12.f, 0.9f / peak); inst->mapKeys();
  if (!inst->drums) { // let the lowest and highest recordings reach an octave further
    int lo = 127, hi = 0; for (auto& z : inst->zones) { lo = jmin(lo, z.lo); hi = jmax(hi, z.hi); }
    for (auto& z : inst->zones) { if (z.lo == lo) z.lo = jmax(0, lo - 12); if (z.hi == hi) z.hi = jmin(127, hi + 12); }
  }
  cache[id] = inst; return inst;
}

class OmniProcessor : public AudioProcessor, public ChangeBroadcaster {
public:
  std::vector<of::Preset> presets;
  String name { "Aurora Grand" }, category { "Signature Hybrids" }, samplePath;

  OmniProcessor() : AudioProcessor(BusesProperties().withOutput("Out", AudioChannelSet::stereo(), true)) {
    const StringArray waves { "Saw", "Square", "Triangle", "Sine", "Noise", "Pulse", "Digital" };
    const StringArray modes { "Synth", "String", "Drums", "Sample", "Real" };
    for (int i = 0; i < of::numParams; ++i) {
      const auto& p = of::info(i);
      NormalisableRange<float> range(p.lo, p.hi, p.step);
      if (i == of::p_cut) range.setSkewForCentre(1200.f);
      else if (p.step == 0 && p.lo > 0) range.setSkewForCentre(std::sqrt(p.lo * p.hi));
      auto text = [i, waves, modes](float v, int) -> String {
        if (i == of::p_wave1 || i == of::p_wave2) return waves[(int)v];
        if (i == of::p_mode) return modes[(int)v];
        if (i == of::p_mono) return v > 0.5f ? "On" : "Off";
        return String(v, std::abs(v) >= 100 ? 0 : 2);
      };
      auto* param = new AudioParameterFloat(ParameterID { p.id, 1 }, p.label, range, p.def,
                                            AudioParameterFloatAttributes().withStringFromValueFunction(text));
      params[(size_t)i] = param; addParameter(param);
    }
    reloadPresets();
    load(presets.front());
  }

  void reloadPresets() {
    presets = of::factory();
    std::vector<of::Preset> mine; std::string err;
    if (of::readFx(readBytes(userBankFile()), mine, err))
      for (auto& p : mine) { p.category = "My Sounds"; presets.push_back(p); }
  }
  std::vector<of::Preset> mySounds() const {
    std::vector<of::Preset> m; for (auto& p : presets) if (p.category == "My Sounds") m.push_back(p); return m;
  }
  bool addToMySounds(std::vector<of::Preset> add) {
    reloadPresets(); // another instance may have saved something
    auto mine = mySounds();
    for (auto& p : add) {
      p.category = "My Sounds";
      auto same = std::find_if(mine.begin(), mine.end(), [&](const of::Preset& q) { return q.name == p.name; });
      if (same != mine.end()) *same = p; else mine.push_back(p);
    }
    const auto bytes = of::writeFx(mine, true);
    const bool ok = userBankFile().getParentDirectory().createDirectory().wasOk()
                    && userBankFile().replaceWithData(bytes.data(), bytes.size());
    reloadPresets(); sendChangeMessage(); return ok;
  }

  of::Preset current() const {
    of::Preset p; p.name = name.toStdString(); p.category = category.toStdString(); p.samplePath = samplePath.toStdString();
    for (int i = 0; i < of::numParams; ++i) p.v[(size_t)i] = params[(size_t)i]->get();
    return p;
  }

  void load(const of::Preset& p) {
    name = String::fromUTF8(p.name.c_str()); category = String::fromUTF8(p.category.c_str());
    for (int i = 0; i < of::numParams; ++i)
      params[(size_t)i]->setValueNotifyingHost(params[(size_t)i]->convertTo0to1(p.v[(size_t)i]));
    setSource(String::fromUTF8(p.samplePath.c_str()));
    { const SpinLock::ScopedLockType l(lock); synth.allOff(); }
    sendChangeMessage();
  }

  bool missingSounds = false;
  // Either "inst:<name>" (a bundled instrument) or the path of the user's own audio file.
  void setSource(const String& source) {
    std::shared_ptr<const of::Instrument> next;
    if (source.startsWith("inst:")) next = loadInstrument(File::createLegalFileName(source.substring(5)));
    missingSounds = source.startsWith("inst:") && next == nullptr;
    if (source.startsWith("inst:")) { setSample(File()); samplePath = source; }
    else setSample(File::createFileWithoutCheckingPath(source));
    const SpinLock::ScopedLockType l(lock); synth.allOff(); synth.inst.swap(next);
  }

  // Loads up to 30 seconds of an audio file as a mono sample. A missing file clears the sample.
  bool setSample(const File& file) {
    { const SpinLock::ScopedLockType l(lock); synth.allOff(); }
    std::shared_ptr<of::Sample> s;
    AudioFormatManager fm; fm.registerBasicFormats();
    if (File::isAbsolutePath(file.getFullPathName()) && file.existsAsFile())
      if (std::unique_ptr<AudioFormatReader> r { fm.createReaderFor(file) }) {
        const int len = (int)jmin(r->lengthInSamples, (int64)(r->sampleRate * 30));
        if (len > 1) {
          AudioBuffer<float> b((int)jmax(1u, r->numChannels), len);
          r->read(&b, 0, len, 0, true, true);
          s = std::make_shared<of::Sample>(); s->rate = r->sampleRate; s->data.assign((size_t)len, 0.f);
          for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < len; ++i) s->data[(size_t)i] += b.getSample(c, i) / (float)b.getNumChannels();
        }
      }
    samplePath = file.getFullPathName();
    std::shared_ptr<const of::Sample> old = s; // freed here, not on the audio thread
    { const SpinLock::ScopedLockType l(lock); synth.allOff(); synth.sample.swap(old); }
    return s != nullptr;
  }

  void setParam(int i, float v) { params[(size_t)i]->setValueNotifyingHost(params[(size_t)i]->convertTo0to1(v)); }
  RangedAudioParameter& param(int i) { return *params[(size_t)i]; }

  void prepareToPlay(double rate, int) override {
    const SpinLock::ScopedLockType l(lock);
    synth.prepare(rate); reverb.setSampleRate(rate); reverb.reset();
  }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == AudioChannelSet::stereo(); }

  void processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) override {
    ScopedNoDenormals noDenormals;
    buffer.clear();
    const SpinLock::ScopedTryLockType l(lock);
    if (!l.isLocked() || buffer.getNumChannels() < 2) return;
    for (int i = 0; i < of::numParams; ++i) synth.v[(size_t)i] = params[(size_t)i]->get();
    float* left = buffer.getWritePointer(0); float* right = buffer.getWritePointer(1);
    const int total = buffer.getNumSamples(); int pos = 0;
    for (const auto meta : midi) {
      const int at = jlimit(pos, total, meta.samplePosition);
      if (at > pos) { synth.render(left + pos, right + pos, at - pos); pos = at; }
      const auto m = meta.getMessage();
      if (m.isNoteOn()) synth.noteOn(m.getNoteNumber(), m.getFloatVelocity());
      else if (m.isNoteOff()) synth.noteOff(m.getNoteNumber());
      else if (m.isPitchWheel()) synth.bend = (m.getPitchWheelValue() - 8192) / 8192.f;
      else if (m.isController() && m.getControllerNumber() == 1) synth.wheel = m.getControllerValue() / 127.f;
      else if (m.isController() && m.getControllerNumber() == 64) synth.sustain(m.getControllerValue() >= 64);
      else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allOff();
    }
    if (total > pos) synth.render(left + pos, right + pos, total - pos);
    Reverb::Parameters rp; rp.roomSize = synth.v[of::p_size]; rp.wetLevel = synth.v[of::p_rev] * 0.5f; rp.dryLevel = 0.8f;
    reverb.setParameters(rp); reverb.processStereo(left, right, total);
    for (float* ch : { left, right }) // soft limiter so big chords never clip
      for (int i = 0; i < total; ++i) { const float m = std::abs(ch[i]); if (m > 0.8f) ch[i] = std::copysign(0.8f + 0.19f * std::tanh((m - 0.8f) / 0.19f), ch[i]); }
  }

  AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const String getName() const override { return "OmniForge"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 8.0; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const String getProgramName(int) override { return name; }
  void changeProgramName(int, const String&) override {}
  void getStateInformation(MemoryBlock& out) override {
    const auto bytes = of::writeFx({ current() }, false); out.replaceAll(bytes.data(), bytes.size());
  }
  void setStateInformation(const void* data, int size) override {
    std::vector<of::Preset> got; std::string err;
    if (of::readFx(std::string((const char*)data, (size_t)size), got, err)) load(got.front());
  }

private:
  std::array<AudioParameterFloat*, of::numParams> params {};
  of::Synth synth; Reverb reverb; SpinLock lock;
};

// ---------------------------------------------------------------- interface

struct List : public ListBoxModel {
  StringArray items; std::function<void(int)> picked; ListBox box;
  List() { box.setModel(this); box.setRowHeight(21); box.setColour(ListBox::backgroundColourId, Colour(0xff15171c)); }
  int getNumRows() override { return items.size(); }
  void paintListBoxItem(int row, Graphics& g, int w, int h, bool sel) override {
    if (sel) g.fillAll(Colour(0xff2f6fed));
    g.setColour(Colours::white); g.setFont(15.f); g.drawText(items[row], 8, 0, w - 10, h, Justification::centredLeft);
  }
  bool refreshing = false; // true while the code, not the user, is moving the highlight
  // Mouse clicks and arrow keys both end up here, so either one loads the sound.
  void selectedRowsChanged(int row) override { if (!refreshing && row >= 0 && picked) picked(row); }
  void returnKeyPressed(int row) override { if (picked) picked(row); }
};

struct Knob : public Component {
  Slider slider { Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow }; Label label;
  std::unique_ptr<SliderParameterAttachment> link;
  Knob(RangedAudioParameter& p) {
    label.setText(p.getName(32), dontSendNotification); label.setJustificationType(Justification::centred);
    label.setFont(Font(FontOptions(12.f))); label.setMinimumHorizontalScale(0.7f);
    slider.setTextBoxStyle(Slider::TextBoxBelow, false, 52, 16);
    addAndMakeVisible(label); addAndMakeVisible(slider);
    link = std::make_unique<SliderParameterAttachment>(p, slider);
  }
  void resized() override { auto r = getLocalBounds(); label.setBounds(r.removeFromTop(18)); slider.setBounds(r); }
};

class OmniEditor : public AudioProcessorEditor, private ChangeListener {
public:
  OmniEditor(OmniProcessor& p) : AudioProcessorEditor(p), proc(p) {
    look.setColour(Slider::rotarySliderFillColourId, Colour(0xff2f6fed));
    look.setColour(Slider::thumbColourId, Colours::white);
    setLookAndFeel(&look);
    addAndMakeVisible(cats.box); addAndMakeVisible(names.box); addAndMakeVisible(title);
    title.setFont(Font(FontOptions(20.f, Font::bold)));
    cats.picked = [this](int row) { shownCategory = cats.items[row]; fill(); };
    names.picked = [this](int row) { if (isPositiveAndBelow(row, (int)shown.size())) proc.load(proc.presets[(size_t)shown[(size_t)row]]); };
    for (auto* b : { &import, &save, &keep, &exportBank, &wav }) addAndMakeVisible(b);
    import.onClick = [this] { importFile(); };
    save.onClick = [this] { saveFile(false); };
    exportBank.onClick = [this] { saveFile(true); };
    keep.onClick = [this] { askName(); };
    wav.onClick = [this] { loadWav(); };
    const std::vector<std::vector<int>> rows {
      { of::p_wave1, of::p_wave2, of::p_mix, of::p_semi2, of::p_detune, of::p_unison, of::p_spread, of::p_sub, of::p_noise, of::p_fm, of::p_ratio, of::p_fmd },
      { of::p_cut, of::p_res, of::p_env, of::p_fa, of::p_fd, of::p_fs, of::p_fr, of::p_lfor, of::p_lfop, of::p_lfoc },
      { of::p_a, of::p_d, of::p_s, of::p_r, of::p_pe, of::p_pd, of::p_glide, of::p_mono },
      { of::p_drive, of::p_chorus, of::p_dmix, of::p_dtime, of::p_rev, of::p_size, of::p_gain, of::p_layer, of::p_lat, of::p_lcut, of::p_loct } };
    for (auto& row : rows) { knobs.emplace_back(); for (int i : row) { knobs.back().push_back(std::make_unique<Knob>(proc.param(i))); addAndMakeVisible(*knobs.back().back()); } }
    proc.addChangeListener(this);
    shownCategory = proc.category;
    setSize(1040, 640);
    fill();
  }
  ~OmniEditor() override { proc.removeChangeListener(this); setLookAndFeel(nullptr); }

  void paint(Graphics& g) override {
    g.fillAll(Colour(0xff23262d));
    const char* headings[] = { "OSCILLATORS", "FILTER & MOVEMENT", "ENVELOPE & PITCH", "EFFECTS, OUTPUT & SYNTH LAYER (blends under real instruments)" };
    g.setColour(Colour(0xff8fb4ff)); g.setFont(13.f);
    for (int i = 0; i < 4; ++i) g.drawText(headings[i], 384, 50 + i * 134, 500, 18, Justification::centredLeft);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(8);
    auto top = r.removeFromTop(34);
    for (auto* b : { &wav, &exportBank, &keep, &save, &import }) b->setBounds(top.removeFromRight(112).reduced(3));
    title.setBounds(top);
    r.removeFromTop(8);
    cats.box.setBounds(r.removeFromLeft(160)); r.removeFromLeft(4);
    names.box.setBounds(r.removeFromLeft(200));
    for (size_t row = 0; row < knobs.size(); ++row)
      for (size_t i = 0; i < knobs[row].size(); ++i)
        knobs[row][i]->setBounds(380 + (int)i * 54, 68 + (int)row * 134, 54, 100);
  }

private:
  OmniProcessor& proc; LookAndFeel_V4 look; List cats, names; Label title; String shownCategory;
  std::vector<int> shown; std::vector<std::vector<std::unique_ptr<Knob>>> knobs;
  TextButton import { "Import FXP/FXB" }, save { "Save FXP" }, keep { "Keep Sound" }, exportBank { "Export Bank" }, wav { "Load WAV" };
  std::unique_ptr<FileChooser> chooser; std::unique_ptr<AlertWindow> prompt;

  void changeListenerCallback(ChangeBroadcaster*) override { shownCategory = proc.category; fill(); }
  void fill() {
    const ScopedValueSetter<bool> quietCats(cats.refreshing, true), quietNames(names.refreshing, true);
    cats.items.clear(); names.items.clear(); shown.clear();
    for (auto& p : proc.presets) cats.items.addIfNotAlreadyThere(String::fromUTF8(p.category.c_str()));
    if (!cats.items.contains(shownCategory)) shownCategory = cats.items[0];
    int selected = -1;
    for (size_t i = 0; i < proc.presets.size(); ++i) {
      auto& p = proc.presets[i];
      if (String::fromUTF8(p.category.c_str()) != shownCategory) continue;
      const auto n = String::fromUTF8(p.name.c_str());
      if (n == proc.name) selected = names.items.size();
      names.items.add(n); shown.push_back((int)i);
    }
    cats.box.updateContent(); names.box.updateContent();
    cats.box.selectRow(cats.items.indexOf(shownCategory)); names.box.deselectAllRows();
    if (selected >= 0) names.box.selectRow(selected);
    cats.box.repaint(); names.box.repaint();
    title.setText("OmniForge 1.2  |  " + proc.name + (proc.missingSounds ? "  (Sounds folder missing)" : ""), dontSendNotification);
  }
  void tell(const String& message) {
    AlertWindow::showAsync(MessageBoxOptions().withTitle("OmniForge").withMessage(message).withButton("OK").withAssociatedComponent(this), nullptr);
  }
  void open(const String& heading, const String& pattern, int flags, std::function<void(File)> then) {
    chooser = std::make_unique<FileChooser>(heading, File(), pattern);
    chooser->launchAsync(flags, [then](const FileChooser& c) { if (c.getResult() != File()) then(c.getResult()); });
  }
  void importFile() {
    open("Import presets", "*.fxp;*.fxb", FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](File f) {
      std::vector<of::Preset> got; std::string err;
      if (!of::readFx(readBytes(f), got, err)) return tell(err);
      const auto first = got.front();
      if (!proc.addToMySounds(got)) tell("Loaded, but could not be added to My Sounds.");
      auto p = first; p.category = "My Sounds"; proc.load(p);
    });
  }
  void saveFile(bool bank) {
    if (bank && proc.mySounds().empty()) return tell("My Sounds is empty. Use Keep Sound first.");
    const String ext = bank ? ".fxb" : ".fxp";
    open(bank ? "Export My Sounds" : "Save this sound", "*" + ext, FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this, bank, ext](File f) {
      const auto bytes = of::writeFx(bank ? proc.mySounds() : std::vector<of::Preset> { proc.current() }, bank);
      if (!f.withFileExtension(ext).replaceWithData(bytes.data(), bytes.size())) tell("Could not write that file.");
    });
  }
  void askName() {
    prompt = std::make_unique<AlertWindow>("Keep Sound", "Name this sound:", MessageBoxIconType::NoIcon, this);
    prompt->addTextEditor("n", proc.name);
    prompt->addButton("Save", 1); prompt->addButton("Cancel", 0);
    prompt->enterModalState(true, ModalCallbackFunction::create([safe = Component::SafePointer<OmniEditor>(this)](int ok) {
      if (safe == nullptr) return;
      auto n = safe->prompt->getTextEditorContents("n").trim(); safe->prompt->setVisible(false);
      if (ok != 1 || n.isEmpty()) return;
      auto p = safe->proc.current(); p.name = n.toStdString(); p.category = "My Sounds";
      if (!safe->proc.addToMySounds({ p })) return safe->tell("Could not save the sound.");
      safe->proc.load(p);
    }), false);
  }
  void loadWav() {
    open("Load a sample", "*.wav;*.aif;*.aiff;*.flac", FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](File f) {
      if (!proc.setSample(f)) return tell("Could not read that audio file.");
      if ((int)proc.param(of::p_mode).convertFrom0to1(proc.param(of::p_mode).getValue()) != 3) {
        const auto chosen = proc.samplePath;
        for (auto& p : proc.presets) if (p.category == "Sampler") { auto s = p; s.samplePath = chosen.toStdString(); proc.load(s); break; }
      }
      proc.name = f.getFileNameWithoutExtension(); proc.sendChangeMessage();
    });
  }
};

AudioProcessorEditor* OmniProcessor::createEditor() { return new OmniEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OmniProcessor(); }
