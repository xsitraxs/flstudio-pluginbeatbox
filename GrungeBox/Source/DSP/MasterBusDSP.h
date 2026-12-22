#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>

class MasterBusDSP
{
public:
    struct Params
    {
        float transientAttack  = 0.0f;  // -1..+1
        float transientSustain = 0.0f;  // -1..+1
        float drive            = 0.25f; // 0..1
        float compThresholdDb  = -12.0f;
        float compRatio        = 3.5f;
        float compMakeupDb     = 2.0f;
        bool  softClipEnabled  = true;
        float outputGainDb     = 0.0f;
    };

    void prepare(double sampleRate) noexcept
    {
        sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
        fastAtk = coeffFromMs(1.5f);
        fastRel = coeffFromMs(25.0f);
        slowAtk = coeffFromMs(22.0f);
        slowRel = coeffFromMs(180.0f);

        compAtk = coeffFromMs(10.0f);  // Классический Glue-панч (10 мс пропускает транзиент)
        compRel = coeffFromMs(110.0f);
        reset();
    }

    void reset() noexcept
    {
        envFast = envSlow = compEnv = 0.0f;
        dcX1L = dcY1L = dcX1R = dcY1R = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void processSample(float& l, float& r, const Params& p) noexcept
    {
        // 1. Transient Shaper (двойная огибающая: быстрая vs медленная)
        const float detector = std::max(std::abs(l), std::abs(r));
        envFast = (detector > envFast) ? (fastAtk * envFast + (1.0f - fastAtk) * detector)
                                       : (fastRel * envFast + (1.0f - fastRel) * detector);
        envSlow = (detector > envSlow) ? (slowAtk * envSlow + (1.0f - slowAtk) * detector)
                                       : (slowRel * envSlow + (1.0f - slowRel) * detector);

        const float diff = envFast - envSlow;
        float transGain = 1.0f;
        if (diff > 0.0f)
            transGain = 1.0f + diff * p.transientAttack * 3.5f;
        else
            transGain = 1.0f + (-diff) * p.transientSustain * 2.5f;

        transGain = juce::jlimit(0.25f, 3.0f, transGain);
        l *= transGain;
        r *= transGain;

        // 2. Analog-style Saturator (асимметричный тёплый перегруз + DC-блокер)
        if (p.drive > 0.005f)
        {
            const float g = 1.0f + p.drive * 4.5f;
            const float comp = 1.0f / std::tanh(g * 0.8f);
            l = std::tanh(l * g + 0.04f * p.drive) * comp;
            r = std::tanh(r * g + 0.04f * p.drive) * comp;

            // Простой DC-блокер (R = 0.995)
            const float outL = l - dcX1L + 0.995f * dcY1L;
            dcX1L = l; dcY1L = outL; l = outL;

            const float outR = r - dcX1R + 0.995f * dcY1R;
            dcX1R = r; dcY1R = outR; r = outR;
        }

        // 3. Punchy Glue Compressor
        const float peak = std::max(std::abs(l), std::abs(r)) + 1.0e-7f;
        compEnv = (peak > compEnv) ? (compAtk * compEnv + (1.0f - compAtk) * peak)
                                   : (compRel * compEnv + (1.0f - compRel) * peak);

        const float envDb = 20.0f * std::log10(compEnv);
        float grDb = 0.0f;
        if (envDb > p.compThresholdDb && p.compRatio > 1.01f)
        {
            const float over = envDb - p.compThresholdDb;
            grDb = over * (1.0f - 1.0f / p.compRatio);
        }

        const float compGain = juce::Decibels::decibelsToGain(-grDb + p.compMakeupDb);
        l *= compGain;
        r *= compGain;
        gainReductionDb.store(grDb, std::memory_order_relaxed);

        // 4. Output Gain + Soft Clipper (защита от цифрового клиппинга в FL Studio)
        const float outGain = juce::Decibels::decibelsToGain(p.outputGainDb);
        l *= outGain;
        r *= outGain;

        if (p.softClipEnabled)
        {
            l = softClip(l);
            r = softClip(r);
        }
    }

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

private:
    float coeffFromMs(float ms) const noexcept
    {
        return std::exp(-1.0f / (0.001f * ms * static_cast<float>(sr)));
    }

    // Мягкий клиппер с плавным коленом (потолок ~ -0.1 dBFS)
    static float softClip(float x) noexcept
    {
        constexpr float ceiling = 0.988f;
        return ceiling * std::tanh(x / ceiling);
    }

    double sr = 44100.0;
    float fastAtk = 0.9f, fastRel = 0.99f;
    float slowAtk = 0.99f, slowRel = 0.999f;
    float compAtk = 0.95f, compRel = 0.995f;

    float envFast = 0.0f, envSlow = 0.0f, compEnv = 0.0f;
    float dcX1L = 0.0f, dcY1L = 0.0f, dcX1R = 0.0f, dcY1R = 0.0f;

    std::atomic<float> gainReductionDb { 0.0f };
};
