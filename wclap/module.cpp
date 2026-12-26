/*
    Griddy as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. GRIDDY_HEADLESS leaves out the editor,
    which is ui.wasm (editor.cpp), and the silent audio output. sync.h lists what the two exchange beside parameters and states.
*/

#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

#include <optional>

namespace
{
/** Runs on the main thread, while the audio thread may be processing. */
struct Page final : wclap_juce::PageExtension
{
    void receive (juce::AudioProcessor& processor, std::uint8_t type, const void* payload, std::size_t size) override
    {
        if (type == kSettings && getSettings (processor).receive (payload, size))
            pageEditedState = true;
    }

    void opened() override
    {
        if (settings)
            settings->forget();
        sent.reset();
    }

    void update (juce::AudioProcessor& processor, const Sender& send) override
    {
        auto& p = static_cast<GriddyAudioProcessor&> (processor);
        getSettings (p).sendChanges ([&] (const void* data, size_t size) { send (kSettings, data, size); });

        if (p.hasResetOccurred())
            ++resets;

        auto status = WebDisplay::readStatus (p);
        status.resets = resets;
        if (sent && std::memcmp (&status, &*sent, sizeof (status)) == 0)
            return;

        sent = status;
        send (kStatus, &status, sizeof (status));
    }

private:
    SettingsSync& getSettings (juce::AudioProcessor& p)
    {
        if (! settings)
        {
            settings.emplace (static_cast<GriddyAudioProcessor&> (p));
            settings->forget();
        }
        return *settings;
    }

    std::optional<SettingsSync> settings;
    std::optional<Status> sent;
    uint32_t resets = 0;
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_NOTE_EFFECT, nullptr };

    static const PluginInfo info {
        "com.danielraffel.griddy", // the original's bundle id, it has no CLAP
        "Griddy",
        "Generous Corp",
        "https://github.com/danielraffel/Griddy-MIDI-Effect-Plugin",
        JucePlugin_VersionString,
        "Topographic drum sequencer: morphs between drum patterns on an X/Y pad",
        features,
        "/ui/index.html",
        580,
        330
    };

    return info;
}
