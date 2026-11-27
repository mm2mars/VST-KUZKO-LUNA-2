#pragma once
#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class LunaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LunaLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;
};

class KuzkoLunaAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit KuzkoLunaAudioProcessorEditor (KuzkoLunaAudioProcessor&);
    ~KuzkoLunaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    KuzkoLunaAudioProcessor& processor;
    LunaLookAndFeel lookAndFeel;

    std::array<Knob, 8> knobs;
    juce::ToggleButton delaySyncButton { "Delay Sync" }, reverbSyncButton { "Reverb Sync" };
    juce::ComboBox delayDivBox, reverbBarsBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delaySyncAtt, reverbSyncAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> delayDivAtt, reverbBarsAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KuzkoLunaAudioProcessorEditor)
};
