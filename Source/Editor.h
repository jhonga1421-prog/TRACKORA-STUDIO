#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Interfaz etapa 2. Las pestañas sin funcion quedan desactivadas a proposito.
class Editor : public juce::AudioProcessorEditor
{
public:
    Editor(juce::AudioProcessor& p, juce::MidiKeyboardState& keys)
        : AudioProcessorEditor(p), keyboard(keys, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        const juce::Colour violet(0xff7b2ff7), graphite(0xff1b1b22);
        look.setColour(juce::Slider::rotarySliderFillColourId, violet);
        look.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        look.setColour(juce::TextButton::buttonColourId, graphite);
        look.setColour(juce::TextButton::buttonOnColourId, violet);
        setLookAndFeel(&look);

        const char* names[] = { "Proyecto", "G\xc3\xa9neros", "Instrumentos", "Arreglo", "Melod\xc3\xad" "a", "Mezcla", "Exportar", "Configuraci\xc3\xb3n" };
        for (int i = 0; i < 8; ++i)
        {
            tabs[i].setButtonText(juce::String::fromUTF8(names[i]));
            tabs[i].setEnabled(i == 0);
            tabs[i].setToggleState(i == 0, juce::dontSendNotification);
            tabs[i].setTooltip(i == 0 ? "" : "Pendiente de desarrollo");
            addAndMakeVisible(tabs[i]);
        }
        int i = 0;
        for (auto* param : p.getParameters())
        {
            if (i >= 3) break;
            auto& ranged = *static_cast<juce::RangedAudioParameter*>(param);
            knobs[i].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knobs[i].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
            addAndMakeVisible(knobs[i]);
            links[i] = std::make_unique<juce::SliderParameterAttachment>(ranged, knobs[i]);
            labels[i].setText(ranged.getName(32), juce::dontSendNotification);
            labels[i].setJustificationType(juce::Justification::centred);
            addAndMakeVisible(labels[i]);
            ++i;
        }
        addAndMakeVisible(keyboard);
        setResizable(true, true);
        setResizeLimits(800, 450, 1672, 941);
        setSize(1100, 620);
    }
    ~Editor() override { setLookAndFeel(nullptr); }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff0d0d12));
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(34.0f, juce::Font::bold | juce::Font::italic)));
        g.drawText("TRACKORA STUDIO", 20, 10, getWidth() - 40, 44, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xffb388ff));
        g.setFont(juce::Font(juce::FontOptions(15.0f)));
        g.drawText(juce::String::fromUTF8("Crea sin l\xc3\xadmites"), 20, 10, getWidth() - 40, 44, juce::Justification::centredRight);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(12);
        r.removeFromTop(48);
        auto bar = r.removeFromTop(44);
        const int w = bar.getWidth() / 8;
        for (auto& t : tabs) t.setBounds(bar.removeFromLeft(w).reduced(3));
        keyboard.setBounds(r.removeFromBottom(120));
        auto area = r.withSizeKeepingCentre(540, 190);
        for (int i = 0; i < 3; ++i)
        {
            auto c = area.removeFromLeft(180);
            labels[i].setBounds(c.removeFromBottom(24));
            knobs[i].setBounds(c);
        }
    }
private:
    juce::LookAndFeel_V4 look;
    juce::TooltipWindow tips { this };
    juce::TextButton tabs[8];
    juce::Slider knobs[3];
    juce::Label labels[3];
    std::unique_ptr<juce::SliderParameterAttachment> links[3];
    juce::MidiKeyboardComponent keyboard;
};
