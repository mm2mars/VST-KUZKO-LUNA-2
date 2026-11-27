#include "PluginEditor.h"
#include "Params.h"

namespace
{
const juce::Colour kLavender (0xffb9b0ff);
const juce::Colour kViolet   (0xff6a5acd);
const juce::Colour kDeep     (0xff05040f);
const juce::Colour kNight    (0xff1a1048);
}

LunaLookAndFeel::LunaLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kLavender);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kLavender);
    setColour (juce::ToggleButton::textColourId, kLavender);
    setColour (juce::ToggleButton::tickColourId, kLavender);
    setColour (juce::ToggleButton::tickDisabledColourId, kViolet);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1440));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, kViolet);
    setColour (juce::ComboBox::arrowColourId, kLavender);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff140f33));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kViolet);
}

void LunaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float startAngle, float endAngle,
                                        juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (8.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcR = radius - 3.0f;
    const bool enabled = slider.isEnabled();

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour ((enabled ? kLavender : kViolet).withAlpha (enabled ? 1.0f : 0.35f));
    g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float bodyR = radius * 0.62f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d4ff).withAlpha (enabled ? 1.0f : 0.4f),
                                             centre.x - bodyR * 0.3f, centre.y - bodyR * 0.4f,
                                             juce::Colour (0xff4a3d9a).withAlpha (enabled ? 1.0f : 0.4f),
                                             centre.x + bodyR * 0.5f, centre.y + bodyR * 0.6f, true));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR, 3.0f, bodyR * 0.45f, 1.5f);
    g.setColour (juce::Colour (0xff12093a).withAlpha (enabled ? 1.0f : 0.5f));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

KuzkoLunaAudioProcessorEditor::KuzkoLunaAudioProcessorEditor (KuzkoLunaAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    namespace ids = kuzko::params;
    setLookAndFeel (&lookAndFeel);

    struct Def { const char* id; const char* name; };
    static const Def defs[8] = {
        { ids::distance,    "DISTANCE" },
        { ids::pitch,       "PITCH" },
        { ids::delayMs,     "DELAY TIME" },
        { ids::feedback,    "FEEDBACK" },
        { ids::reverbDecay, "REVERB DECAY" },
        { ids::shimmer,     "SHIMMER" },
        { ids::ducking,     "DUCKING" },
        { ids::mix,         "DRY / WET" },
    };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                      juce::MathConstants<float>::pi * 2.8f, true);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, defs[i].id, k.slider);

        k.label.setText (defs[i].name, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::Font (juce::FontOptions (13.0f)));
        addAndMakeVisible (k.label);
    }

    delayDivBox.addItemList (ids::delayDivisionNames(), 1);
    reverbBarsBox.addItemList (ids::reverbBarNames(), 1);
    addAndMakeVisible (delaySyncButton);
    addAndMakeVisible (reverbSyncButton);
    addAndMakeVisible (delayDivBox);
    addAndMakeVisible (reverbBarsBox);

    delaySyncAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ids::delaySync, delaySyncButton);
    reverbSyncAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ids::reverbSync, reverbSyncButton);
    delayDivAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, ids::delayDiv, delayDivBox);
    reverbBarsAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, ids::reverbBars, reverbBarsBox);

    setSize (920, 560);
    startTimerHz (15);
    timerCallback();
}

KuzkoLunaAudioProcessorEditor::~KuzkoLunaAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void KuzkoLunaAudioProcessorEditor::timerCallback()
{
    namespace ids = kuzko::params;
    const bool delaySync  = processor.apvts.getRawParameterValue (ids::delaySync)->load() > 0.5f;
    const bool reverbSync = processor.apvts.getRawParameterValue (ids::reverbSync)->load() > 0.5f;

    knobs[2].slider.setEnabled (! delaySync);   // temps libre inutile quand le sync est actif
    delayDivBox.setEnabled (delaySync);
    knobs[4].slider.setEnabled (! reverbSync);
    reverbBarsBox.setEnabled (reverbSync);
}

void KuzkoLunaAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (kDeep, 0.0f, 0.0f, kNight, 0.0f, b.getHeight(), false));
    g.fillAll();

    auto glow = [&g] (float cx, float cy, float r, juce::Colour c)
    {
        g.setGradientFill (juce::ColourGradient (c, cx, cy, c.withAlpha (0.0f), cx + r, cy, true));
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    };
    glow (190.0f, 170.0f, 260.0f, juce::Colour (0x558a4fff));
    glow (740.0f, 150.0f, 240.0f, juce::Colour (0x4433a0c0));

    juce::Random rng (42);
    for (int i = 0; i < 150; ++i)
    {
        g.setColour (juce::Colours::white.withAlpha (rng.nextFloat() * 0.6f));
        const float s = rng.nextFloat() * 1.6f + 0.6f;
        g.fillEllipse (rng.nextFloat() * b.getWidth(), rng.nextFloat() * (b.getHeight() * 0.62f), s, s);
    }

    const float cx = b.getCentreX(), cy = 215.0f;

    // ondes de part et d'autre de la lune
    for (int w = 0; w < 3; ++w)
    {
        juce::Path wave;
        for (float x = 0.0f; x <= b.getWidth(); x += 4.0f)
        {
            const float dist = std::abs (x - cx) / (b.getWidth() * 0.5f);
            const float amp = (18.0f + 22.0f * w) * (0.25f + dist);
            const float y = cy + amp * std::sin (x * (0.018f + 0.006f * w) + (float) w * 1.7f);
            if (x == 0.0f) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour (kLavender.withAlpha (0.35f - 0.08f * (float) w));
        g.strokePath (wave, juce::PathStrokeType (2.0f - 0.4f * (float) w));
    }

    // lune
    glow (cx, cy, 190.0f, juce::Colour (0x66ffffff));
    const float mr = 92.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, cx - 30.0f, cy - 35.0f,
                                             juce::Colour (0xffb7b0ee), cx + 60.0f, cy + 70.0f, true));
    g.fillEllipse (cx - mr, cy - mr, mr * 2.0f, mr * 2.0f);
    const float craters[][3] = { { -30, -25, 22 }, { 25, 18, 28 }, { -10, 45, 14 }, { 42, -40, 12 }, { -50, 20, 10 } };
    g.setColour (juce::Colour (0x228a80d0));
    for (auto& c : craters)
        g.fillEllipse (cx + c[0] - c[2], cy + c[1] - c[2], c[2] * 2.0f, c[2] * 2.0f);

    // titre
    g.setFont (juce::Font (juce::FontOptions (40.0f, juce::Font::bold)));
    const juce::Rectangle<int> titleArea (0, 14, getWidth(), 52);
    g.setColour (kLavender.withAlpha (0.25f));
    g.drawText ("KUZKO LUNA", titleArea.translated (0, 2), juce::Justification::centred);
    g.setColour (juce::Colours::white);
    g.drawText ("KUZKO LUNA", titleArea, juce::Justification::centred);
}

void KuzkoLunaAudioProcessorEditor::resized()
{
    const int cellW = 108, cellH = 150;
    const int startX = (getWidth() - 8 * cellW) / 2;
    const int y = getHeight() - cellH - 14;

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int x = startX + (int) i * cellW;
        knobs[i].slider.setBounds (x, y, cellW, cellH - 24);
        knobs[i].label.setBounds (x, y + cellH - 24, cellW, 22);
    }

    const int sy = y - 38;
    delaySyncButton.setBounds  (startX + 2 * cellW + 8, sy, 98, 28);
    delayDivBox.setBounds      (startX + 3 * cellW + 8, sy, 92, 28);
    reverbSyncButton.setBounds (startX + 4 * cellW + 8, sy, 98, 28);
    reverbBarsBox.setBounds    (startX + 5 * cellW + 8, sy, 92, 28);
}
