/*
  ==============================================================================
    NeuralDouble — PluginEditor.h
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

// Sentinel component ID used to give the Mono Crossover knob a unique accent.
static constexpr const char* kXoverID = "xover";

//==============================================================================
// NeuralDoubleLAF
//   Dark theme with two accent families:
//     Cyan  (#00D4FF) — modulation parameters (Smoothing, Gate/Room, Position)
//     Amber (#E8A832) — crossover / tonal parameters (Mono Xover)
//==============================================================================
class NeuralDoubleLAF : public juce::LookAndFeel_V4
{
public:
    // Palette
    static constexpr juce::uint32 kCyan    = 0xFF00D4FF;
    static constexpr juce::uint32 kAmber   = 0xFFE8A832;
    static constexpr juce::uint32 kBg      = 0xFF141428;  // deep navy bg
    static constexpr juce::uint32 kSurface = 0xFF1C1C34;  // raised surface (combo, textbox)
    static constexpr juce::uint32 kBorder  = 0xFF36365A;  // subtle border
    static constexpr juce::uint32 kTrack   = 0xFF252542;  // inactive arc
    static constexpr juce::uint32 kText    = 0xFFCCCCDD;  // primary text
    static constexpr juce::uint32 kSubtext = 0xFF6E6E9A;  // secondary / label text

    NeuralDoubleLAF()
    {
        // Sliders — defaults for the three modulation knobs; crossover overrides in draw
        setColour (juce::Slider::rotarySliderFillColourId,    juce::Colour (kCyan));
        setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (kTrack));
        setColour (juce::Slider::thumbColourId,               juce::Colour (kCyan));
        setColour (juce::Slider::textBoxTextColourId,         juce::Colour (kText));
        setColour (juce::Slider::textBoxOutlineColourId,      juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId,   juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,    juce::Colour (kCyan).withAlpha (0.3f));

        // ComboBox
        setColour (juce::ComboBox::backgroundColourId,  juce::Colour (kSurface));
        setColour (juce::ComboBox::outlineColourId,     juce::Colour (kBorder));
        setColour (juce::ComboBox::textColourId,        juce::Colour (kText));
        setColour (juce::ComboBox::arrowColourId,       juce::Colour (kSubtext));
        setColour (juce::ComboBox::focusedOutlineColourId, juce::Colour (kCyan).withAlpha (0.6f));

        // Popup menu
        setColour (juce::PopupMenu::backgroundColourId,            juce::Colour (kSurface));
        setColour (juce::PopupMenu::textColourId,                  juce::Colour (kText));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (kCyan));
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colour (0xFF0A0A1A));
        setColour (juce::PopupMenu::headerTextColourId,            juce::Colour (kSubtext));

        // Labels
        setColour (juce::Label::textColourId, juce::Colour (kSubtext));
    }

    // -------------------------------------------------------------------------
    // Rotary slider — accent colour decided by component ID
    // -------------------------------------------------------------------------
    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const bool isXover = (slider.getComponentID() == kXoverID);

        const juce::Colour arcColour   = isXover ? juce::Colour (kAmber)
                                                  : juce::Colour (kCyan);
        const juce::Colour trackColour = isXover ? juce::Colour (0xFF2A200E)
                                                  : juce::Colour (kTrack);
        const juce::Colour rimColour   = arcColour.withAlpha (0.45f);
        const juce::Colour tipColour   = arcColour;

        const float cx  = static_cast<float> (x) + static_cast<float> (width)  * 0.5f;
        const float cy  = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float rad = juce::jmin (width, height) * 0.42f;
        const float angle = rotaryStartAngle
                            + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // --- Inactive track ---
        {
            juce::Path track;
            track.addCentredArc (cx, cy, rad, rad, 0.f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour (trackColour);
            g.strokePath (track, juce::PathStrokeType (3.5f,
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // --- Value arc ---
        if (sliderPosProportional > 0.001f)
        {
            juce::Path arc;
            arc.addCentredArc (cx, cy, rad, rad, 0.f, rotaryStartAngle, angle, true);
            g.setColour (arcColour);
            g.strokePath (arc, juce::PathStrokeType (3.5f,
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // --- Knob body with radial gradient ---
        const float kr = rad * 0.60f;
        {
            juce::ColourGradient grad (juce::Colour (0xFF3C3C5E), cx - kr * 0.35f, cy - kr * 0.35f,
                                       juce::Colour (0xFF101022), cx + kr * 0.7f,  cy + kr * 0.7f,
                                       false);
            g.setGradientFill (grad);
            g.fillEllipse (cx - kr, cy - kr, kr * 2.f, kr * 2.f);
        }

        // --- Rim highlight — matches accent colour ---
        g.setColour (rimColour);
        g.drawEllipse (cx - kr, cy - kr, kr * 2.f, kr * 2.f, 1.f);

        // --- Inner bevel shadow (dark quarter-ring, lower-right) ---
        g.setColour (juce::Colour (0xFF08081A).withAlpha (0.5f));
        g.drawEllipse (cx - kr + 1.f, cy - kr + 1.f, kr * 2.f - 2.f, kr * 2.f - 2.f, 0.75f);

        // --- Pointer: line + dot, drawn from knob centre to edge ---
        const float tickInner = kr * 0.30f;
        const float tickOuter = kr * 0.80f;
        const float sx = cx + std::sin (angle) * tickInner;
        const float sy = cy - std::cos (angle) * tickInner;
        const float ex = cx + std::sin (angle) * tickOuter;
        const float ey = cy - std::cos (angle) * tickOuter;
        g.setColour (tipColour);
        g.drawLine (sx, sy, ex, ey, 2.0f);
        g.fillEllipse (ex - 2.2f, ey - 2.2f, 4.4f, 4.4f);
    }

    // -------------------------------------------------------------------------
    // ComboBox — rounded rectangle, no hard edges, clean dark aesthetic
    // -------------------------------------------------------------------------
    void drawComboBox (juce::Graphics& g,
                       int width, int height,
                       bool /*isButtonDown*/,
                       int /*buttonX*/, int /*buttonY*/,
                       int /*buttonW*/, int /*buttonH*/,
                       juce::ComboBox& box) override
    {
        const float cornerR = 6.f;
        const auto  bounds  = juce::Rectangle<float> (0.f, 0.f,
                                                      static_cast<float> (width),
                                                      static_cast<float> (height));
        const bool focused = box.hasKeyboardFocus (false);

        // Fill
        g.setColour (juce::Colour (kSurface));
        g.fillRoundedRectangle (bounds, cornerR);

        // Border — brightens on focus
        g.setColour (focused ? juce::Colour (kCyan).withAlpha (0.70f)
                             : juce::Colour (kBorder));
        g.drawRoundedRectangle (bounds.reduced (0.5f), cornerR, 1.0f);

        // Down-chevron arrow
        const float arrowCX = static_cast<float> (width) - 14.f;
        const float arrowCY = static_cast<float> (height) * 0.5f;
        const float aw = 4.5f;
        const float ah = 3.0f;
        juce::Path arrow;
        arrow.startNewSubPath (arrowCX - aw, arrowCY - ah * 0.5f);
        arrow.lineTo           (arrowCX,      arrowCY + ah * 0.5f);
        arrow.lineTo           (arrowCX + aw, arrowCY - ah * 0.5f);
        g.setColour (juce::Colour (kSubtext));
        g.strokePath (arrow, juce::PathStrokeType (1.5f,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Position the selected text, leaving room for the chevron
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 0, box.getWidth() - 28, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getComboBoxFont (juce::ComboBox& /*box*/) override
    {
        return juce::Font (juce::FontOptions().withHeight (12.5f));
    }

    // -------------------------------------------------------------------------
    // Popup menu — dark, subtly bordered, consistent with the combo box
    // -------------------------------------------------------------------------
    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.setColour (juce::Colour (kSurface));
        g.fillRoundedRectangle (0.f, 0.f,
                                static_cast<float> (width),
                                static_cast<float> (height), 6.f);
        g.setColour (juce::Colour (kBorder));
        g.drawRoundedRectangle (0.5f, 0.5f,
                                static_cast<float> (width) - 1.f,
                                static_cast<float> (height) - 1.f, 6.f, 1.f);
    }

    int getPopupMenuBorderSize() override { return 4; }

    juce::Font getPopupMenuFont() override
    {
        return juce::Font (juce::FontOptions().withHeight (13.f));
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted,
                            bool /*isTicked*/, bool /*hasSubMenu*/,
                            const juce::String& text,
                            const juce::String& /*shortcutKeyText*/,
                            const juce::Drawable* /*icon*/,
                            const juce::Colour* /*textColourToUse*/) override
    {
        if (isSeparator)
        {
            g.setColour (juce::Colour (kBorder));
            g.fillRect (area.getX() + 6, area.getCentreY(), area.getWidth() - 12, 1);
            return;
        }

        const auto itemBounds = area.reduced (2, 1).toFloat();

        if (isHighlighted && isActive)
        {
            g.setColour (juce::Colour (kCyan));
            g.fillRoundedRectangle (itemBounds, 4.f);
            g.setColour (juce::Colour (0xFF0A0A1A));
        }
        else
        {
            g.setColour (isActive ? juce::Colour (kText) : juce::Colour (kSubtext));
        }

        g.setFont (getPopupMenuFont());
        g.drawText (text, area.getX() + 10, area.getY(),
                    area.getWidth() - 14, area.getHeight(),
                    juce::Justification::centredLeft, true);
    }
};

//==============================================================================
class NeuralDoubleAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit NeuralDoubleAudioProcessorEditor (NeuralDoubleAudioProcessor&);
    ~NeuralDoubleAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    NeuralDoubleAudioProcessor& audioProcessor;
    NeuralDoubleLAF laf;

    // ---- Controls --------------------------------------------------------
    juce::ComboBox inputModeBox;
    juce::Label    inputModeLabel;

    juce::Slider crossoverSlider, smoothingSlider, gateRoomSlider, positionSlider;
    juce::Label  crossoverLabel,  smoothingLabel,  gateRoomLabel,  positionLabel;

    // ---- APVTS attachments -----------------------------------------------
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<ComboBoxAttachment> inputModeAttachment;
    std::unique_ptr<SliderAttachment>   crossoverAttachment;
    std::unique_ptr<SliderAttachment>   smoothingAttachment;
    std::unique_ptr<SliderAttachment>   gateRoomAttachment;
    std::unique_ptr<SliderAttachment>   positionAttachment;

    void configureRotary (juce::Slider& s, juce::Label& l,
                          const juce::String& labelText,
                          const juce::String& suffix,
                          bool isAmber = false);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeuralDoubleAudioProcessorEditor)
};
