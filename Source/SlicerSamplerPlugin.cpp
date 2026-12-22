#include "SlicerSamplerPlugin.h"

namespace lt
{

const char* SlicerSamplerPlugin::xmlTypeName = "softComputingTrackerSlicer";

SlicerSamplerPlugin::SlicerSamplerPlugin (te::PluginCreationInfo info)
    : te::Plugin (info)
{
    slices.reserve (maxSlices);
    slices.push_back (0);

    for (auto& p : playPositions)
        p.store (-1);
}

SlicerSamplerPlugin::~SlicerSamplerPlugin()
{
    notifyListenersOfDeletion();
}

void SlicerSamplerPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    const juce::ScopedLock sl (lock);
    outputRate = info.sampleRate;
    fadeSamples = juce::jmax (8, juce::roundToInt (outputRate * 0.002));   // 2 ms anti-click fades
    lastOutput = {};
    glideLeft = 0;
    killAllVoices();
}

//==============================================================================
void SlicerSamplerPlugin::setSample (SampleBuffer newSample, double rate)
{
    replaceSample (std::move (newSample), rate, {}, 0, std::numeric_limits<int>::max(), false);
}

void SlicerSamplerPlugin::swapSample (SampleBuffer newSample, double rate, const std::vector<int>& starts, int start, int end)
{
    replaceSample (std::move (newSample), rate, starts, start, end, true);
}

void SlicerSamplerPlugin::replaceSample (SampleBuffer newSample, double rate, const std::vector<int>& starts,
                                         int start, int end, bool keepSlice)
{
    SampleBuffer old;

    {
        const juce::ScopedLock sl (lock);

        if (std::any_of (voices.begin(), voices.end(), [] (const Voice& v) { return v.active; }))
        {
            glideFrom = lastOutput;
            glideLeft = fadeSamples;
        }

        old = std::move (sample);
        sample = std::move (newSample);
        sampleFileRate = rate > 0 ? rate : 44100.0;
        assignSlices (starts);
        rangeStart = juce::jmax (0, start);
        rangeEnd = juce::jmax (rangeStart + 1, end);

        if (! keepSlice)
            currentSlice = 0;

        pendingPreviewStart.store (-1);   // asked for the old sample
        killAllVoices();
    }

    // `old` is released here, on the message thread, never on the audio thread
}

void SlicerSamplerPlugin::setRange (int start, int end)
{
    const juce::ScopedLock sl (lock);
    rangeStart = juce::jmax (0, start);
    rangeEnd = juce::jmax (rangeStart + 1, end);
}

void SlicerSamplerPlugin::setSlices (const std::vector<int>& starts)
{
    const juce::ScopedLock sl (lock);
    assignSlices (starts);
}

void SlicerSamplerPlugin::assignSlices (const std::vector<int>& starts)
{
    slices.clear();
    slices.push_back (0);

    for (auto s : starts)
        if (s > slices.back() && static_cast<int> (slices.size()) < maxSlices)
            slices.push_back (s);
}

//==============================================================================
void SlicerSamplerPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    auto& dest = *fc.destBuffer;
    const int start = fc.bufferStartSample;
    const int num = fc.bufferNumSamples;

    for (int ch = 0; ch < dest.getNumChannels(); ++ch)
        dest.clear (ch, start, num);

    const juce::ScopedTryLock sl (lock);

    if (! sl.isLocked())
        return;   // the sample is being swapped right now: one silent block

    handlePendingPreview();

    if (const int cents = tuneCents.load(); cents != appliedTuneCents)
    {
        appliedTuneCents = cents;
        tuneFactor = std::pow (2.0, cents / 1200.0);
    }

    int done = 0;

    if (auto* midi = fc.bufferForMidiMessages)
    {
        if (midi->isAllNotesOff)
            killAllVoices();

        // Render up to each event, then apply it: sample-accurate
        for (auto& m : *midi)
        {
            const int pos = juce::jlimit (0, num, juce::roundToInt ((m.getTimeStamp() - fc.midiBufferOffset) * outputRate));

            if (pos > done)
            {
                render (dest, start + done, pos - done);
                done = pos;
            }

            handleMidi (m);
        }
    }

    if (done < num)
        render (dest, start + done, num - done);

    crush (dest, start, num);
    smoothSampleChange (dest, start, num);
    publishPlayPositions();
}

