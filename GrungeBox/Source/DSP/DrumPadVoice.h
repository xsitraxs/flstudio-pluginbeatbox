#pragma once
#include "SampleData.h"
#include "../PluginParameters.h"
#include <atomic>
#include <cmath>
#include <cstdint>

class DrumPadVoice
{
public:
    struct Params
    {
        float tuneSemitones = 0.0f;
        float decaySec      = 0.3f;
        float punch         = 0.6f;
        float tone          = 0.5f; // 0..0.5 LP, 0.5 flat, 0.5..1.0 HP
        float drive         = 0.2f;
        float blend         = 0.0f; // 0 = Synth, 1 = Sample
        float pan           = 0.0f;
        float volumeDb      = 0.0f;
        bool muted          = false;
    };

    void prepare(double newSampleRate, int padIdx) noexcept
    {
        sr = (newSampleRate > 0.0) ? newSampleRate : 44100.0;
        padIndex = padIdx;
        reset();
    }

    void reset() noexcept
    {
        active = false;
        choking = false;
        phase = 0.0f;
        phase2 = 0.0f;
        samplePos = 0.0;
        envTime = 0.0f;
        svfIc1 = 0.0f;
        svfIc2 = 0.0f;
        noiseLp = 0.0f;
        hitLevel.store(0.0f, std::memory_order_relaxed);
    }

    void setSample(const SampleData* newSample) noexcept
    {
        activeSample.store(newSample, std::memory_order_release);
    }

    void trigger(float vel) noexcept
    {
        velocity = juce::jlimit(0.05f, 1.0f, vel);
        active = true;
        choking = false;
        chokeGain = 1.0f;
        phase = 0.0f;
        phase2 = 0.0f;
        samplePos = 0.0;
        envTime = 0.0f;
        hitLevel.store(1.0f, std::memory_order_relaxed);
    }

    void choke() noexcept
    {
        if (active)
            choking = true;
    }

    float getHitLevel() const noexcept
    {
        return hitLevel.load(std::memory_order_relaxed);
    }

    void decayHitVisual(float factor) noexcept
    {
        float v = hitLevel.load(std::memory_order_relaxed);
        if (v > 0.001f)
            hitLevel.store(v * factor, std::memory_order_relaxed);
    }

