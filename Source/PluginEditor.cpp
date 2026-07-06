/*
  ==============================================================================
    NeuralDouble — PluginEditor.cpp
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

// Shared font helpers — keeps every text call consistent and avoids
// constructing FontOptions with an empty/unspecified typeface string.
static juce::Font titleFont()
{
    return juce::Font (juce::FontOptions().withHeight (25.f).withStyle ("Bold"));
}
static juce::Font subtitleFont()
{
    return juce::Font (juce::FontOptions().withHeight (11.f));
}
static juce::Font knobLabelFont()
{
    return juce::Font (juce::FontOptions().withHeight (10.f).withStyle ("Bold"));
}
static juce::Font comboLabelFont()
{
    return juce::Font (juce::FontOptions().withHeight (10.f).withStyle ("Bold"));
}

//==============================================================================
NeuralDoubleAudioProcessorEditor::NeuralDoubleAudioProcessorEditor (NeuralDoubleAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&laf);

    // ---- Input Mode combo ------------------------------------------------
    inputModeBox.addItem ("Electric", 1);
    inputModeBox.addItem ("Acoustic", 2);
    inputModeBox.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (inputModeBox);

    inputModeLabel.setText ("INPUT MODE", juce::dontSendNotification);
    inputModeLabel.setJustificationType (juce::Justification::centredLeft);
    inputModeLabel.setFont (comboLabelFont());
    inputModeLabel.setColour (juce::Label::textColourId,
                              juce::Colour (NeuralDoubleLAF::kSubtext));
    addAndMakeVisible (inputModeLabel);

    inputModeAttachment = std::make_unique<ComboBoxAttachment> (
        audioProcessor.apvts, "inputMode", inputModeBox);

    // ---- Rotary sliders --------------------------------------------------
    // Crossover gets the amber accent — all others use cyan.
    configureRotary (crossoverSlider, crossoverLabel, "MONO XOVER", " Hz", true);
    configureRotary (smoothingSlider, smoothingLabel, "SMOOTHING",  " %");
    configureRotary (gateRoomSlider,  gateRoomLabel,  "GATE / ROOM", " %");
    configureRotary (positionSlider,  positionLabel,  "POSITION",   " %");

    // ---- APVTS attachments -----------------------------------------------
    crossoverAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, "monoCrossover", crossoverSlider);
    smoothingAttachment = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, "smoothing",     smoothingSlider);
    gateRoomAttachment  = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, "gateRoom",      gateRoomSlider);
    positionAttachment  = std::make_unique<SliderAttachment> (
        audioProcessor.apvts, "position",      positionSlider);

    setSize (540, 390);
    setResizable (false, false);
}

NeuralDoubleAudioProcessorEditor::~NeuralDoubleAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void NeuralDoubleAudioProcessorEditor::configureRotary (juce::Slider&       s,
                                                        juce::Label&        l,
                                                        const juce::String& labelText,
                                                        const juce::String& suffix,
                                                        bool                isAmber)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    // Textbox width generously fits the widest value ("−100.0 %")
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    s.setTextValueSuffix (suffix);
    // Tag the crossover slider so drawRotarySlider can pick the amber palette
    if (isAmber)
        s.setComponentID (kXoverID);
    addAndMakeVisible (s);

    l.setText (labelText, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (knobLabelFont());
    // Crossover label gets a warm amber-tinted colour to match its knob
    const auto labelColour = isAmber ? juce::Colour (0xFF9E7928)
                                     : juce::Colour (NeuralDoubleLAF::kSubtext);
    l.setColour (juce::Label::textColourId, labelColour);
    // Prevent JUCE from squishing label glyphs horizontally if bounds are tight
    l.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (l);
}

//==============================================================================
void NeuralDoubleAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float w = static_cast<float> (getWidth());
    const float h = static_cast<float> (getHeight());

    // --- Background: vertical dark navy gradient ---
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xFF16162E), 0.f, 0.f,
                                              juce::Colour (0xFF0C0C1C), 0.f, h, false));
    g.fillAll();

    // --- Top accent line (full-width, 2 px) ---
    // Left half cyan, right half amber — mirrors the two knob families
    g.setColour (juce::Colour (NeuralDoubleLAF::kCyan).withAlpha (0.65f));
    g.fillRect (0.f, 0.f, w * 0.5f, 2.f);
    g.setColour (juce::Colour (NeuralDoubleLAF::kAmber).withAlpha (0.55f));
    g.fillRect (w * 0.5f, 0.f, w * 0.5f, 2.f);

    // --- Plugin name ---
    g.setFont (titleFont());
    g.setColour (juce::Colours::white);
    g.drawText ("NeuralDouble", 20, 12, 240, 30, juce::Justification::centredLeft, false);

    // --- Subtitle ---
    g.setFont (subtitleFont());
    g.setColour (juce::Colour (NeuralDoubleLAF::kSubtext));
    g.drawText ("Mono to Stereo Guitar Doubler",
                20, 41, 300, 16, juce::Justification::centredLeft, false);

    // --- Header divider ---
    g.setColour (juce::Colour (NeuralDoubleLAF::kBorder));
    g.fillRect (0.f, 66.f, w, 1.f);

    // --- Subtle vertical column separators in knob zone ---
    const float colW = w / 4.f;
    g.setColour (juce::Colour (0xFF1C1C36));
    for (int col = 1; col < 4; ++col)
        g.fillRect (col * colW, 67.f, 1.f, h - 72.f);

    // --- Amber glow behind crossover column (column 0) ---
    {
        juce::ColourGradient glow (juce::Colour (NeuralDoubleLAF::kAmber).withAlpha (0.04f),
                                    colW * 0.5f, h * 0.5f,
                                    juce::Colours::transparentBlack,
                                    colW, h * 0.5f, true);
        g.setGradientFill (glow);
        g.fillRect (0.f, 67.f, colW, h - 72.f);
    }

    // --- Version tag ---
    g.setFont (juce::Font (juce::FontOptions().withHeight (9.f)));
    g.setColour (juce::Colour (0xFF2E2E4A));
    g.drawText ("v1.0", static_cast<int> (w) - 36, static_cast<int> (h) - 16, 30, 12,
                juce::Justification::centredRight, false);
}

//==============================================================================
void NeuralDoubleAudioProcessorEditor::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    // ---- Header: combo label + combo box, right-aligned ----------------
    const int comboW      = 148;
    const int comboH      = 26;
    const int comboRight  = w - 18;
    const int comboTop    = 22;          // vertically centred in the 66 px header

    inputModeLabel.setBounds (comboRight - comboW, 8, comboW, 14);
    inputModeBox  .setBounds (comboRight - comboW, comboTop, comboW, comboH);

    // ---- Four-knob row --------------------------------------------------
    // Fix the slider component height so the knob sits tight under its label
    // rather than floating in the middle of a very tall component.
    const int topBarH  = 67;            // matches the header divider y
    const int colW     = w / 4;
    const int labelH   = 18;
    const int sliderH  = 148;           // rotary area (130) + textbox (18) = 148
    const int gap      = 8;             // label → slider spacing
    const int blockH   = labelH + gap + sliderH;  // 174

    // Centre the block vertically in the space below the header
    const int blockY   = topBarH + (h - topBarH - blockH) / 2;

    auto placeKnob = [&] (juce::Slider& s, juce::Label& l, int col)
    {
        const int cx = col * colW;
        l.setBounds (cx + 4,  blockY,             colW - 8,  labelH);
        s.setBounds (cx + 10, blockY + labelH + gap, colW - 20, sliderH);
    };

    placeKnob (crossoverSlider, crossoverLabel, 0);
    placeKnob (smoothingSlider, smoothingLabel, 1);
    placeKnob (gateRoomSlider,  gateRoomLabel,  2);
    placeKnob (positionSlider,  positionLabel,  3);
}
