#pragma once
#include <juce_core/juce_core.h>

namespace kuzko::params
{
inline constexpr const char* distance    = "distance";
inline constexpr const char* pitch       = "pitch";
inline constexpr const char* delaySync   = "delaySync";
inline constexpr const char* delayDiv    = "delayDiv";
inline constexpr const char* delayMs     = "delayMs";
inline constexpr const char* feedback    = "feedback";
inline constexpr const char* reverbSync  = "reverbSync";
inline constexpr const char* reverbBars  = "reverbBars";
inline constexpr const char* reverbDecay = "reverbDecay";
inline constexpr const char* shimmer     = "shimmer";
inline constexpr const char* ducking     = "ducking";
inline constexpr const char* mix         = "mix";

inline const juce::StringArray& delayDivisionNames()
{
    static const juce::StringArray names { "1/16", "1/8", "1/8D", "1/4", "1/4T", "1/2", "1 Bar" };
    return names;
}

// Durée en temps (noires). -1 = une mesure entière (dépend de la signature rythmique).
inline constexpr double delayDivisionBeats[] = { 0.25, 0.5, 0.75, 1.0, 2.0 / 3.0, 2.0, -1.0 };

inline const juce::StringArray& reverbBarNames()
{
    static const juce::StringArray names { "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    return names;
}

inline constexpr int reverbBarCounts[] = { 1, 2, 4, 8 };
} // namespace kuzko::params
