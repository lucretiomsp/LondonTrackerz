#pragma once

#include "TrackerEngine.h"

#include <deque>

namespace lt
{

//==============================================================================
/** Undo / redo for the SLICE screen, one history per track (like the pattern's: 10 levels).
    A step keeps the track's sampler setup (slices, start / end points, tune, gain, crush,
    sample BPM, slice keys) from before and after the edit; undo / redo put back only what the
    edit changed, so settings changed elsewhere since (track menu) are left alone. Steps
    recorded for an earlier sample (a new one was loaded since) are dropped when reached.
    performSampleChange() is for edits that change the audio itself (files dropped on the
    waveform): the step keeps both samples, so undo brings the old one back, and with it the
    steps recorded before.

    perform (channel, edit, mergeId) wraps a one-shot edit (button, value box); quick repeats
    with the same non-zero mergeId (dragging a value box) merge into one step.
    beginGesture / endGesture wrap a mouse drag: the whole drag is one step. */
class SliceUndo
{
public:
    static constexpr int maxUndoLevels = 10;

    explicit SliceUndo (TrackerEngine& e) : engine (e) {}

    struct State
    {
        std::weak_ptr<const juce::AudioBuffer<float>> sample;
        SlicerSamplerPlugin::SampleBuffer audio;   // keeps the sample alive: only in steps that changed it
        double sampleRate = 44100.0;
        juce::String sampleName;
        std::vector<int> slices;
        int start = 0, end = 0, tuneCents = 0, gainDb = 0, crushBits = 0;
        double sampleBpm = 0.0;
        bool sliceKeys = false;

        /** Writes the settings that differ between from and to (taken from to) into this one. */
        void applyChanges (const State& from, const State& to)
        {
            if (from.slices != to.slices)                           slices = to.slices;
            if (from.start != to.start || from.end != to.end)       { start = to.start; end = to.end; }
            if (from.tuneCents != to.tuneCents)                     tuneCents = to.tuneCents;
            if (from.gainDb != to.gainDb)                           gainDb = to.gainDb;
            if (from.crushBits != to.crushBits)                     crushBits = to.crushBits;
            if (! juce::exactlyEqual (from.sampleBpm, to.sampleBpm)) sampleBpm = to.sampleBpm;
            if (from.sliceKeys != to.sliceKeys)                     sliceKeys = to.sliceKeys;
        }

        bool sameSettings (const State& o) const noexcept
        {
            return slices == o.slices && start == o.start && end == o.end && tuneCents == o.tuneCents
                && gainDb == o.gainDb && crushBits == o.crushBits && juce::exactlyEqual (sampleBpm, o.sampleBpm)
                && sliceKeys == o.sliceKeys;
        }
    };

    State capture (int channel) const
    {
        State s;
        s.sample = engine.getSampleBuffer (channel);
        s.sampleRate = engine.getSampleRate (channel);
        s.sampleName = engine.getSampleName (channel);
        s.slices = engine.getSlices (channel);
        s.start = engine.getSampleStart (channel);
        s.end = engine.getSampleEnd (channel);
        s.tuneCents = engine.getTuneCents (channel);
        s.gainDb = engine.getGainDb (channel);
        s.crushBits = engine.getCrushBits (channel);
        s.sampleBpm = engine.getSampleBpm (channel);
        s.sliceKeys = engine.isSliceKeys (channel);
        return s;
    }

    /** Runs an edit of the track's sampler settings as one undo step (nothing if it changed nothing). */
    void perform (int channel, const std::function<void()>& edit, int mergeId = 0)
    {
        if (gestureChannel >= 0)   // inside a drag (a double-click lands there): the drag records it
        {
            edit();
            return;
        }

        const auto before = capture (channel);
        edit();
        record (channel, before, mergeId);
    }

    /** Runs an edit that replaces the track's sample as one undo step (nothing if it didn't). */
    void performSampleChange (int channel, const std::function<void()>& edit)
    {
        auto before = capture (channel);
        before.audio = engine.getSampleBuffer (channel);
        edit();

        auto after = capture (channel);
        after.audio = engine.getSampleBuffer (channel);

        if (before.audio != after.audio)
            push (channel, { std::move (before), std::move (after), 0, juce::Time::getMillisecondCounter(), true });
    }

    void beginGesture (int channel)
    {
        gestureChannel = channel;
        gestureBefore = capture (channel);
    }

