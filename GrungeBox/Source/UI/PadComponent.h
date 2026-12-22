#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "GrungeLookAndFeel.h"
#include "../PluginProcessor.h"

class PadComponent : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     public juce::SettableTooltipClient
{
public:
    PadComponent(GrungeBoxAudioProcessor& p, int index, std::function<void(int)> onSelectCb)
        : processor(p), padIndex(index), onSelect(std::move(onSelectCb))
    {
        setTooltip("Click: trigger & select | Drop WAV/AIFF: sample layer | Right-click: pad menu");

        muteBtn.setButtonText("M");
        muteBtn.setClickingTogglesState(true);
        addAndMakeVisible(muteBtn);

        soloBtn.setButtonText("S");
        soloBtn.setClickingTogglesState(true);
        addAndMakeVisible(soloBtn);

        muteAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, GrungeParams::padParamId(padIndex, "mute"), muteBtn);
        soloAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, GrungeParams::padParamId(padIndex, "solo"), soloBtn);
    }

    void setSelected(bool sel) { selected = sel; repaint(); }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced(2.0f);
        const float hit = processor.getPadHitLevel(padIndex);

        auto baseCol = GrungeTheme::PanelDark;
        if (dragHover) baseCol = GrungeTheme::NeonCyan.withAlpha(0.22f);
        else if (hit > 0.01f) baseCol = baseCol.interpolatedWith(GrungeTheme::NeonOrange, hit * 0.65f);

        g.setColour(baseCol);
        g.fillRoundedRectangle(b, 8.0f);

        const auto borderCol = selected ? GrungeTheme::NeonCyan
                                        : (hit > 0.05f ? GrungeTheme::NeonOrange : GrungeTheme::PanelBorder);
        g.setColour(borderCol);
        g.drawRoundedRectangle(b, 8.0f, selected ? 2.2f : 1.2f);

        const auto& meta = GrungeParams::Pads[static_cast<size_t>(padIndex)];

        // Нота FL Studio
        g.setColour(GrungeTheme::TextMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText(meta.noteLabel, b.reduced(8.0f, 6.0f), juce::Justification::topRight);

        // Название пэда
        g.setColour(GrungeTheme::TextLight);
        g.setFont(juce::Font(juce::FontOptions(13.5f).withStyle("Bold")));
        g.drawText(meta.name, b.reduced(8.0f, 6.0f), juce::Justification::topLeft);

        // Имя загруженного сэмпла (или подсказка Drop WAV)
        const auto smpName = processor.getSampleName(padIndex);
        g.setColour(smpName.isNotEmpty() ? GrungeTheme::NeonCyan : GrungeTheme::TextMuted.withAlpha(0.6f));
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(smpName.isNotEmpty() ? smpName : "Drop WAV/AIFF",
                   b.reduced(8.0f, 26.0f), juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto bottom = getLocalBounds().reduced(8).removeFromBottom(20);
        muteBtn.setBounds(bottom.removeFromLeft(24));
        bottom.removeFromLeft(4);
        soloBtn.setBounds(bottom.removeFromLeft(24));
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (onSelect) onSelect(padIndex);

        if (e.mods.isLeftButtonDown())
        {
            // Velocity зависит от вертикальной позиции клика
            const float vel = juce::jlimit(0.25f, 1.0f, 1.0f - (static_cast<float>(e.y) / static_cast<float>(getHeight())) * 0.5f);
            processor.triggerPadFromUI(padIndex, vel);
        }
        else
        {
            showPadMenu();
        }
    }

    bool isInterestedInFileDrag(const juce::StringArray& files) override
    {
        for (const auto& f : files)
            if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") || f.endsWithIgnoreCase(".aiff"))
                return true;
        return false;
    }

    void fileDragEnter(const juce::StringArray&, int, int) override { dragHover = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dragHover = false; repaint(); }

    void filesDropped(const juce::StringArray& files, int, int) override
    {
        dragHover = false;
        if (!files.isEmpty())
        {
            processor.loadSampleForPad(padIndex, juce::File(files[0]));
            if (onSelect) onSelect(padIndex);
            processor.triggerPadFromUI(padIndex, 0.9f);
        }
        repaint();
    }

    void showPadMenu()
    {
        const auto& meta = GrungeParams::Pads[static_cast<size_t>(padIndex)];

        juce::PopupMenu m;
        m.addItem(1, "Load Sample...");
        m.addItem(2, "Clear Sample", processor.getSampleName(padIndex).isNotEmpty());
        m.addItem(3, "Randomize Sound");
        m.addSeparator();
        m.addItem(4, juce::String("MIDI note: ") + meta.noteLabel, false);

        juce::Component::SafePointer<PadComponent> safeThis(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
                        [safeThis](int result) { if (safeThis != nullptr) safeThis->handleMenuResult(result); });
    }

    void handleMenuResult(int result)
    {
        switch (result)
        {
            case 1:
            {
                fileChooser = std::make_unique<juce::FileChooser>(
                    "Load sample for " + juce::String(GrungeParams::Pads[static_cast<size_t>(padIndex)].name),
                    juce::File(), "*.wav;*.aif;*.aiff;*.flac");

                juce::Component::SafePointer<PadComponent> safeThis(this);
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [safeThis](const juce::FileChooser& fc)
                    {
                        if (safeThis == nullptr) return;
                        const auto f = fc.getResult();
                        if (f.existsAsFile())
                        {
                            safeThis->processor.loadSampleForPad(safeThis->padIndex, f);
                            if (safeThis->onSelect) safeThis->onSelect(safeThis->padIndex);
                            safeThis->processor.triggerPadFromUI(safeThis->padIndex, 0.9f);
                            safeThis->repaint();
                        }
                    });
                break;
            }
            case 2:
                processor.clearSampleForPad(padIndex);
                repaint();
                break;
            case 3:
                processor.randomizePad(padIndex);
                processor.triggerPadFromUI(padIndex, 0.9f);
                break;
            default:
                break;
        }
    }

private:
    GrungeBoxAudioProcessor& processor;
    int padIndex;
    bool selected = false;
    bool dragHover = false;
    std::function<void(int)> onSelect;

    juce::TextButton muteBtn, soloBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttach, soloAttach;
    std::unique_ptr<juce::FileChooser> fileChooser;
};
