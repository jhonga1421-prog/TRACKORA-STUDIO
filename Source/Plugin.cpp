#include "Editor.h"

struct Voz
{
    int inst = -1, note = 0, len = 0, age = 0, pos = 0;
    float vel = 0; double phase = 0;
    std::vector<float> ks = std::vector<float>(8192);
    int ksLen = 1; unsigned noise = 1;
};

class Trackora : public juce::AudioProcessor, public TrackoraControl
{
public:
    Trackora() : AudioProcessor(BusesProperties().withOutput("Salida", juce::AudioChannelSet::stereo(), true))
    {
        addParameter(volume = new juce::AudioParameterFloat(juce::ParameterID{"volume", 1}, "Volumen", 0.0f, 1.0f, 0.6f));
        addParameter(tono = new juce::AudioParameterInt(juce::ParameterID{"tono", 1}, "Tono (semitonos)", -12, 12, 0));
        addParameter(brillo = new juce::AudioParameterFloat(juce::ParameterID{"brillo", 1}, "Brillo", 0.0f, 1.0f, 0.7f));
    }
    // --- control desde la interfaz ---
    void crear(unsigned s) override
    {
        auto nueva = componer(s);
        { const juce::SpinLock::ScopedLockType l(lock); song.swap(nueva); seed = s; beat = 0; }
    }
    void crear() override { crear((unsigned) juce::Random::getSystemRandom().nextInt(1000000) + 1); }
    bool alternar() override { if (song.empty()) return false; const bool p = ! playing.load(); if (p) rewind = true; playing = p; return p; }
    bool guardarMidi(const juce::File& file) override
    {
        if (song.empty()) return false;
        const char* names[] = { "Bombo", "Caja", "Shaker", "Conga", "Bajo", "Guitarra", "Respuesta" };
        juce::MidiFile mf; mf.setTicksPerQuarterNote(960);
        juce::MidiMessageSequence tempo; tempo.addEvent(juce::MidiMessage::tempoMetaEvent(555556)); mf.addTrack(tempo);
        for (int i = 0; i < 7; ++i)
        {
            juce::MidiMessageSequence t; t.addEvent(juce::MidiMessage::textMetaEvent(3, names[i]));
            const int ch = i < 4 ? 10 : i - 2;
            for (auto& e : song)
                if (e.inst == i)
                {
                    const int n = e.note + (i >= 4 ? tono->get() : 0);
                    t.addEvent(juce::MidiMessage::noteOn(ch, n, e.vel), e.beat * 960);
                    t.addEvent(juce::MidiMessage::noteOff(ch, n), (e.beat + juce::jmin(e.len, 0.24)) * 960);
                }
            t.sort(); t.updateMatchedPairs(); mf.addTrack(t);
        }
        file.deleteFile(); juce::FileOutputStream out(file);
        return out.openedOk() && mf.writeTo(out);
    }
    // --- audio ---
    void prepareToPlay(double sr, int) override { rate = sr; keys.reset(); for (auto& v : voces) v.inst = -1; }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        buf.clear();
        const int n = buf.getNumSamples();
        keys.processNextMidiBuffer(midi, 0, n, true);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) start(Guitarra, m.getNoteNumber(), m.getFloatVelocity(), 1.0);
        }
        const juce::SpinLock::ScopedTryLockType l(lock);
        if (l.isLocked())
        {
            double bpm = 108.0; bool host = false;
            if (rewind.exchange(false)) beat = 0;
            if (auto* ph = getPlayHead())
                if (auto p = ph->getPosition())
                    if (p->getIsPlaying() && p->getPpqPosition()) { host = true; beat = *p->getPpqPosition(); bpm = p->getBpm().orFallback(108.0); }
            if (host || playing.load())
            {
                const double end = beat + n * bpm / (60.0 * rate);
                auto it = std::lower_bound(song.begin(), song.end(), beat, [](const Ev& e, double b) { return e.beat < b; });
                for (; it != song.end() && it->beat < end; ++it)
                    start(it->inst, it->note, it->vel, it->len * 60.0 / bpm);
                beat = end;
                if (! host && ! song.empty() && beat > song.back().beat + 4) playing = false;
            }
        }
        for (auto& v : voces) render(v, buf);
    }
    juce::AudioProcessorEditor* createEditor() override { return new Editor(*this, keys, *this); }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Trackora Studio"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override
    {
        juce::MemoryOutputStream out(d, false);
        out.writeFloat(volume->get()); out.writeInt(tono->get()); out.writeFloat(brillo->get()); out.writeInt((int) seed);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (size < 16) return;
        juce::MemoryInputStream in(data, (size_t) size, false);
        *volume = in.readFloat(); *tono = in.readInt(); *brillo = in.readFloat();
        if (auto s = (unsigned) in.readInt()) crear(s);
    }
    std::vector<Ev> song;
