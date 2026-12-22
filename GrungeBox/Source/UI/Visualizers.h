#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "GrungeLookAndFeel.h"
#include "../PluginProcessor.h"

class OscilloscopeComponent : public juce::Component
{
public:
    explicit OscilloscopeComponent(GrungeBoxAudioProcessor& p) : processor(p) {}

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(GrungeTheme::PanelDark);
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(GrungeTheme::PanelBorder);
        g.drawRoundedRectangle(b.reduced(0.5f), 6.0f, 1.0f);

        // Центральная сетка
        g.setColour(GrungeTheme::PanelBorder.withAlpha(0.5f));
        g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 4.0f, b.getRight() - 4.0f);

        std::array<float, GrungeBoxAudioProcessor::ScopeSize> samples{};
        processor.copyScopeData(samples);

        juce::Path wave;
        const float w = b.getWidth() - 8.0f;
        const float h = b.getHeight() * 0.44f;
        const float midY = b.getCentreY();

        for (size_t i = 0; i < samples.size(); ++i)
        {
            const float x = b.getX() + 4.0f + (static_cast<float>(i) / static_cast<float>(samples.size() - 1)) * w;
            const float y = midY - juce::jlimit(-1.0f, 1.0f, samples[i]) * h;
            if (i == 0) wave.startNewSubPath(x, y);
            else        wave.lineTo(x, y);
        }

        // Неоновое свечение + основная линия
        g.setColour(GrungeTheme::NeonCyan.withAlpha(0.22f));
        g.strokePath(wave, juce::PathStrokeType(4.5f));
        g.setColour(GrungeTheme::NeonCyan);
        g.strokePath(wave, juce::PathStrokeType(1.8f));
    }

private:
    GrungeBoxAudioProcessor& processor;
};

class StereoLevelMeter : public juce::Component
{
public:
    void setLevels(float newL, float newR, float newGrDb) noexcept
    {
        levelL = std::max(newL, levelL * 0.84f);
        levelR = std::max(newR, levelR * 0.84f);
        grDb   = std::max(newGrDb, grDb * 0.85f);
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(GrungeTheme::PanelDark);
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(GrungeTheme::PanelBorder);
        g.drawRoundedRectangle(b.reduced(0.5f), 6.0f, 1.0f);

        auto inner = b.reduced(6.0f, 16.0f);
        const float barW = (inner.getWidth() - 8.0f) / 3.0f;

        auto drawBar = [&](float x, float norm, juce::Colour col, bool fromTop)
        {
            juce::Rectangle<float> track(x, inner.getY(), barW, inner.getHeight());
            g.setColour(GrungeTheme::BgDark);
            g.fillRoundedRectangle(track, 3.0f);

            const float h = track.getHeight() * juce::jlimit(0.0f, 1.0f, norm);
            auto fill = fromTop ? track.withHeight(h)
                                : track.withY(track.getBottom() - h).withHeight(h);
            g.setColour(col);
            g.fillRoundedRectangle(fill, 3.0f);
        };

        drawBar(inner.getX(),                  levelL, levelL > 0.95f ? GrungeTheme::NeonMagenta : GrungeTheme::NeonCyan, false);
        drawBar(inner.getX() + barW + 4.0f,    levelR, levelR > 0.95f ? GrungeTheme::NeonMagenta : GrungeTheme::NeonCyan, false);
        drawBar(inner.getX() + 2 * (barW + 4), grDb / 18.0f, GrungeTheme::NeonOrange, true);

        g.setColour(GrungeTheme::TextMuted);
        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText("L",  static_cast<int>(inner.getX()),                  static_cast<int>(b.getBottom() - 14), static_cast<int>(barW), 12, juce::Justification::centred);
        g.drawText("R",  static_cast<int>(inner.getX() + barW + 4),       static_cast<int>(b.getBottom() - 14), static_cast<int>(barW), 12, juce::Justification::centred);
        g.drawText("GR", static_cast<int>(inner.getX() + 2 * (barW + 4)), static_cast<int>(b.getBottom() - 14), static_cast<int>(barW), 12, juce::Justification::centred);
    }

private:
    float levelL = 0.0f, levelR = 0.0f, grDb = 0.0f;
};
