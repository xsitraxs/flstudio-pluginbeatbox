#include "PluginEditor.h"

GrungeBoxAudioProcessorEditor::GrungeBoxAudioProcessorEditor(GrungeBoxAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), oscilloscope(p)
{
    setLookAndFeel(&lnf);
    setResizable(true, true);
    setResizeLimits(840, 520, 1600, 1000);
    setSize(980, 600);

    // Верхняя панель: пресеты, осциллограф, VU-метр
    addAndMakeVisible(presetBox);
    refreshPresetList();
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0) processor.presetManager.loadPresetByIndex(idx);
    };

    addAndMakeVisible(savePresetBtn);
    savePresetBtn.setTooltip("Save the current sound as a user preset");
    savePresetBtn.onClick = [this]
    {
        auto* aw = new juce::AlertWindow("Save Preset", "Enter preset name:", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor("name", "My Grunge Kit");
        aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        aw->enterModalState(true, juce::ModalCallbackFunction::create(
            [safeThis = juce::Component::SafePointer<GrungeBoxAudioProcessorEditor>(this), aw](int result)
            {
                if (result == 1 && safeThis != nullptr)
                {
                    const auto savedName = safeThis->processor.presetManager.saveUserPreset(aw->getTextEditorContents("name"));
                    safeThis->refreshPresetList(savedName);
                }
                delete aw;
            }));
    };

    addAndMakeVisible(helpBtn);
    helpBtn.setTooltip("Quick manual");
    helpBtn.onClick = [this]
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
            "GrungeBox - quick manual",
            "TRIGGER:  click a pad (velocity = click height)\n"
            "MIDI:     notes C5..G5 in FL Piano Roll (internal 60..67)\n"
            "CHOKE:    Closed Hat (D#5) mutes Open Hat (E5)\n"
            "LAYERS:   drop WAV/AIFF on a pad, then Blend: Synth <-> Sample\n"
            "          (right-click a pad for Load / Clear / Randomize menu)\n"
            "TONE:     left = Low-Pass, middle = flat, right = High-Pass\n"
            "MULTI-OUT: gear icon -> VST Wrapper Settings -> Processing\n"
            "          -> Auto map outputs (Kick / Snare / Hats / Perc & FX)\n"
            "PRESETS:  5 factory kits + your own via SAVE button",
            "OK", this);
    };

    addAndMakeVisible(oscilloscope);
    addAndMakeVisible(levelMeter);

    // 8 интерактивных пэдов
    for (int i = 0; i < GrungeParams::NumPads; ++i)
    {
        pads[static_cast<size_t>(i)] = std::make_unique<PadComponent>(processor, i, [this](int idx) { selectPad(idx); });
        addAndMakeVisible(*pads[static_cast<size_t>(i)]);
    }

    // Редактор выбранного пэда
    padHeaderLabel.setColour(juce::Label::textColourId, GrungeTheme::NeonCyan);
    padHeaderLabel.setFont(juce::Font(juce::FontOptions(14.0f).withStyle("Bold")));
    addAndMakeVisible(padHeaderLabel);

    addAndMakeVisible(randomizeBtn);
    randomizeBtn.onClick = [this]
    {
        processor.randomizePad(selectedPad);
        processor.triggerPadFromUI(selectedPad, 0.9f);
    };

    addAndMakeVisible(clearSampleBtn);
    clearSampleBtn.onClick = [this]
    {
        processor.clearSampleForPad(selectedPad);
        pads[static_cast<size_t>(selectedPad)]->repaint();
    };

    const char* padKnobNames[8] = { "TUNE", "DECAY", "PUNCH", "TONE", "DRIVE", "BLEND", "PAN", "VOL" };
    for (int i = 0; i < 8; ++i)
        padKnobs[static_cast<size_t>(i)].init(*this, padKnobNames[i],
                                              (i == 4) ? GrungeTheme::NeonOrange : GrungeTheme::NeonCyan);

    // Мастер-секция
    masterHeaderLabel.setText("MASTER BUS", juce::dontSendNotification);
    masterHeaderLabel.setColour(juce::Label::textColourId, GrungeTheme::NeonOrange);
    masterHeaderLabel.setFont(juce::Font(juce::FontOptions(14.0f).withStyle("Bold")));
    addAndMakeVisible(masterHeaderLabel);

    struct MasterSpec { const char* name; const char* id; juce::Colour col; };
    const MasterSpec mSpecs[7] = {
        { "ATTACK",  GrungeParams::Master::TransientAttack,  GrungeTheme::NeonCyan },
        { "SUSTAIN", GrungeParams::Master::TransientSustain, GrungeTheme::NeonCyan },
        { "SATURATE",GrungeParams::Master::Drive,            GrungeTheme::NeonOrange },
        { "THRESH",  GrungeParams::Master::CompThreshold,    GrungeTheme::NeonMagenta },
        { "RATIO",   GrungeParams::Master::CompRatio,        GrungeTheme::NeonMagenta },
        { "MAKEUP",  GrungeParams::Master::CompMakeup,       GrungeTheme::NeonMagenta },
        { "OUT dB",  GrungeParams::Master::OutputGain,       GrungeTheme::NeonCyan }
    };

    for (int i = 0; i < 7; ++i)
    {
        masterKnobs[static_cast<size_t>(i)].init(*this, mSpecs[i].name, mSpecs[i].col);
        masterKnobs[static_cast<size_t>(i)].attach =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.apvts, mSpecs[i].id, masterKnobs[static_cast<size_t>(i)].slider);
    }

    addAndMakeVisible(softClipBtn);
    softClipBtn.setTooltip("Soft clipper protects the output from digital clipping");
    softClipAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.apvts, GrungeParams::Master::SoftClip, softClipBtn);

    // Тултипы ручек
    const char* padKnobTooltips[8] = {
        "Pitch offset in semitones (-24..+24)",
        "Decay time of the body / tail",
        "Attack punch and pitch-sweep amount",
        "Tone: left = Low-Pass, right = High-Pass",
        "Per-pad saturation (grunge drive)",
        "0% = synth body, 100% = loaded sample",
        "Stereo pan (-100% .. +100%)",
        "Pad level (-36 .. +6 dB)"
    };
    for (int i = 0; i < 8; ++i)
        padKnobs[static_cast<size_t>(i)].slider.setTooltip(padKnobTooltips[i]);

    const char* masterKnobTooltips[7] = {
        "Transient shaper: boost attack (+) or soften it (-)",
        "Transient shaper: boost sustain (+) or cut it (-)",
        "Analog-style master saturation",
        "Glue compressor threshold",
        "Glue compressor ratio",
        "Glue compressor make-up gain",
        "Master output level"
    };
    for (int i = 0; i < 7; ++i)
        masterKnobs[static_cast<size_t>(i)].slider.setTooltip(masterKnobTooltips[i]);

    presetBox.setTooltip("Factory & user presets");
    randomizeBtn.setTooltip("Randomize the selected pad sound");
    clearSampleBtn.setTooltip("Unload the sample from the selected pad");

    selectPad(0);
    startTimerHz(30);
}

