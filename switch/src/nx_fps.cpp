// The FPS counter (Graphics > FPS Counter, off by default): the frames shown a second, in the screen's top left corner,
// as Party Board NX (MP4) shows it. RT64 counts its presents over each half second (rt64_switch_fps,
// rt64_present_queue.cpp); a context of the port's menu that takes no input, shown over the game, draws it, updated
// from the game's input poll (nx_input.cpp) twice a second.

#include <switch.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <variant>

#include "librecomp/config.hpp"
#include "recompui/recompui.h"
#include "core/ui_context.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"

extern "C" volatile float rt64_switch_fps; // rt64_present_queue.cpp

namespace {
    const std::string fps_option = "nx_fps_counter";
    std::atomic<bool> wanted{false};

    bool made = false;
    bool shown = false;
    recompui::ContextId context;
    recompui::Label *label = nullptr;
    u64 last_update = 0;

    void make() {
        context = recompui::create_context();
        context.open();
        recompui::Element *box = context.create_element<recompui::Element>(context.get_root_element());
        box->set_position(recompui::Position::Absolute);
        box->set_top(12);
        box->set_left(12);
        box->set_padding(6);
        box->set_border_radius(6);
        box->set_background_color(recompui::Color{0, 0, 0, 150});
        label = context.create_element<recompui::Label>(box, "-- FPS", recompui::LabelStyle::Small);
        label->set_color(recompui::Color{255, 255, 255, 255});
        context.set_captures_input(false);
        context.set_captures_mouse(false);
        context.close();
        made = true;
    }
}

void nx_fps_add_option(recomp::config::Config& graphics) {
    graphics.add_bool_option(
        fps_option,
        "FPS Counter",
        "Shows the frames drawn each second in the top left corner of the screen.",
        false);
    graphics.add_option_change_callback(fps_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
            recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary) {
                const bool* b = std::get_if<bool>(&cur_value);
                wanted.store(b != nullptr && *b);
            }
        });
}

// From the game's input poll: shows, hides and updates the counter.
void nx_fps_poll() {
    const bool want = wanted.load();
    if (want && !made)
        make();
    if (want != shown && made) {
        if (want)
            recompui::show_context(context, "");
        else
            recompui::hide_context(context);
        shown = want;
    }
    if (!shown)
        return;
    const u64 now = armGetSystemTick();
    if (armTicksToNs(now - last_update) < 500000000ull)
        return;
    last_update = now;
    char text[32];
    snprintf(text, sizeof(text), "%.0f FPS", (double)rt64_switch_fps);
    // The context's elements change only with it open (recompui's rule, as a mod's UI does).
    context.open();
    label->set_text(text);
    context.close();
}
