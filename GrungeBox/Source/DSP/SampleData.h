#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

struct SampleData
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::String name;
};