    void endGesture()
    {
        if (gestureChannel < 0)
            return;

        const int ch = gestureChannel;
        gestureChannel = -1;
        record (ch, gestureBefore, 0);
    }

    bool undo (int channel)     { return step (channel, true); }
    bool redo (int channel)     { return step (channel, false); }

    bool canUndo (int channel) const    { return hasUsable (history (channel).undoStack, channel, true); }
    bool canRedo (int channel) const    { return hasUsable (history (channel).redoStack, channel, false); }
    int getNumUndoLevels (int channel) const noexcept   { return static_cast<int> (history (channel).undoStack.size()); }

    /** New / loaded project: forget everything. */
    void clear()
    {
        for (auto& h : histories)
            h = {};

        gestureChannel = -1;
    }

private:
    struct Step
    {
        State before, after;
        int mergeId = 0;
        juce::uint32 time = 0;
        bool changesSample = false;
    };

    struct History
    {
        std::deque<Step> undoStack, redoStack;
    };

    TrackerEngine& engine;
    std::array<History, static_cast<size_t> (TrackerEngine::numChannels)> histories;
    int gestureChannel = -1;
    State gestureBefore;

    History& history (int channel)               { return histories[static_cast<size_t> (juce::jlimit (0, TrackerEngine::numChannels - 1, channel))]; }
    const History& history (int channel) const   { return histories[static_cast<size_t> (juce::jlimit (0, TrackerEngine::numChannels - 1, channel))]; }

    bool isCurrentSample (const State& s, int channel) const
    {
        return s.sample.lock() == engine.getSampleBuffer (channel);
    }

    /** Undo starts from the sample the step left, redo from the one it found. */
    bool isUsable (const Step& s, int channel, bool isUndo) const
    {
        return isCurrentSample (isUndo ? s.after : s.before, channel);
    }

    bool hasUsable (const std::deque<Step>& stack, int channel, bool isUndo) const
    {
        return std::any_of (stack.begin(), stack.end(), [&] (const Step& s) { return isUsable (s, channel, isUndo); });
    }

    void push (int channel, Step newStep)
    {
        auto& h = history (channel);
        h.redoStack.clear();
        h.undoStack.push_back (std::move (newStep));

        while (static_cast<int> (h.undoStack.size()) > maxUndoLevels)
            h.undoStack.pop_front();
    }

    void record (int channel, const State& before, int mergeId)
    {
        auto after = capture (channel);

        if (before.sameSettings (after) || ! isCurrentSample (before, channel))
            return;

        auto& h = history (channel);
        const auto now = juce::Time::getMillisecondCounter();

        if (mergeId != 0 && ! h.undoStack.empty() && h.undoStack.back().mergeId == mergeId
            && isCurrentSample (h.undoStack.back().after, channel) && now - h.undoStack.back().time < 1000)
        {
            h.undoStack.back().after = std::move (after);   // keep the state from before the first of the run
            h.undoStack.back().time = now;
            h.redoStack.clear();
            return;
        }

        push (channel, { before, std::move (after), mergeId, now, false });
    }

    bool step (int channel, bool isUndo)
    {
        auto& h = history (channel);
        auto& from = isUndo ? h.undoStack : h.redoStack;
        auto& to   = isUndo ? h.redoStack : h.undoStack;

        // Steps of an earlier sample can't be applied to this one
        while (! from.empty() && ! isUsable (from.back(), channel, isUndo))
            from.pop_back();

        if (from.empty())
            return false;

        auto s = from.back();
        from.pop_back();
        s.mergeId = 0;   // an undone / redone step never merges with a new edit

        auto target = capture (channel);
        target.applyChanges (isUndo ? s.after : s.before, isUndo ? s.before : s.after);

        if (s.changesSample)   // (resets slices, range and BPM: apply sets them all)
        {
            const auto& wanted = isUndo ? s.before : s.after;
            engine.setSample (channel, wanted.audio, wanted.sampleRate, wanted.sampleName);
        }

        apply (channel, target);
        to.push_back (std::move (s));
        return true;
    }

    void apply (int channel, const State& s)
    {
        engine.setSlices (channel, s.slices);
        engine.setSampleRange (channel, s.start, s.end);
        engine.setTuneCents (channel, s.tuneCents);
        engine.setGainDb (channel, s.gainDb);
        engine.setCrushBits (channel, s.crushBits);
        engine.setSampleBpm (channel, s.sampleBpm);
        engine.setSliceKeys (channel, s.sliceKeys);
    }
};

} // namespace lt
