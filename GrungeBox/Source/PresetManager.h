#pragma once
#include "PluginParameters.h"
#include <juce_audio_processors/juce_audio_processors.h>

class PresetManager
{
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state)
        : apvts(state)
    {
        presetDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                        .getChildFile("RawAudioDSP")
                        .getChildFile("GrungeBox")
                        .getChildFile("Presets");
        presetDir.createDirectory();
    }

    juce::StringArray getAllPresetNames() const
    {
        juce::StringArray names {
            "1. Seattle Garage (Grunge)",
            "2. 90s Alt-Rock Arena",
            "3. Raw Beatbox Kit",
            "4. Lo-Fi Fuzz Crunch",
            "5. Sub-Heavy Industrial"
        };

        for (auto& f : presetDir.findChildFiles(juce::File::findFiles, false, "*.xml"))
            names.add("User: " + f.getFileNameWithoutExtension());

        return names;
    }

    void loadPresetByIndex(int index)
    {
        if (index < 5)
        {
            applyFactoryPreset(index);
            return;
        }

        auto userFiles = presetDir.findChildFiles(juce::File::findFiles, false, "*.xml");
        const int userIdx = index - 5;
        if (userIdx >= 0 && userIdx < userFiles.size())
        {
            if (auto xml = juce::XmlDocument::parse(userFiles[userIdx]))
                apvts.replaceState(juce::ValueTree::fromXml(*xml));
        }
    }

    juce::String saveUserPreset(const juce::String& name)
    {
        if (name.trim().isEmpty()) return {};
        auto state = apvts.copyState();
        if (auto xml = state.createXml())
        {
            const auto legalName = juce::File::createLegalFileName(name);
            auto file = presetDir.getChildFile(legalName + ".xml");
            xml->writeTo(file);
            return "User: " + legalName;
        }
        return {};
    }

private:
    void setParam(const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(value));
    }

    void applyFactoryPreset(int idx)
    {
        // Сброс базовых значений
        for (int i = 0; i < GrungeParams::NumPads; ++i)
        {
            const auto& m = GrungeParams::Pads[static_cast<size_t>(i)];
            setParam(GrungeParams::padParamId(i, "tune"), 0.0f);
            setParam(GrungeParams::padParamId(i, "decay"), m.defaultDecay);
            setParam(GrungeParams::padParamId(i, "punch"), m.defaultPunch);
            setParam(GrungeParams::padParamId(i, "tone"), m.defaultTone);
            setParam(GrungeParams::padParamId(i, "drive"), m.defaultDrive);
            setParam(GrungeParams::padParamId(i, "blend"), 0.0f);
            setParam(GrungeParams::padParamId(i, "pan"), 0.0f);
            setParam(GrungeParams::padParamId(i, "volume"), 0.0f);
            setParam(GrungeParams::padParamId(i, "mute"), 0.0f);
            setParam(GrungeParams::padParamId(i, "solo"), 0.0f);
        }
        setParam(GrungeParams::Master::SoftClip, 1.0f);
        setParam(GrungeParams::Master::OutputGain, 0.0f);

        using namespace GrungeParams;
        switch (idx)
        {
            case 0: // Seattle Garage (Grunge)
                setParam(padParamId(Kick, "tune"), -2.0f);
                setParam(padParamId(Kick, "drive"), 0.45f);
                setParam(padParamId(Snare, "tune"), -1.5f);
                setParam(padParamId(Snare, "decay"), 0.32f);
                setParam(padParamId(Snare, "drive"), 0.55f);
                setParam(padParamId(OpenHat, "decay"), 0.50f);
                setParam(Master::TransientAttack, 0.35f);
                setParam(Master::TransientSustain, 0.25f);
                setParam(Master::Drive, 0.42f);
                setParam(Master::CompThreshold, -16.0f);
                setParam(Master::CompRatio, 4.5f);
                setParam(Master::CompMakeup, 4.0f);
                break;

            case 1: // 90s Alt-Rock Arena
                setParam(padParamId(Kick, "punch"), 0.85f);
                setParam(padParamId(Snare, "tune"), 2.0f);
                setParam(padParamId(Snare, "decay"), 0.42f);
                setParam(padParamId(Snare, "punch"), 0.80f);
                setParam(padParamId(Tom808, "decay"), 0.55f);
                setParam(padParamId(FxCrash, "decay"), 1.20f);
                setParam(Master::TransientAttack, 0.50f);
                setParam(Master::TransientSustain, 0.30f);
                setParam(Master::Drive, 0.25f);
                setParam(Master::CompThreshold, -14.0f);
                setParam(Master::CompRatio, 3.5f);
                setParam(Master::CompMakeup, 3.0f);
                break;

            case 2: // Raw Beatbox Kit
                setParam(padParamId(Kick, "tune"), 3.0f);
                setParam(padParamId(Kick, "decay"), 0.16f);
                setParam(padParamId(Kick, "punch"), 0.95f);
                setParam(padParamId(Snare, "tune"), 4.5f);
                setParam(padParamId(Snare, "decay"), 0.14f);
                setParam(padParamId(ClosedHat, "decay"), 0.04f);
                setParam(padParamId(RimPerc, "punch"), 0.95f);
                setParam(Master::TransientAttack, 0.70f);
                setParam(Master::TransientSustain, -0.35f);
                setParam(Master::Drive, 0.30f);
                setParam(Master::CompThreshold, -10.0f);
                setParam(Master::CompRatio, 5.0f);
                setParam(Master::CompMakeup, 3.5f);
                break;

            case 3: // Lo-Fi Fuzz Crunch
                for (int i = 0; i < NumPads; ++i)
                {
                    setParam(padParamId(i, "drive"), 0.75f);
                    setParam(padParamId(i, "tone"), 0.35f);
                }
                setParam(Master::TransientAttack, 0.15f);
                setParam(Master::TransientSustain, 0.45f);
                setParam(Master::Drive, 0.78f);
                setParam(Master::CompThreshold, -20.0f);
                setParam(Master::CompRatio, 6.5f);
                setParam(Master::CompMakeup, 6.0f);
                break;

            case 4: // Sub-Heavy Industrial
                setParam(padParamId(Kick, "tune"), -5.0f);
                setParam(padParamId(Kick, "decay"), 0.55f);
                setParam(padParamId(Tom808, "tune"), -6.0f);
                setParam(padParamId(Tom808, "decay"), 0.85f);
                setParam(padParamId(Snare, "tone"), 0.68f);
                setParam(padParamId(Snare, "drive"), 0.80f);
                setParam(Master::TransientAttack, 0.60f);
                setParam(Master::TransientSustain, 0.10f);
                setParam(Master::Drive, 0.60f);
                setParam(Master::CompThreshold, -18.0f);
                setParam(Master::CompRatio, 7.0f);
                setParam(Master::CompMakeup, 5.5f);
                break;
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::File presetDir;
};