void SlicerSamplerPlugin::smoothSampleChange (juce::AudioBuffer<float>& dest, int startSample, int numSamples)
{
    const int chans = juce::jmin (2, dest.getNumChannels());

    if (chans == 0 || numSamples <= 0)
        return;

    const int glide = juce::jmin (glideLeft, numSamples);

    for (int c = 0; c < chans; ++c)
    {
        const auto ch = static_cast<size_t> (c);
        float* const d = dest.getWritePointer (c, startSample);

        for (int i = 0; i < glide; ++i)
            d[i] += glideFrom[ch] * static_cast<float> (glideLeft - i) / static_cast<float> (fadeSamples);

        lastOutput[ch] = d[numSamples - 1];
    }

    glideLeft -= glide;
}

void SlicerSamplerPlugin::publishPlayPositions()
{
    for (size_t i = 0; i < voices.size(); ++i)
    {
        const auto& v = voices[i];
        playPositions[i].store (v.active && v.releaseLeft != 0 ? static_cast<int> (v.pos) : -1, std::memory_order_relaxed);
    }
}

void SlicerSamplerPlugin::crush (juce::AudioBuffer<float>& dest, int startSample, int numSamples)
{
    const int bits = crushBits.load();

    if (bits <= 0)
        return;

    // Snap to the nearest of 2^bits levels (clipping like a real DAC) and hold each value
    // for outputRate / crushRate samples, with no anti-alias filter: the aliasing is the crunch.
    const float levels = static_cast<float> (1 << (bits - 1));   // 2048 for 12 bit, 128 for 8 bit
    const float inv = 1.0f / levels;
    const float lo = -1.0f, hi = (levels - 1.0f) * inv;
    const double crushRate = bits == 12 ? 26040.0 : 16574.0;
    const double step = juce::jmin (1.0, crushRate / outputRate);

    const int chans = juce::jmin (2, dest.getNumChannels());
    const std::array<float*, 2> d { dest.getWritePointer (0, startSample), dest.getWritePointer (chans - 1, startSample) };

    for (int i = 0; i < numSamples; ++i)
    {
        crushPhase += step;

        if (crushPhase >= 1.0)
        {
            crushPhase -= 1.0;

            for (int ch = 0; ch < chans; ++ch)
                crushHeld[static_cast<size_t> (ch)] = juce::jlimit (lo, hi, std::round (d[static_cast<size_t> (ch)][i] * levels) * inv);
        }

        for (int ch = 0; ch < chans; ++ch)
            d[static_cast<size_t> (ch)][i] = crushHeld[static_cast<size_t> (ch)];
    }
}

void SlicerSamplerPlugin::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        startNote (m.getNoteNumber(), m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        stopNote (m.getNoteNumber());
    }
    else if (m.isController())
    {
        if (m.getControllerNumber() == sliceCC.load())
            currentSlice = m.getControllerValue();
        else if (m.getControllerNumber() == 123)
            for (auto& v : voices)
                if (v.active && v.releaseLeft < 0)
                    v.releaseLeft = fadeSamples;
    }
    else if (m.isPitchWheel())
    {
        const double semis = (m.getPitchWheelValue() - 8192) / 8192.0 * bendRange.load();
        bendFactor = std::pow (2.0, semis / 12.0);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        killAllVoices();
    }
}

void SlicerSamplerPlugin::startNote (int note, float velocity)
{
    if (sample == nullptr || sample->getNumSamples() == 0)
        return;

    const int length = sample->getNumSamples();
    const int slice = juce::jlimit (0, static_cast<int> (slices.size()) - 1, currentSlice);
    const int end = juce::jmin (rangeEnd, length);

    // The slice, clipped to the start / end points (nothing to play: silent)
    const int sliceStart = juce::jmax (slices[static_cast<size_t> (slice)], rangeStart);
    const int sliceEnd = slice + 1 < static_cast<int> (slices.size()) ? juce::jmin (slices[static_cast<size_t> (slice) + 1], end) : end;

    if (sliceStart >= sliceEnd)
        return;

    Voice* voice = &allocateVoice();
    voice->active = true;
    voice->note = note;
    voice->pos = sliceStart;
    voice->end = sliceEnd;
    voice->pitchRatio = std::pow (2.0, (note - rootNote) / 12.0) * sampleFileRate / outputRate;
    voice->gain = velocity * velocity;
    voice->fadeInPos = 0;
    voice->releaseLeft = -1;
    voice->age = ++noteCounter;
}

