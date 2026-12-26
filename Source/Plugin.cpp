// Etapa 1: VST3 minimo. Toca un tono senoidal por MIDI para comprobar la carga y el audio.
#include <juce_audio_utils/juce_audio_utils.h>

class Trackora : public juce::AudioProcessor
{
public:
    Trackora() : AudioProcessor(BusesProperties().withOutput("Salida", juce::AudioChannelSet::stereo(), true))
    {
        addParameter(volume = new juce::AudioParameterFloat(juce::ParameterID{"volume", 1}, "Volumen", 0.0f, 1.0f, 0.5f));
    }
    void prepareToPlay(double sr, int) override { rate = sr; env.setSampleRate(sr); env.reset(); }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        buf.clear();
        int pos = 0;
        for (const auto meta : midi)
        {
            render(buf, pos, meta.samplePosition);
            pos = meta.samplePosition;
            const auto m = meta.getMessage();
            if (m.isNoteOn()) { note = m.getNoteNumber(); step = juce::MathConstants<double>::twoPi * juce::MidiMessage::getMidiNoteInHertz(note) / rate; env.noteOn(); }
            else if (m.isNoteOff() && m.getNoteNumber() == note) env.noteOff();
        }
        render(buf, pos, buf.getNumSamples());
    }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }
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
    void getStateInformation(juce::MemoryBlock& d) override { juce::MemoryOutputStream(d, false).writeFloat(volume->get()); }
    void setStateInformation(const void* data, int size) override
    {
        if (size >= 4) *volume = juce::MemoryInputStream(data, (size_t) size, false).readFloat();
    }
private:
    void render(juce::AudioBuffer<float>& buf, int from, int to)
    {
        for (int i = from; i < to; ++i)
        {
            const float s = (float) std::sin(phase) * env.getNextSample() * volume->get() * 0.3f;
            phase = std::fmod(phase + step, juce::MathConstants<double>::twoPi);
            for (int ch = 0; ch < buf.getNumChannels(); ++ch) buf.setSample(ch, i, s);
        }
    }
    juce::AudioParameterFloat* volume = nullptr;
    juce::ADSR env;
    double rate = 44100.0, phase = 0.0, step = 0.0;
    int note = -1;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Trackora(); }