GrungeBoxAudioProcessorEditor::~GrungeBoxAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void GrungeBoxAudioProcessorEditor::refreshPresetList(const juce::String& selectName)
{
    presetBox.clear(juce::dontSendNotification);
    presetBox.addItemList(processor.presetManager.getAllPresetNames(), 1);

    int selectIndex = 0;
    if (selectName.isNotEmpty())
    {
        for (int i = 0; i < presetBox.getNumItems(); ++i)
        {
            if (presetBox.getItemText(i) == selectName)
            {
                selectIndex = i;
                break;
            }
        }
    }

    presetBox.setSelectedItemIndex(selectIndex, juce::dontSendNotification);
}

void GrungeBoxAudioProcessorEditor::selectPad(int padIndex)
{
    selectedPad = padIndex;
    for (int i = 0; i < GrungeParams::NumPads; ++i)
        pads[static_cast<size_t>(i)]->setSelected(i == selectedPad);

    const auto& meta = GrungeParams::Pads[static_cast<size_t>(selectedPad)];
    padHeaderLabel.setText(juce::String("PAD: ") + meta.name + " (" + meta.noteLabel + ")", juce::dontSendNotification);

    const char* suffixes[8] = { "tune", "decay", "punch", "tone", "drive", "blend", "pan", "volume" };
    for (int i = 0; i < 8; ++i)
    {
        padKnobs[static_cast<size_t>(i)].attach.reset();
        padKnobs[static_cast<size_t>(i)].attach =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.apvts, GrungeParams::padParamId(selectedPad, suffixes[i]),
                padKnobs[static_cast<size_t>(i)].slider);
    }
}

