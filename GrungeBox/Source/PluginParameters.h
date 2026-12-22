#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace GrungeParams
{
    static constexpr int NumPads = 8;
    static constexpr int BaseMidiNote = 60; // C3 (в FL Studio Piano Roll это C5)

    enum PadIndex
    {
        Kick = 0,
        Snare,
        Clap,
        ClosedHat,
        OpenHat,
        RimPerc,
        Tom808,
        FxCrash
    };

    struct PadMeta
    {
        const char* name;
        const char* noteLabel; // Отображение в терминологии FL Studio
        int outputBusIndex;    // 1: Kick, 2: Snare, 3: Hats, 4: Perc/FX
        float defaultDecay;
        float defaultPunch;
        float defaultTone;
        float defaultDrive;
    };

    inline constexpr std::array<PadMeta, NumPads> Pads {{
        { "KICK",       "C5",  1, 0.32f, 0.72f, 0.42f, 0.28f },
        { "SNARE",      "C#5", 2, 0.24f, 0.65f, 0.56f, 0.35f },
        { "CLAP",       "D5",  4, 0.22f, 0.55f, 0.62f, 0.25f },
        { "CLOSED HAT", "D#5", 3, 0.06f, 0.40f, 0.78f, 0.15f },
        { "OPEN HAT",   "E5",  3, 0.38f, 0.35f, 0.80f, 0.18f },
        { "RIM / PERC", "F5",  4, 0.12f, 0.80f, 0.60f, 0.30f },
        { "TOM / 808",  "F#5", 4, 0.45f, 0.60f, 0.38f, 0.32f },
        { "FX / CRASH", "G5",  4, 0.85f, 0.30f, 0.72f, 0.40f }
    }};

    inline juce::String padParamId(int pad, const char* suffix)
    {
        return "pad_" + juce::String(pad) + "_" + suffix;
    }

    // Идентификаторы мастер-секции
    namespace Master
    {
        static constexpr const char* TransientAttack  = "master_trans_atk";
        static constexpr const char* TransientSustain = "master_trans_sus";
        static constexpr const char* Drive            = "master_drive";
        static constexpr const char* CompThreshold    = "master_comp_thresh";
        static constexpr const char* CompRatio        = "master_comp_ratio";
        static constexpr const char* CompMakeup       = "master_comp_makeup";
        static constexpr const char* SoftClip         = "master_soft_clip";
        static constexpr const char* OutputGain       = "master_output_gain";
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        for (int i = 0; i < NumPads; ++i)
        {
            const auto prefix = juce::String(Pads[static_cast<size_t>(i)].name) + " ";
            const auto& meta = Pads[static_cast<size_t>(i)];

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "tune"), 1 }, prefix + "Tune",
                juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "decay"), 1 }, prefix + "Decay",
                juce::NormalisableRange<float>(0.02f, 1.50f, 0.001f, 0.45f), meta.defaultDecay));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "punch"), 1 }, prefix + "Punch",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), meta.defaultPunch));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "tone"), 1 }, prefix + "Tone",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), meta.defaultTone));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "drive"), 1 }, prefix + "Drive",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), meta.defaultDrive));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "blend"), 1 }, prefix + "Layer Blend",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "pan"), 1 }, prefix + "Pan",
                juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ padParamId(i, "volume"), 1 }, prefix + "Volume",
                juce::NormalisableRange<float>(-36.0f, 6.0f, 0.1f), 0.0f));

            params.push_back(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID{ padParamId(i, "mute"), 1 }, prefix + "Mute", false));

            params.push_back(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID{ padParamId(i, "solo"), 1 }, prefix + "Solo", false));
        }

        // Мастер-секция
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::TransientAttack, 1 }, "Master Attack",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.25f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::TransientSustain, 1 }, "Master Sustain",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::Drive, 1 }, "Master Saturator",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.25f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::CompThreshold, 1 }, "Glue Threshold",
            juce::NormalisableRange<float>(-36.0f, 0.0f, 0.1f), -12.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::CompRatio, 1 }, "Glue Ratio",
            juce::NormalisableRange<float>(1.0f, 10.0f, 0.1f), 3.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::CompMakeup, 1 }, "Glue Makeup",
            juce::NormalisableRange<float>(0.0f, 18.0f, 0.1f), 2.5f));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ Master::SoftClip, 1 }, "Soft Clipper", true));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ Master::OutputGain, 1 }, "Master Out",
            juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f));

        return { params.begin(), params.end() };
    }
}
