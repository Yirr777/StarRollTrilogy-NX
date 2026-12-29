// The Switch's own options on the Graphics tab, as Party Board NX (MP4) has them:
// - Faster GPU in Handheld (on by default): in handheld mode the GPU at 460.8 MHz on the battery and at 768 MHz (the
//   docked clock, which holds 720p at 60 fps) on a charger, as sys-clk caps them (nx_platform.cpp's clock keeper);
//   off, the system's own clock, which the keeper gives back.
// - Character Models starts at Original (default_original_models, below).
// - Video Capture (on by default): holding Capture records the last 30 seconds. The recording keeps about 96 MB for
//   itself from the start, which only staying off from the start frees: it is set up once the saved settings are
//   read (nx_options_apply_startup, at the game's first input poll), not at the program's start. Turned off later it
//   stops recording, and the memory comes back at the next start.
// - Skip Intro: Mario Party 3 has its own, General > Startup Logos (src/game/skips.cpp), Original by default.

#include <switch.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <variant>

#include "librecomp/config.hpp"

extern "C" void nx_set_faster_gpu(bool on); // nx_platform.cpp

namespace {
    const std::string faster_gpu_option = "nx_faster_gpu_handheld";
    const std::string video_capture_option = "nx_video_capture";
    const std::string skip_intro_option = "nx_skip_intro";
    std::atomic<bool> skip_intro{false};

    bool video_capture_wanted = true;
    bool video_capture_started = false;
    bool video_capture_set_up = false;

    void set_video_capture(bool on) {
        video_capture_wanted = on;
        if (!video_capture_started)
            return; // nx_options_apply_startup sets it up
        if (on && !video_capture_set_up) {
            const Result rc = appletInitializeGamePlayRecording();
            video_capture_set_up = R_SUCCEEDED(rc);
            if (!video_capture_set_up)
                printf("[nx] video capture not available for this title (0x%x)\n", (unsigned)rc);
        }
        if (video_capture_set_up)
            appletSetGamePlayRecordingState(on);
        printf("[nx] video capture %s\n", on ? (video_capture_set_up ? "on" : "unavailable")
                                              : (video_capture_set_up ? "off (memory back at the next start)" : "off"));
    }

    bool as_bool(const recomp::config::ConfigValueVariant& value) {
        if (const bool* b = std::get_if<bool>(&value))
            return *b;
        return true;
    }
}

bool nx_skip_intro() {
    return skip_intro.load();
}

// Character Models (the engine's General option, character_detail) starts at Original on the console, not High Detail:
// docked at 1080p the high detail models in the minigames that pick less detailed ones held their instructions at
// 24-27 fps (18.6 at worst), and Original at 28.6-30. Changed in place, as the engine's texture_filter.cpp does
// Texture Filtering: the option's default, which a settings file without it reads as, and the value it holds now.
static void default_original_models(recomp::config::Config& general) {
    const std::string id = "character_detail";
    auto& schema = const_cast<recomp::config::ConfigSchema&>(general.get_config_schema());
    auto found = schema.options_by_id.find(id);
    if (found == schema.options_by_id.end())
        return;
    auto* option = std::get_if<recomp::config::ConfigOptionEnum>(&schema.options[found->second].variant);
    if (option == nullptr)
        return;
    option->default_value = 0; // Original
    const_cast<recomp::config::ConfigStorage&>(general.get_config_storage()).value_map[id] = uint32_t{0};
}

void nx_options_add(recomp::config::Config& general, recomp::config::Config& graphics) {
    default_original_models(general);
    // Skip Intro: Mario Party 3's own General > Startup Logos (src/game/skips.cpp) does it, Original by default.

    graphics.add_bool_option(
        faster_gpu_option,
        "Faster GPU in Handheld",
        "In handheld mode, runs the GPU at 460.8 MHz on the battery and at 768 MHz, the speed it has docked, while "
        "a charger is connected, so the frame rate holds steadier. Docked, the GPU always runs at full speed.",
        true);
    graphics.add_option_change_callback(faster_gpu_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
            recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary)
                nx_set_faster_gpu(as_bool(cur_value));
        });

    graphics.add_bool_option(
        video_capture_option,
        "Video Capture",
        "Lets the Capture button record the last 30 seconds of play when held. Recording keeps about 96 MB of memory: "
        "turned off, that memory is free from the next start.",
        true);
    graphics.add_option_change_callback(video_capture_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
            recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary)
                set_video_capture(as_bool(cur_value));
        });
}

// Once the saved settings are read (the game's first input poll): Video Capture as they leave it.
void nx_options_apply_startup() {
    if (video_capture_started)
        return;
    video_capture_started = true;
    set_video_capture(video_capture_wanted);
}