    void renderSample(const Params& p, float& outL, float& outR) noexcept
    {
        if (!active)
        {
            outL = outR = 0.0f;
            return;
        }

        const float dt = static_cast<float>(1.0 / sr);
        envTime += dt;

        if (choking)
        {
            chokeGain -= dt / 0.004f; // Плавный 4 мс choke без щелчков
            if (chokeGain <= 0.0f)
            {
                active = false;
                outL = outR = 0.0f;
                return;
            }
        }

        const float pitchMult = std::pow(2.0f, p.tuneSemitones / 12.0f);
        const float synthSig = renderSynth(p, pitchMult, dt);

        float sampleL = 0.0f;
        float sampleR = 0.0f;
        const SampleData* smp = activeSample.load(std::memory_order_acquire);
        bool sampleStillPlaying = false;

        if (smp != nullptr && smp->buffer.getNumSamples() > 1 && p.blend > 0.001f)
        {
            const int numSamples = smp->buffer.getNumSamples();
            const double rateRatio = (smp->sampleRate / sr) * static_cast<double>(pitchMult);
            const int idx0 = static_cast<int>(samplePos);

            if (idx0 < numSamples - 1)
            {
                sampleStillPlaying = true;
                const float frac = static_cast<float>(samplePos - static_cast<double>(idx0));
                const float* ch0 = smp->buffer.getReadPointer(0);
                const float* ch1 = smp->buffer.getNumChannels() > 1 ? smp->buffer.getReadPointer(1) : ch0;

                sampleL = ch0[idx0] + frac * (ch0[idx0 + 1] - ch0[idx0]);
                sampleR = ch1[idx0] + frac * (ch1[idx0 + 1] - ch1[idx0]);
                samplePos += rateRatio;
            }
        }

        // Смешивание синтеза и сэмпла
        const float mixSample = (smp != nullptr) ? p.blend : 0.0f;
        const float mixSynth  = 1.0f - mixSample;

        float sigL = synthSig * mixSynth + sampleL * mixSample;
        float sigR = synthSig * mixSynth + sampleR * mixSample;

        // Одноручечный DJ-фильтр Tone (SVF)
        const float monoForFilter = 0.5f * (sigL + sigR);
        const float filtered = processToneFilter(monoForFilter, p.tone);
        const float diff = filtered - monoForFilter;
        sigL += diff;
        sigR += diff;

        // Сатурация пэда (гранж / аналоговый перегруз)
        if (p.drive > 0.005f)
        {
            const float gain = 1.0f + p.drive * 8.0f;
            const float norm = 1.0f / std::tanh(gain * 0.75f);
            sigL = std::tanh(sigL * gain) * norm;
            sigR = std::tanh(sigR * gain) * norm;
        }

        const float vol = p.muted ? 0.0f : juce::Decibels::decibelsToGain(p.volumeDb);
        const float amp = vol * velocity * chokeGain;

        // Equal-power панорамирование
        const float panAngle = (p.pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        outL = sigL * amp * std::cos(panAngle);
        outR = sigR * amp * std::sin(panAngle);

        // Авто-выключение голоса после затухания
        const float maxTime = std::max(0.15f, p.decaySec * 5.0f);
        if (envTime > maxTime && !sampleStillPlaying)
            active = false;
    }

private:
    float nextNoise() noexcept
    {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return static_cast<float>(static_cast<int32_t>(rngState)) * 4.65661287e-10f;
    }

    float renderSynth(const Params& p, float pitchMult, float dt) noexcept
    {
        const float decay = std::max(0.015f, p.decaySec);
        const float ampEnv = std::exp(-envTime / decay);
        const float pitchEnv = std::exp(-envTime / (0.008f + 0.045f * (1.0f - p.punch * 0.5f)));
        const float noise = nextNoise();

        // Треугольник + Синус для плотного тела (гранж/рок + битбокс-панч)
        auto bodyOsc = [&](float freq, float triMix) noexcept
        {
            phase += freq * dt;
            if (phase >= 1.0f) phase -= 1.0f;
            const float sine = std::sin(phase * juce::MathConstants<float>::twoPi);
            const float tri  = 4.0f * std::abs(phase - 0.5f) - 1.0f;
            return sine * (1.0f - triMix) + tri * triMix;
        };

        switch (padIndex)
        {
            case GrungeParams::Kick:
            {
                const float baseF = 50.0f * pitchMult;
                const float sweep = (140.0f + 260.0f * p.punch) * pitchEnv;
                const float body = bodyOsc(baseF + sweep, 0.22f) * ampEnv;
                const float clickEnv = std::exp(-envTime / 0.004f);
                const float click = noise * clickEnv * (0.25f + 0.55f * p.punch);
                return (body + click) * 1.15f;
            }
            case GrungeParams::Snare:
            {
                const float baseF = 185.0f * pitchMult;
                const float sweep = (120.0f + 180.0f * p.punch) * pitchEnv;
                const float bodyEnv = std::exp(-envTime / (decay * 0.45f));
                const float body = bodyOsc(baseF + sweep, 0.35f) * bodyEnv;
                // Пружина малого (подсушенный полосовой шум)
                noiseLp += 0.35f * (noise - noiseLp);
                const float wires = (noise - noiseLp * 0.6f) * ampEnv * (0.55f + 0.4f * p.punch);
                return (body * 0.85f + wires * 0.85f);
            }
            case GrungeParams::Clap:
            {
                // 3 коротких всплеска + хвост
                float burst = 0.0f;
                if (envTime < 0.032f)
                {
                    const float tMod = std::fmod(envTime, 0.011f);
                    burst = std::exp(-tMod / 0.0035f);
                }
                const float tail = std::exp(-std::max(0.0f, envTime - 0.025f) / decay);
                noiseLp += 0.28f * (noise - noiseLp);
                const float bpNoise = noise - noiseLp;
                return bpNoise * (burst * (0.6f + 0.5f * p.punch) + tail * 0.75f);
            }
            case GrungeParams::ClosedHat:
            case GrungeParams::OpenHat:
            {
                // Металлический FM-призвук + ВЧ шум (имитация тарелок / битбокс-тсс)
                phase  += 317.0f * pitchMult * dt; if (phase >= 1.0f)  phase -= 1.0f;
                phase2 += 541.0f * pitchMult * dt; if (phase2 >= 1.0f) phase2 -= 1.0f;
                const float sq1 = (phase < 0.5f) ? 1.0f : -1.0f;
                const float sq2 = (phase2 < 0.5f) ? 1.0f : -1.0f;
                const float metal = (sq1 * sq2) * 0.35f + noise * 0.65f;
                noiseLp += 0.55f * (metal - noiseLp);
                const float hp = metal - noiseLp;
                const float snap = 1.0f + p.punch * 1.2f * std::exp(-envTime / 0.005f);
                return hp * ampEnv * snap * 0.85f;
            }
            case GrungeParams::RimPerc:
            {
                // Битбокс-клик / Римшот
                const float baseF = 480.0f * pitchMult;
                const float body = bodyOsc(baseF + 600.0f * pitchEnv * p.punch, 0.65f);
                const float transient = noise * std::exp(-envTime / 0.003f) * p.punch;
                return (body * std::exp(-envTime / (decay * 0.5f)) + transient) * 0.95f;
            }
            case GrungeParams::Tom808:
            {
                const float baseF = 82.0f * pitchMult;
                const float sweep = (90.0f + 160.0f * p.punch) * pitchEnv;
                return bodyOsc(baseF + sweep, 0.18f) * ampEnv * 1.1f;
            }
            default: // FX / Crash
            {
                phase  += 211.0f * pitchMult * dt; if (phase >= 1.0f)  phase -= 1.0f;
                phase2 += 389.0f * pitchMult * dt; if (phase2 >= 1.0f) phase2 -= 1.0f;
                const float ring = std::sin(phase * juce::MathConstants<float>::twoPi)
                                 * std::sin(phase2 * juce::MathConstants<float>::twoPi);
                const float raw = noise * 0.72f + ring * 0.45f;
                noiseLp += 0.25f * (raw - noiseLp);
                return (raw - noiseLp * 0.5f) * ampEnv * (0.7f + 0.4f * p.punch);
            }
        }
    }

    // Cytomic TPT SVF: tone < 0.48 = Low-Pass, 0.48..0.52 = Bypass, > 0.52 = High-Pass
    float processToneFilter(float input, float tone) noexcept
    {
        if (tone >= 0.48f && tone <= 0.52f)
            return input;

        float cutoff = 18000.0f;
        bool isHp = false;

        if (tone < 0.48f)
        {
            const float norm = tone / 0.48f;
            cutoff = 160.0f * std::pow(110.0f, norm);
        }
        else
        {
            isHp = true;
            const float norm = (tone - 0.52f) / 0.48f;
            cutoff = 40.0f * std::pow(180.0f, norm);
        }

        cutoff = juce::jlimit(35.0f, static_cast<float>(sr * 0.45), cutoff);
        const float g = std::tan(juce::MathConstants<float>::pi * cutoff / static_cast<float>(sr));
        const float k = 0.85f; // Музыкальный резонанс
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float v3 = input - svfIc2;
        const float v1 = a1 * svfIc1 + a2 * v3;
        const float v2 = svfIc2 + a2 * svfIc1 + a3 * v3;

        svfIc1 = 2.0f * v1 - svfIc1;
        svfIc2 = 2.0f * v2 - svfIc2;

        const float lp = v2;
        const float hp = input - k * v1 - v2;
        return isHp ? hp : lp;
    }

    double sr = 44100.0;
    int padIndex = 0;
    bool active = false;
    bool choking = false;
    float chokeGain = 1.0f;
    float velocity = 1.0f;

    float phase = 0.0f;
    float phase2 = 0.0f;
    float envTime = 0.0f;
    double samplePos = 0.0;

    float svfIc1 = 0.0f;
    float svfIc2 = 0.0f;
    float noiseLp = 0.0f;
    uint32_t rngState = 2463534242u;

    std::atomic<const SampleData*> activeSample { nullptr };
    std::atomic<float> hitLevel { 0.0f };
};
