#pragma once

#include <JuceHeader.h>
#include <vector>

namespace lt
{

//==============================================================================
/**
    Finds slice points on transients.

    1. Onset function: log-energy rise of the high-passed signal (first difference
       emphasises attacks) against the previous few frames, weighted by loudness.
    2. Peak picking with a minimum gap, keep the strongest (numSlices - 1) onsets.
    3. Refine each onset to the first sample where the attack starts, back off ~1 ms
       and snap to a zero crossing so slices start cleanly.

    Returns slice starts in samples, sorted, starting with 0.
*/
inline std::vector<int> findTransientSlices (const juce::AudioBuffer<float>& buffer, double sampleRate, int numSlices)
{
    std::vector<int> result { 0 };
    const int length = buffer.getNumSamples();

    if (length < 2048 || numSlices < 2)
        return result;

    // --- mono mix
    std::vector<float> mono (static_cast<size_t> (length), 0.0f);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        juce::FloatVectorOperations::add (mono.data(), buffer.getReadPointer (ch), length);

    if (buffer.getNumChannels() > 1)
        juce::FloatVectorOperations::multiply (mono.data(), 1.0f / static_cast<float> (buffer.getNumChannels()), length);

    // --- onset detection function
    const int hop = 128, window = 512;
    const int numFrames = (length - window) / hop;

    if (numFrames < 8)
        return result;

    std::vector<float> logEnergy (static_cast<size_t> (numFrames)), loudness (static_cast<size_t> (numFrames));
    float maxLoudness = 1.0e-9f;

    for (int f = 0; f < numFrames; ++f)
    {
        const int s = f * hop;
        double eHigh = 0, e = 0;

        for (int i = s + 1; i < s + window; ++i)
        {
            const double d = mono[static_cast<size_t> (i)] - mono[static_cast<size_t> (i) - 1];
            eHigh += d * d;
            e += static_cast<double> (mono[static_cast<size_t> (i)]) * mono[static_cast<size_t> (i)];
        }

        logEnergy[static_cast<size_t> (f)] = static_cast<float> (std::log10 (eHigh + 0.25 * e + 1.0e-10));
        loudness[static_cast<size_t> (f)] = static_cast<float> (std::sqrt (e / window));
        maxLoudness = std::max (maxLoudness, loudness[static_cast<size_t> (f)]);
    }

    std::vector<float> odf (static_cast<size_t> (numFrames), 0.0f);
    const float gate = maxLoudness * 0.01f;   // ignore anything 40 dB below the peak

    for (int f = 4; f < numFrames; ++f)
    {
        const float prev = (logEnergy[static_cast<size_t> (f) - 1] + logEnergy[static_cast<size_t> (f) - 2]
                            + logEnergy[static_cast<size_t> (f) - 3] + logEnergy[static_cast<size_t> (f) - 4]) * 0.25f;
        const float rise = logEnergy[static_cast<size_t> (f)] - prev;

        if (rise > 0.0f && loudness[static_cast<size_t> (f)] > gate)
            odf[static_cast<size_t> (f)] = rise * std::sqrt (loudness[static_cast<size_t> (f)] / maxLoudness);
    }

    // --- peak picking: local maxima within +/- minGap
    const int minGapFrames = std::max (2, static_cast<int> (0.045 * sampleRate / hop));
    struct Candidate { int frame; float strength; };
    std::vector<Candidate> candidates;

    for (int f = 1; f < numFrames - 1; ++f)
    {
        const float v = odf[static_cast<size_t> (f)];

        if (v <= 0.02f)
            continue;

        bool isMax = true;

        for (int k = std::max (0, f - minGapFrames); k <= std::min (numFrames - 1, f + minGapFrames) && isMax; ++k)
            if (odf[static_cast<size_t> (k)] > v || (juce::exactlyEqual (odf[static_cast<size_t> (k)], v) && k < f))
                isMax = false;

        if (isMax)
            candidates.push_back ({ f, v });
    }

    std::sort (candidates.begin(), candidates.end(), [] (auto& a, auto& b) { return a.strength > b.strength; });

    // --- refine to the attack start, keep the strongest N-1 that are far enough from others
    const int minGapSamples = static_cast<int> (0.03 * sampleRate);
    const int backOff = static_cast<int> (0.001 * sampleRate);

    for (auto& c : candidates)
    {
        if (static_cast<int> (result.size()) >= numSlices)
            break;

        const int centre = c.frame * hop + window / 2;
        const int from = std::max (0, centre - window), to = std::min (length - 1, centre + window);

        // Peak envelope (instant attack, 5 ms release) around the candidate
        std::vector<float> env (static_cast<size_t> (to - from + 1));
        const float release = static_cast<float> (std::exp (-1.0 / (0.005 * sampleRate)));
        float e = 0.0f;

        for (int i = from; i <= to; ++i)
        {
            e = std::max (std::abs (mono[static_cast<size_t> (i)]), e * release);
            env[static_cast<size_t> (i - from)] = e;
        }

        const auto peakIt = std::max_element (env.begin(), env.end());
        const int peakIndex = from + static_cast<int> (std::distance (env.begin(), peakIt));
        const float floorLevel = *std::min_element (env.begin(), peakIt + 1);
        const float threshold = floorLevel + 0.2f * (*peakIt - floorLevel);

        // Walk back from the peak to where the attack starts rising out of the floor...
        int onset = peakIndex;

        while (onset > from && env[static_cast<size_t> (onset - from)] > threshold)
            --onset;

        // ...back off a touch and snap to the nearest preceding zero crossing
        onset = std::max (0, onset - backOff);

        for (int i = onset; i > std::max (1, onset - backOff); --i)
            if ((mono[static_cast<size_t> (i) - 1] <= 0.0f) != (mono[static_cast<size_t> (i)] <= 0.0f)) { onset = i; break; }

        if (onset < minGapSamples)
            continue;

        bool tooClose = false;

        for (auto r : result)
            if (std::abs (r - onset) < minGapSamples)
                tooClose = true;

        if (! tooClose)
            result.push_back (onset);
    }

    std::sort (result.begin(), result.end());
    return result;
}

} // namespace lt
