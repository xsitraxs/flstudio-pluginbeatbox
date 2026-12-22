#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginParameters.h"
#include "PresetManager.h"
#include "DSP/DrumPadVoice.h"
#include "DSP/MasterBusDSP.h"
#include <array>
#include <atomic>
#include <vector>

class GrungeBoxAudioProcessor : public juce::AudioProcessor
{
public:
    GrungeBoxAudioProcessor();
    ~GrungeBoxAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Взаимодействие с UI (потокобезопасно)
    void triggerPadFromUI(int padIndex, float velocity = 0.9f) noexcept;
    bool loadSampleForPad(int padIndex, const juce::File& file);
    void clearSampleForPad(int padIndex);
    juce::String getSampleName(int padIndex) const;
    void randomizePad(int padIndex);

    float getPadHitLevel(int padIndex) const noexcept;
    float getMasterPeakL() const noexcept { return peakL.load(std::memory_order_relaxed); }
    float getMasterPeakR() const noexcept { return peakR.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return masterDSP.getGainReductionDb(); }

    static constexpr int ScopeSize = 512;
    void copyScopeData(std::array<float, ScopeSize>& dest) const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager;

private:
    struct PadParamPtrs
    {
        std::atomic<float>* tune   = nullptr;
        std::atomic<float>* decay  = nullptr;
        std::atomic<float>* punch  = nullptr;
        std::atomic<float>* tone   = nullptr;
        std::atomic<float>* drive  = nullptr;
        std::atomic<float>* blend  = nullptr;
        std::atomic<float>* pan    = nullptr;
        std::atomic<float>* volume = nullptr;
        std::atomic<float>* mute   = nullptr;
        std::atomic<float>* solo   = nullptr;
    };

    std::array<PadParamPtrs, GrungeParams::NumPads> padPtrs;
    std::array<DrumPadVoice, GrungeParams::NumPads> voices;

    // Указатели на параметры мастер-секции (кешируются в конструкторе)
    std::atomic<float>* mTransAtk   = nullptr;
    std::atomic<float>* mTransSus   = nullptr;
    std::atomic<float>* mDrive      = nullptr;
    std::atomic<float>* mCompThresh = nullptr;
    std::atomic<float>* mCompRatio  = nullptr;
    std::atomic<float>* mCompMakeup = nullptr;
    std::atomic<float>* mSoftClip   = nullptr;
    std::atomic<float>* mOutGain    = nullptr;

    MasterBusDSP masterDSP;
    juce::AudioFormatManager formatManager;

    // Хранилище загруженных сэмплов (удаляется безопасно вне аудиопотока)
    std::array<std::vector<std::unique_ptr<SampleData>>, GrungeParams::NumPads> sampleStorage;
    std::array<juce::String, GrungeParams::NumPads> loadedSampleNames;

    // Lock-free очередь триггеров от мыши
    std::array<std::atomic<float>, GrungeParams::NumPads> uiTriggerVel;

    // Lock-free буфер осциллографа и индикаторов уровня
    std::array<std::atomic<float>, ScopeSize> scopeBuffer;
    std::atomic<int> scopeWritePos { 0 };
    std::atomic<float> peakL { 0.0f };
    std::atomic<float> peakR { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GrungeBoxAudioProcessor)
};