void GrungeBoxAudioProcessorEditor::timerCallback()
{
    levelMeter.setLevels(processor.getMasterPeakL(), processor.getMasterPeakR(), processor.getGainReductionDb());
    oscilloscope.repaint();
    levelMeter.repaint();
    for (auto& pad : pads)
        pad->repaint();
}

void GrungeBoxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(GrungeTheme::BgDark);

    // Заголовок логотипа
    g.setColour(GrungeTheme::TextLight);
    g.setFont(juce::Font(juce::FontOptions(22.0f).withStyle("Bold")));
    g.drawText("GRUNGEBOX", 16, 14, 170, 28, juce::Justification::centredLeft);

    g.setColour(GrungeTheme::NeonOrange);
    g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    g.drawText("HYBRID DRUM SYNTH // MULTI-OUT", 16, 40, 220, 16, juce::Justification::centredLeft);

    g.setColour(GrungeTheme::TextMuted);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText("v1.0.0", 188, 18, 56, 16, juce::Justification::centredLeft);
}

void GrungeBoxAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(14);

    // Верхняя строка: Лого/Пресеты + Осциллограф
    auto topBar = area.removeFromTop(76);
    auto leftTop = topBar.removeFromLeft(250);
    leftTop.removeFromTop(46);
    presetBox.setBounds(leftTop.removeFromLeft(150));
    leftTop.removeFromLeft(6);
    savePresetBtn.setBounds(leftTop.removeFromLeft(58));
    leftTop.removeFromLeft(4);
    helpBtn.setBounds(leftTop.removeFromLeft(26));

    topBar.removeFromLeft(14);
    oscilloscope.setBounds(topBar);

    area.removeFromTop(14);

    // Правая колонка: VU/GR-метр + Мастер-секция
    auto rightSection = area.removeFromRight(290);
    levelMeter.setBounds(rightSection.removeFromRight(64));
    rightSection.removeFromRight(10);

    auto masterArea = rightSection;
    masterHeaderLabel.setBounds(masterArea.removeFromTop(24));
    softClipBtn.setBounds(masterArea.removeFromBottom(28));

    const int mCols = 2, mRows = 4;
    const int mCellW = masterArea.getWidth() / mCols;
    const int mCellH = masterArea.getHeight() / mRows;
    for (int i = 0; i < 7; ++i)
    {
        const int col = i % mCols;
        const int row = i / mCols;
        masterKnobs[static_cast<size_t>(i)].setBounds(
            juce::Rectangle<int>(masterArea.getX() + col * mCellW,
                                 masterArea.getY() + row * mCellH, mCellW, mCellH).reduced(4));
    }

    area.removeFromRight(14);

    // Левая/центральная часть: сверху 8 пэдов (4x2), снизу редактор выбранного пэда
    auto padGrid = area.removeFromTop(area.getHeight() * 52 / 100);
    const int pCols = 4, pRows = 2;
    const int pW = padGrid.getWidth() / pCols;
    const int pH = padGrid.getHeight() / pRows;

    for (int i = 0; i < GrungeParams::NumPads; ++i)
    {
        const int col = i % pCols;
        const int row = i / pCols;
        pads[static_cast<size_t>(i)]->setBounds(
            juce::Rectangle<int>(padGrid.getX() + col * pW,
                                 padGrid.getY() + row * pH, pW, pH).reduced(3));
    }

    area.removeFromTop(12);

    // Панель редактирования выбранного пэда
    auto editorTop = area.removeFromTop(26);
    padHeaderLabel.setBounds(editorTop.removeFromLeft(220));
    randomizeBtn.setBounds(editorTop.removeFromRight(96));
    editorTop.removeFromRight(6);
    clearSampleBtn.setBounds(editorTop.removeFromRight(80));

    area.removeFromTop(6);
    const int kCols = 4, kRows = 2;
    const int kW = area.getWidth() / kCols;
    const int kH = area.getHeight() / kRows;

    for (int i = 0; i < 8; ++i)
    {
        const int col = i % kCols;
        const int row = i / kCols;
        padKnobs[static_cast<size_t>(i)].setBounds(
            juce::Rectangle<int>(area.getX() + col * kW,
                                 area.getY() + row * kH, kW, kH).reduced(4));
    }
}