private:
    void start(int inst, int note, float vel, double seconds)
    {
        Voz* v = &voces[0];
        for (auto& c : voces) { if (c.inst < 0) { v = &c; break; } if (c.age > v->age) v = &c; }
        v->inst = inst; v->vel = vel; v->age = 0; v->phase = 0; v->pos = 0; v->noise = 22222u + (unsigned) note;
        v->note = note + (inst >= Bajo ? tono->get() : 0);
        v->len = (int) (seconds * rate);
        if (inst >= Guitarra) // cuerda pulsada (Karplus-Strong)
        {
            const double hz = juce::MidiMessage::getMidiNoteInHertz(v->note);
            v->ksLen = juce::jlimit(2, 8191, (int) (rate / hz));
            const float b = brillo->get();
            for (int k = 0; k < v->ksLen; ++k)
            {
                const double x = juce::MathConstants<double>::twoPi * k / v->ksLen;
                v->ks[(size_t) k] = (float) (std::sin(x) + b * (0.6 * std::sin(2 * x) + 0.5 * std::sin(3 * x) + 0.4 * std::sin(5 * x) + 0.3 * std::sin(8 * x))) * 0.5f;
            }
        }
    }
    void render(Voz& v, juce::AudioBuffer<float>& buf)
    {
        if (v.inst < 0) return;
        const float gains[] = { 0.55f, 0.18f, 0.07f, 0.22f, 0.35f, 0.3f, 0.2f };
        const float pans[] = { 0.5f, 0.45f, 0.75f, 0.3f, 0.5f, 0.35f, 0.7f };
        const double hz = juce::MidiMessage::getMidiNoteInHertz(v.note);
        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            const double t = v.age / rate;
            v.noise = v.noise * 1664525u + 1013904223u;
            const float ruido = (float) (v.noise >> 16) / 32768.0f - 1.0f;
            float x = 0;
            auto osc = [&](double f) { v.phase += juce::MathConstants<double>::twoPi * f / rate; return (float) std::sin(v.phase); };
            if (v.inst == Bombo)       x = osc(48 + 90 * std::exp(-t * 30)) * (float) std::exp(-t * 9);
            else if (v.inst == Caja)   x = (ruido * 0.6f + osc(420)) * (float) std::exp(-t * 35);
            else if (v.inst == Shaker) x = ruido * (float) std::exp(-t * 60);
            else if (v.inst == Conga)  x = osc(v.note == 62 ? 290 : 210) * (float) std::exp(-t * 14);
            else if (v.inst == Bajo)   x = (osc(hz) + 0.25f * (float) std::sin(2 * v.phase)) * (float) std::exp(-t * 3);
            else
            {
                const int next = (v.pos + 1) % v.ksLen;
                x = v.ks[(size_t) v.pos];
                v.ks[(size_t) v.pos] = 0.497f * (x + v.ks[(size_t) next]);
                v.pos = next;
            }
            x *= v.vel * gains[v.inst] * volume->get() * juce::jlimit(0.0f, 1.0f, (float) (v.len - v.age) / 200.0f) * juce::jmin(1.0f, v.age / 40.0f);
            const float pan = pans[v.inst];
            buf.addSample(0, i, x * (1 - pan) * 1.4f);
            if (buf.getNumChannels() > 1) buf.addSample(1, i, x * pan * 1.4f);
            if (++v.age >= v.len) { v.inst = -1; return; }
        }
    }
    Voz voces[48];
    juce::SpinLock lock;
    std::atomic<bool> playing { false }, rewind { false };
    double rate = 44100.0, beat = 0.0;
    unsigned seed = 0;
    juce::AudioParameterFloat* volume = nullptr;
    juce::AudioParameterInt* tono = nullptr;
    juce::AudioParameterFloat* brillo = nullptr;
    juce::MidiKeyboardState keys;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Trackora(); }