SlicerSamplerPlugin::Voice& SlicerSamplerPlugin::allocateVoice()
{
    // Polyphony limit: when maxPolyphony notes are already sounding, the oldest one starts
    // its release fade (it keeps its slot until the fade ends)
    int sounding = 0;
    Voice* oldestSounding = nullptr;

    for (auto& v : voices)
    {
        if (v.active && v.releaseLeft < 0)
        {
            ++sounding;

            if (oldestSounding == nullptr || v.age < oldestSounding->age)
                oldestSounding = &v;
        }
    }

    if (sounding >= maxPolyphony && oldestSounding != nullptr)
        oldestSounding->releaseLeft = fadeSamples;

    // Free voice, else the releasing voice closest to silence, else the oldest
    for (auto& v : voices)
        if (! v.active)
            return v;

    Voice* voice = nullptr;

    for (auto& v : voices)
        if (v.releaseLeft > 0 && (voice == nullptr || v.releaseLeft < voice->releaseLeft))
            voice = &v;

    if (voice != nullptr)
        return *voice;

    voice = &voices[0];

    for (auto& v : voices)
        if (v.age < voice->age)
            voice = &v;

    return *voice;
}

void SlicerSamplerPlugin::handlePendingPreview()
{
    const bool stop = pendingPreviewStop.exchange (false);
    const int start = pendingPreviewStart.exchange (-1);

    // Any new start or stop ends the current preview
    if (stop || start >= 0)
        stopNote (previewNote);

    if (start < 0 || sample == nullptr || sample->getNumSamples() == 0)
        return;

    auto& voice = allocateVoice();
    voice.active = true;
    voice.note = previewNote;
    // Up to the end point when clicked before it (so it previews what will play), else to the sample end
    const int length = sample->getNumSamples();
    voice.pos = juce::jmin (start, length - 1);
    voice.end = start < rangeEnd ? juce::jmin (rangeEnd, length) : length;
    voice.pitchRatio = sampleFileRate / outputRate;
    voice.gain = 1.0f;
    voice.fadeInPos = 0;
    voice.releaseLeft = -1;
    voice.age = ++noteCounter;
}

void SlicerSamplerPlugin::stopNote (int note)
{
    for (auto& v : voices)
        if (v.active && v.note == note && v.releaseLeft < 0)
            v.releaseLeft = fadeSamples;
}

void SlicerSamplerPlugin::killAllVoices()
{
    for (auto& v : voices)
        v.active = false;

    publishPlayPositions();
}

void SlicerSamplerPlugin::render (juce::AudioBuffer<float>& dest, int startSample, int numSamples)
{
    if (sample == nullptr || numSamples <= 0)
        return;

    const int srcChans = sample->getNumChannels();
    const int destChans = juce::jmin (2, dest.getNumChannels());

    if (srcChans == 0 || destChans == 0)
        return;

    const float* srcL = sample->getReadPointer (0);
    const float* srcR = sample->getReadPointer (juce::jmin (1, srcChans - 1));
    float* outL = dest.getWritePointer (0, startSample);
    float* outR = dest.getWritePointer (destChans - 1, startSample);
    const float fadeLen = static_cast<float> (fadeSamples);
    const float sampleGain = std::pow (10.0f, static_cast<float> (gainDb.load()) / 20.0f);

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        const double inc = v.pitchRatio * bendFactor * tuneFactor;
        const int lastIndex = static_cast<int> (v.end) - 1;

        for (int i = 0; i < numSamples; ++i)
        {
            if (v.pos >= v.end || v.releaseLeft == 0)
            {
                v.active = false;
                break;
            }

            const int i0 = static_cast<int> (v.pos);
            const float frac = static_cast<float> (v.pos - i0);
            const int i1 = juce::jmin (i0 + 1, lastIndex);

            float env = 1.0f;

            if (v.fadeInPos < fadeSamples)
                env *= static_cast<float> (v.fadeInPos++) / fadeLen;

            if (v.releaseLeft > 0)
                env *= static_cast<float> (v.releaseLeft--) / fadeLen;

            // Fade out just before the slice end so slices never click
            const float samplesToEnd = static_cast<float> ((v.end - v.pos) / inc);

            if (samplesToEnd < fadeLen)
                env *= samplesToEnd / fadeLen;

            const float g = v.gain * env * sampleGain;
            outL[i] += g * (srcL[i0] + frac * (srcL[i1] - srcL[i0]));

            if (destChans > 1)
                outR[i] += g * (srcR[i0] + frac * (srcR[i1] - srcR[i0]));

            v.pos += inc;
        }
    }
}

} // namespace lt
