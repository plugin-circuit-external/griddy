/*
    What the editor (ui.wasm) and the engine (module.wasm) exchange beside parameters and states. Both sides hold a complete
    GriddyAudioProcessor. The editor's never plays: it is what the editor edits and shows.

        settings   both           Settings, when one of them has changed
        status     module -> UI   Status, when it has changed

    Everything here runs on the main thread.
*/

#pragma once

#include "PluginProcessor.h"

#include <wclap_juce/protocol.h>

#include <cstring>

enum Frame : uint8_t
{
    kSettings = juce::webclap::protocol::firstPluginType,
    kStatus
};

/** What the editor sets that is no parameter. Every member has 4 bytes: a side takes over those that the other has changed. */
struct Settings
{
    struct Oscillator { int32_t enabled, shape; float rate, depth; } lfos[2];
    struct Route { int32_t enabled, source, bipolar; float amount; } routes[ModulationMatrix::NUM_DESTINATIONS];
    int32_t showNotes, showQuantize, resetQuantize, isLearning, resetCC, euclidean, lengths[3];
};

/** What the editor shows of the playing engine. */
struct Status
{
    int32_t step, euclideanSteps[3];
    uint32_t resets;
    int32_t isRetrigger;
    uint32_t blocks; // stands still when nothing plays: the editor then shows the parameters instead of the values
    float values[10];
};

/** A friend of the processor: it has no setters for what the engine plays. */
struct WebDisplay
{
    static Settings readSettings (GriddyAudioProcessor& p)
    {
        Settings s {};
        for (int i = 0; i < 2; ++i)
        {
            const auto& lfo = p.modulationMatrix.getLFO (i);
            s.lfos[i] = { lfo.isEnabled(), lfo.getShape(), lfo.getRate(), lfo.getDepth() };
        }
        for (int i = 0; i < ModulationMatrix::NUM_DESTINATIONS; ++i)
            if (const auto& r = p.modulationMatrix.getRouting ((ModulationMatrix::Destination) i); r.enabled)
                s.routes[i] = { 1, r.sourceId, r.bipolar, r.amount };
        s.showNotes = p.showNotesOnMain_;
        s.showQuantize = p.showQuantizeOnMain_;
        s.resetQuantize = p.resetQuantize;
        s.isLearning = p.midiLearnActive;
        s.resetCC = p.resetMidiCC;
        s.euclidean = p.gridsEngine.getEuclideanEnabled();
        for (int i = 0; i < 3; ++i)
            s.lengths[i] = p.gridsEngine.getEuclideanLength (i);
        return s;
    }

    static void writeSettings (GriddyAudioProcessor& p, const Settings& s)
    {
        for (int i = 0; i < 2; ++i)
        {
            auto& lfo = p.modulationMatrix.getLFO (i);
            lfo.setEnabled (s.lfos[i].enabled != 0);
            lfo.setShape ((LFO::Shape) juce::jlimit (0, (int) LFO::RANDOM, (int) s.lfos[i].shape));
            lfo.setRate (s.lfos[i].rate);
            lfo.setDepth (s.lfos[i].depth);
        }
        for (int i = 0; i < ModulationMatrix::NUM_DESTINATIONS; ++i)
        {
            const auto destination = (ModulationMatrix::Destination) i;
            if (const auto& r = s.routes[i]; r.enabled != 0)
                p.modulationMatrix.setRouting (r.source, destination, juce::jlimit (-1.0f, 1.0f, r.amount), r.bipolar != 0);
            else
                p.modulationMatrix.clearRouting (destination);
        }
        p.showNotesOnMain_ = s.showNotes != 0;
        p.showQuantizeOnMain_ = s.showQuantize != 0;
        p.resetQuantize = (QuantizeValue) juce::jlimit (0, (int) QUANTIZE_1_16T, (int) s.resetQuantize);
        p.midiLearnActive = s.isLearning != 0;
        p.resetMidiCC = juce::jlimit (-1, 127, (int) s.resetCC);
        p.gridsEngine.setEuclideanEnabled (s.euclidean != 0);
        for (int i = 0; i < 3; ++i)
            p.gridsEngine.setEuclideanLength (i, juce::jlimit (1, 32, (int) s.lengths[i]));
    }

    static Status readStatus (GriddyAudioProcessor& p)
    {
        Status s {};
        s.step = p.gridsEngine.getCurrentStep();
        for (int i = 0; i < 3; ++i)
            s.euclideanSteps[i] = p.gridsEngine.getEuclideanEngine().getStep (i);
        s.isRetrigger = p.wasRetrigger;
        if (p.shouldUseRealtimeModulationPreview())
        {
            s.blocks = (uint32_t) p.getRealtimeModulationPreviewGeneration();
            for (int i = 0; i < 10; ++i)
                s.values[i] = getValue (p, i).load();
        }
        return s;
    }

    static void showStatus (GriddyAudioProcessor& p, const Status& s)
    {
        p.gridsEngine.setCurrentStep (juce::jlimit (0, 31, (int) s.step));
        for (int i = 0; i < 3; ++i)
            p.gridsEngine.getEuclideanEngine().setStep (i, (uint8_t) juce::jlimit (0, 31, (int) s.euclideanSteps[i]));
        p.realtimeModulationPreviewActive_.store (s.blocks != 0);
        p.realtimeModulationPreviewGeneration_.store (s.blocks);
        if (s.blocks != 0)
            for (int i = 0; i < 10; ++i)
                getValue (p, i).store (s.values[i]);
    }

private:
    static std::atomic<float>& getValue (GriddyAudioProcessor& p, int index)
    {
        std::atomic<float>* const values[] = { &p.modulatedX_,         &p.modulatedY_,         &p.modulatedBDDensity_,
                                               &p.modulatedSDDensity_, &p.modulatedHHDensity_, &p.modulatedChaos_,
                                               &p.modulatedSwing_,     &p.modulatedBDVelocity_, &p.modulatedSDVelocity_,
                                               &p.modulatedHHVelocity_ };
        return *values[index];
    }
};

//==============================================================================
/** The settings of one side, and what the other has. */
class SettingsSync
{
public:
    explicit SettingsSync (GriddyAudioProcessor& p) : processor (p), shared (WebDisplay::readSettings (p)) {}

    /** The next sendChanges sends them in any case. */
    void forget() { isKnown = false; }

    template <typename Send>
    void sendChanges (Send&& send)
    {
        const auto now = WebDisplay::readSettings (processor);
        if (isKnown && std::memcmp (&now, &shared, sizeof (now)) == 0)
            return;

        shared = now;
        isKnown = true;
        send (&shared, sizeof (shared));
    }

    /** False if the frame isn't one. */
    bool receive (const void* data, size_t size)
    {
        if (size != sizeof (Settings))
            return false;

        Words received, known, now;
        const auto current = WebDisplay::readSettings (processor);
        std::memcpy (received, data, size);
        std::memcpy (known, &shared, size);
        std::memcpy (now, &current, size);
        for (size_t i = 0; i < std::size (now); ++i)
            if (received[i] != known[i])
                now[i] = received[i];

        Settings merged;
        std::memcpy (&merged, now, size);
        WebDisplay::writeSettings (processor, merged);
        std::memcpy (&shared, received, size);
        return true;
    }

private:
    using Words = uint32_t[sizeof (Settings) / 4];

    GriddyAudioProcessor& processor;
    Settings shared;
    bool isKnown = true;
};
