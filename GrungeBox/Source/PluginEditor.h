#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/GrungeLookAndFeel.h"
#include "UI/Visualizers.h"
#include "UI/PadComponent.h"

class GrungeBoxAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit GrungeBoxAudioProcessorEditor(GrungeBoxAudioProcessor&);
    ~GrungeBoxAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectPad(int padIndex);
    void refreshPresetList(const juce::String& selectName = {});

    struct KnobWithLabel
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;

        void init(juce::Component& parent, const juce::String& title, juce::Colour accent)
        {
            slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
            slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
            parent.addAndMakeVisible(slider);

            label.setText(title, juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setColour(juce::Label::textColourId, GrungeTheme::TextMuted);
            label.setFont(juce::Font(juce::FontOptions(11.0f).withStyle("Bold")));
            parent.addAndMakeVisible(label);
        }

        void setBounds(juce::Rectangle<int> area)
        {
            label.setBounds(area.removeFromTop(16));
            slider.setBounds(area);
        }
    };

    GrungeBoxAudioProcessor& processor;
    GrungeLookAndFeel lnf;
    juce::TooltipWindow tooltipWindow { this, 500 };

    // Верхняя панель
    juce::ComboBox presetBox;
    juce::TextButton savePresetBtn { "SAVE" };
    juce::TextButton helpBtn { "?" };
    OscilloscopeComponent oscilloscope;
    StereoLevelMeter levelMeter;

    // Сетка из 8 пэдов
    std::array<std::unique_ptr<PadComponent>, GrungeParams::NumPads> pads;
    int selectedPad = 0;

    // Редактор выбранного пэда
    juce::Label padHeaderLabel;
    juce::TextButton randomizeBtn { "RANDOMIZE" };
    juce::TextButton clearSampleBtn { "CLR SMP" };
    std::array<KnobWithLabel, 8> padKnobs;

    // Мастер-секция
    juce::Label masterHeaderLabel;
    std::array<KnobWithLabel, 7> masterKnobs;
    juce::ToggleButton softClipBtn { "SOFT CLIP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> softClipAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GrungeBoxAudioProcessorEditor)
};
