#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace GrungeTheme
{
    inline const juce::Colour BgDark      { 0xFF101217 };
    inline const juce::Colour PanelDark   { 0xFF181B23 };
    inline const juce::Colour PanelBorder { 0xFF282D3A };
    inline const juce::Colour NeonCyan    { 0xFF00F0FF };
    inline const juce::Colour NeonOrange  { 0xFFFF5E1A };
    inline const juce::Colour NeonMagenta { 0xFFFF2A85 };
    inline const juce::Colour TextLight   { 0xFFE6E9F0 };
    inline const juce::Colour TextMuted   { 0xFF7D8597 };
}

class GrungeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GrungeLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, GrungeTheme::BgDark);
        setColour(juce::ComboBox::backgroundColourId, GrungeTheme::PanelDark);
        setColour(juce::ComboBox::outlineColourId, GrungeTheme::PanelBorder);
        setColour(juce::ComboBox::textColourId, GrungeTheme::TextLight);
        setColour(juce::TextButton::buttonColourId, GrungeTheme::PanelDark);
        setColour(juce::TextButton::textColourOffId, GrungeTheme::TextLight);
        setColour(juce::Slider::textBoxTextColourId, GrungeTheme::TextLight);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId).isTransparent()
                            ? GrungeTheme::NeonCyan
                            : slider.findColour(juce::Slider::rotarySliderFillColourId);

        // Фоновая дуга
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f,
                            rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(GrungeTheme::PanelBorder);
        g.strokePath(bgArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Активная неоновая дуга
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f,
                             rotaryStartAngle, angle, true);
        g.setColour(accent);
        g.strokePath(valArc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Корпус ручки
        const float innerR = radius * 0.68f;
        g.setColour(juce::Colour(0xFF20242F));
        g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);
        g.setColour(GrungeTheme::PanelBorder.brighter(0.15f));
        g.drawEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

        // Указатель положения
        juce::Path pointer;
        pointer.addRoundedRectangle(-1.5f, -innerR + 2.0f, 3.0f, innerR * 0.55f, 1.5f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(accent);
        g.fillPath(pointer);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& /*bg*/, bool isHighlighted, bool isDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool toggled = button.getToggleState();

        auto fill = toggled ? GrungeTheme::NeonOrange.withAlpha(0.25f) : GrungeTheme::PanelDark;
        if (isDown) fill = fill.brighter(0.15f);
        else if (isHighlighted) fill = fill.brighter(0.08f);

        g.setColour(fill);
        g.fillRoundedRectangle(bounds, 5.0f);

        g.setColour(toggled ? GrungeTheme::NeonOrange : GrungeTheme::PanelBorder);
        g.drawRoundedRectangle(bounds, 5.0f, toggled ? 1.5f : 1.0f);
    }
};
