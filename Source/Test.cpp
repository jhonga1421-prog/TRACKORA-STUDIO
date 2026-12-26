#include "Plugin.cpp"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char* name) { std::printf("%s %s\n", ok ? "OK   " : "FALLA", name); if (! ok) ++fails; }

static juce::AudioBuffer<float> play(juce::AudioProcessor& p)
{
    p.prepareToPlay(48000.0, 4800);
    juce::AudioBuffer<float> b(2, 4800);
    juce::MidiBuffer m;
    m.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
    p.processBlock(b, m);
    return b;
}
static int crossings(const juce::AudioBuffer<float>& b)
{
    int n = 0;
    for (int i = 1; i < b.getNumSamples(); ++i) n += (b.getSample(0, i - 1) < 0) != (b.getSample(0, i) < 0);
    return n;
}
static float roughness(const juce::AudioBuffer<float>& b)
{
    float d = 0;
    for (int i = 1; i < b.getNumSamples(); ++i) d += std::abs(b.getSample(0, i) - b.getSample(0, i - 1));
    return d / b.getRMSLevel(0, 0, b.getNumSamples());
}
static void set(juce::AudioProcessor& p, int i, float v) { p.getParameters()[i]->setValueNotifyingHost(v); }

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
    auto base = play(*p);
    check(base.getMagnitude(0, 4800) > 0.01f, "Una nota MIDI produce sonido");
    set(*p, 0, 0.0f); check(play(*p).getMagnitude(0, 4800) == 0.0f, "Volumen en cero silencia"); set(*p, 0, 0.5f);
    set(*p, 1, 1.0f); check(crossings(play(*p)) > crossings(base) * 1.5, "Tono +12 sube la altura"); set(*p, 1, 0.5f);
    set(*p, 2, 0.1f); check(roughness(play(*p)) < roughness(base), "Menos brillo quita agudos");
    juce::MemoryBlock d; p->getStateInformation(d);
    set(*p, 2, 1.0f); p->setStateInformation(d.getData(), (int) d.getSize());
    check(std::abs(p->getParameters()[2]->getValue() - 0.1f) < 0.01f, "Guardar y abrir recupera Brillo");
    auto* tk = static_cast<Trackora*>(p.get());
    set(*p, 1, 0.5f); tk->crear(7u);
    const auto a = tk->song; tk->crear(8u);
    check(a.size() > 1000 && a.size() != tk->song.size(), "Cada creacion es distinta");
    juce::File mid = juce::File::getCurrentWorkingDirectory().getChildFile("champeta.mid");
    check(tk->guardarMidi(mid) && mid.getSize() > 1000, "Guarda un archivo MIDI");
    tk->crear(7u); p->prepareToPlay(44100.0, 512); tk->alternar();
    juce::File wav = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "demo.wav");
    wav.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> w(juce::WavAudioFormat().createWriterFor(new juce::FileOutputStream(wav), 44100.0, 2, 16, {}, 0));
    juce::AudioBuffer<float> block(2, 512); juce::MidiBuffer none; float peak = 0;
    for (int i = 0; i < 44100 * 200 / 512; ++i) { p->processBlock(block, none); peak = juce::jmax(peak, block.getMagnitude(0, 512)); w->writeFromAudioSampleBuffer(block, 0, 512); }
    w.reset();
    std::printf("pico %.2f\n", peak);
    check(peak > 0.1f && peak <= 1.0f, "La instrumental suena sin saturar");
    return fails;
}
