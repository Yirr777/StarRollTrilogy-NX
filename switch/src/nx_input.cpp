// The Switch's controllers beyond what devkitPro's SDL does, wrapped around RecompFrontend's input callbacks
// (main.cpp's input_callbacks on Switch):
//
// - The original GameCube controller on Nintendo's adapter (HidNpadStyleTag_NpadGc). SDL configures libnx's pad
//   layer for the standard styles only; with the GameCube style added to the supported set, libnx's pad reads it as
//   any other controller (A, B, X, Y as printed, Z as ZR, the L and R clicks as L and R, the C stick as the right
//   stick), so SDL and RecompFrontend's menus see it with no change. Two things are its own: its Z plays the N64's Z
//   (the bindings give ZR to R, as on a Switch controller, so a GameCube Z would read as R), and its rumble is a motor
//   turned on and off (hidSendVibrationGcErmCommand), not HD Rumble.
// - The system's controller screen opens by itself when a controller in use goes away or a new one connects, as in
//   Switch games and Party Board NX (MP4): a Joy-Con taken off the console in handheld mode, a player's controller
//   disconnected, a Joy-Con pair losing a half, a controller connected, or the console docked while playing on its
//   Joy-Con. Docking and undocking connect and drop controllers over a few seconds, so changes wait for that to settle.
//
// - The default bindings, Nintendo Switch Online's N64 layout (nx_input_set_bindings, at the end).
// - Docked or handheld: the window goes to the screen's native size (nx_platform.cpp's nx_size_window_for_mode) and each
//   mode has a resolution of its own (RecompFrontend's graphics tab), applied when the mode changes.
//
// Player N (0-3) is the controller in the system's slot N+1, as SDL numbers them, and player 1 the console's Joy-Con in
// handheld mode.

#include <switch.h>
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "recompinput/recompinput.h"
#include "recompinput/profiles.h"
#include "recompui/config.h"

extern "C" Result nx_size_window_for_mode(bool docked); // nx_platform.cpp
extern "C" bool nx_charging(); // nx_platform.cpp
void nx_options_apply_startup(); // nx_options.cpp
void nx_update_poll(); // nx_update.cpp
void nx_language_poll(); // nx_language.cpp

namespace {
    constexpr int Players = 4;
    // The N64 controller's buttons, as the runtime's input reads them.
    constexpr uint16_t N64_A = 0x8000, N64_B = 0x4000, N64_Z = 0x2000, N64_START = 0x1000;
    constexpr uint16_t N64_DU = 0x0800, N64_DD = 0x0400, N64_DL = 0x0200, N64_DR = 0x0100;
    constexpr uint16_t N64_L = 0x0020, N64_R = 0x0010;
    constexpr uint16_t N64_CU = 0x0008, N64_CD = 0x0004, N64_CL = 0x0002, N64_CR = 0x0001;

    bool is_n64(HidNpadIdType id) {
        return (hidGetNpadStyleSet(id) & HidNpadStyleTag_NpadLagon) != 0;
    }

    // Nintendo Switch Online's N64 controller, read as an N64 controller: its own C buttons, its Z trigger (ZL) as Z.
    // The system gives it its own style (NpadLagon), which libnx's pad layer, and so SDL and the menus, don't read; its
    // state comes in the full-key one's place, as the SNES controller's does (libnx's hidGetNpadStatesLucia).
    bool read_n64(HidNpadIdType id, uint16_t *buttons, float *x, float *y) {
        HidNpadCommonState state;
        if (hidGetNpadStatesFullKey(id, reinterpret_cast<HidNpadFullKeyState *>(&state), 1) == 0
            || !(state.attributes & HidNpadAttribute_IsConnected))
            return false;
        static const struct { u64 from; uint16_t to; } map[] = {
            { HidNpadButton_A, N64_A }, { HidNpadButton_B, N64_B },
            { HidNpadButton_ZL, N64_Z }, { HidNpadButton_ZR, N64_Z }, { HidNpadButton_Plus, N64_START },
            { HidNpadButton_L, N64_L }, { HidNpadButton_R, N64_R },
            { HidNpadButton_Up, N64_DU }, { HidNpadButton_Down, N64_DD },
            { HidNpadButton_Left, N64_DL }, { HidNpadButton_Right, N64_DR },
            { HidNpadButton_LagonCUp, N64_CU }, { HidNpadButton_LagonCDown, N64_CD },
            { HidNpadButton_LagonCLeft, N64_CL }, { HidNpadButton_LagonCRight, N64_CR },
        };
        uint16_t out = 0;
        for (const auto& m : map)
            if (state.buttons & m.from)
                out |= m.to;
        *buttons = out;
        float sx = state.analog_stick_l.x / 32767.0f, sy = state.analog_stick_l.y / 32767.0f;
        recompinput::apply_joystick_deadzone(sx, sy, &sx, &sy);
        *x = sx < -1.0f ? -1.0f : (sx > 1.0f ? 1.0f : sx);
        *y = sy < -1.0f ? -1.0f : (sy > 1.0f ? 1.0f : sy);
        return true;
    }

    HidNpadIdType npad_of(int player) {
        return static_cast<HidNpadIdType>(HidNpadIdType_No1 + player);
    }

    // A single Joy-Con held sideways, as Nintendo Switch Online's Nintendo 64 reads it (MarioWiki's table of its
    // default mapping): by position, the right button is A, the bottom one B, the top one C-Down, the left one C-Left;
    // SL is Z and SR is R; the N64's L has no button. - or + (whichever the Joy-Con has) is held as a shift: with the
    // face buttons the four C buttons by position (top C-Up, right C-Right, bottom C-Down, left C-Left), with the
    // stick's click Z, with L or R (the Joy-Con's top edge) Start, and with ZL or ZR the port's menu (NSO's suspend
    // menu). The stick's click alone holds Fast-Forward (nx_input_fast_forward_held), which NSO leaves free. HID keeps a
    // lone Joy-Con in the JoyDual style in the default assignment mode, with one half connected: that reads as a single
    // one too. SDL reads it by label, unrotated, so this replaces what SDL gave for that player. Returns false for any
    // other controller.
    // Whether each lone Joy-Con's menu combination (shift with ZL or ZR) was down at the last poll.
    bool lone_menu_down[4];

    // A single Joy-Con's state, and whether it is the left one; false if the controller is not one Joy-Con alone.
    bool single_joycon_state(HidNpadIdType id, HidNpadCommonState& state, bool& left) {
        const u32 styles = hidGetNpadStyleSet(id);
        if (styles & (HidNpadStyleTag_NpadFullKey | HidNpadStyleTag_NpadHandheld | HidNpadStyleTag_NpadGc
                      | HidNpadStyleTag_NpadLagon))
            return false;
        if (styles & HidNpadStyleTag_NpadJoyDual) {
            if (hidGetNpadStatesJoyDual(id, &state, 1) == 0)
                return false;
            const bool l = (state.attributes & HidNpadAttribute_IsLeftConnected) != 0;
            const bool r = (state.attributes & HidNpadAttribute_IsRightConnected) != 0;
            if (l == r)
                return false;
            left = l;
        } else if (styles & HidNpadStyleTag_NpadJoyLeft) {
            if (hidGetNpadStatesJoyLeft(id, &state, 1) == 0)
                return false;
            left = true;
        } else if (styles & HidNpadStyleTag_NpadJoyRight) {
            if (hidGetNpadStatesJoyRight(id, &state, 1) == 0)
                return false;
            left = false;
        } else {
            return false;
        }
        return (state.attributes & HidNpadAttribute_IsConnected) != 0;
    }

    bool read_single_joycon(HidNpadIdType id, uint16_t *buttons, float *x, float *y) {
        HidNpadCommonState state;
        bool left;
        if (!single_joycon_state(id, state, left))
            return false;
        // The face buttons by position when held sideways, and the Joy-Con's own buttons.
        const u64 right = left ? HidNpadButton_Down : HidNpadButton_X;
        const u64 bottom = left ? HidNpadButton_Left : HidNpadButton_A;
        const u64 top = left ? HidNpadButton_Right : HidNpadButton_Y;
        const u64 leftb = left ? HidNpadButton_Up : HidNpadButton_B;
        const u64 sl = left ? HidNpadButton_LeftSL : HidNpadButton_RightSL;
        const u64 sr = left ? HidNpadButton_LeftSR : HidNpadButton_RightSR;
        const u64 shift = left ? HidNpadButton_Minus : HidNpadButton_Plus;
        const u64 edge = left ? HidNpadButton_L : HidNpadButton_R;
        const u64 stick = left ? HidNpadButton_StickL : HidNpadButton_StickR;
        const u64 b = state.buttons;
        uint16_t out = 0;
        if (b & sl)
            out |= N64_Z;
        if (b & sr)
            out |= N64_R;
        if (b & shift) {
            if (b & top) out |= N64_CU;
            if (b & right) out |= N64_CR;
            if (b & bottom) out |= N64_CD;
            if (b & leftb) out |= N64_CL;
            if (b & stick) out |= N64_Z;
            if (b & edge) out |= N64_START;
        } else {
            if (b & right) out |= N64_A;
            if (b & bottom) out |= N64_B;
            if (b & top) out |= N64_CD;
            if (b & leftb) out |= N64_CL;
        }
        *buttons = out;
        // Sideways, up on the left Joy-Con's stick points left and on the right Joy-Con's points right.
        const HidAnalogStickState s = left ? state.analog_stick_l : state.analog_stick_r;
        float sx = (left ? -s.y : s.y) / 32767.0f, sy = (left ? s.x : -s.x) / 32767.0f;
        recompinput::apply_joystick_deadzone(sx, sy, &sx, &sy);
        *x = sx < -1.0f ? -1.0f : (sx > 1.0f ? 1.0f : sx);
        *y = sy < -1.0f ? -1.0f : (sy > 1.0f ? 1.0f : sy);
        return true;
    }

    bool is_gamecube(HidNpadIdType id) {
        return (hidGetNpadStyleSet(id) & HidNpadStyleTag_NpadGc) != 0;
    }

    // The controller's attributes (HidNpadAttribute), or 0 if nothing is connected.
    u32 npad_attributes(HidNpadIdType id) {
        const u32 styles = hidGetNpadStyleSet(id);
        if (styles & HidNpadStyleTag_NpadGc) {
            HidNpadGcState gc;
            if (hidGetNpadStatesGc(id, &gc, 1) != 0 && (gc.attributes & HidNpadAttribute_IsConnected))
                return gc.attributes;
            return 0;
        }
        HidNpadCommonState state;
        size_t count = 0;
        if (styles & (HidNpadStyleTag_NpadFullKey | HidNpadStyleTag_NpadLagon))
            count = hidGetNpadStatesFullKey(id, &state, 1);
        else if (styles & HidNpadStyleTag_NpadHandheld)
            count = hidGetNpadStatesHandheld(id, &state, 1);
        else if (styles & HidNpadStyleTag_NpadJoyDual)
            count = hidGetNpadStatesJoyDual(id, &state, 1);
        else if (styles & HidNpadStyleTag_NpadJoyLeft)
            count = hidGetNpadStatesJoyLeft(id, &state, 1);
        else if (styles & HidNpadStyleTag_NpadJoyRight)
            count = hidGetNpadStatesJoyRight(id, &state, 1);
        return count != 0 && (state.attributes & HidNpadAttribute_IsConnected) ? state.attributes : 0;
    }

    // Connected halves of a Joy-Con pair (0 to 2), or 1 for any other controller, 0 for none.
    int npad_parts(HidNpadIdType id) {
        const u32 attributes = npad_attributes(id);
        if (attributes == 0)
            return 0;
        const u32 styles = hidGetNpadStyleSet(id);
        if ((styles & HidNpadStyleTag_NpadJoyDual) && !(styles & HidNpadStyleTag_NpadFullKey))
            return !!(attributes & HidNpadAttribute_IsLeftConnected) + !!(attributes & HidNpadAttribute_IsRightConnected);
        return 1;
    }

    // Which Joy-Con sit on the console's rails (0 if none). With only one there the handheld style is gone, but the
    // device type still names it.
    u32 rail_joycons() {
        return hidGetNpadDeviceType(HidNpadIdType_Handheld)
            & (HidDeviceTypeBits_HandheldLeft | HidDeviceTypeBits_HandheldRight | HidDeviceTypeBits_HandheldLarkHvcLeft
               | HidDeviceTypeBits_HandheldLarkHvcRight | HidDeviceTypeBits_HandheldLarkNesLeft
               | HidDeviceTypeBits_HandheldLarkNesRight);
    }

    // Whether the next screen may be the single-player one, which alone takes the Joy-Con on the console: only when
    // a controller left (a Joy-Con going back onto the console), not when Joy-Con came off or a new controller came in.
    bool screen_single_ok = false;

    // The screen opens from the game's input poll (check_controllers) or from the menu's thread (Connect Controllers).
    std::mutex screen_mutex;

    void show_controllers() {
        std::lock_guard<std::mutex> lock(screen_mutex);
        HidLaControllerSupportArg arg;
        hidLaCreateControllerSupportArg(&arg);
        arg.hdr.player_count_min = 1;
        // The single-player screen is the only one that takes the Joy-Con on the console, and allows one player only:
        // it comes when a Joy-Con went back onto the console (screen_single_ok), which means going back to handheld
        // play. Taking one off, or a new controller, means more players (four on the table in handheld mode).
        const bool single = appletGetOperationMode() == AppletOperationMode_Handheld && screen_single_ok
                            && rail_joycons() != 0;
        arg.hdr.player_count_max = single ? 1 : Players;
        screen_single_ok = false;
        arg.hdr.enable_take_over_connection = 1;
        arg.hdr.enable_left_justify = 1;
        arg.hdr.enable_permit_joy_dual = 1;
        arg.hdr.enable_single_mode = single;
        printf("[nx] controller screen: players %d-%d%s\n", arg.hdr.player_count_min, arg.hdr.player_count_max,
            single ? " (single-player, takes the console's Joy-Con)" : "");
        const Result rc = hidLaShowControllerSupport(nullptr, &arg);
        // Leaving the screen with B ends it without a result, which libnx reports as LibAppletBadExit.
        if (rc == MAKERESULT(Module_Libnx, LibnxError_LibAppletBadExit))
            printf("[nx] controller screen closed without changes\n");
        else if (R_FAILED(rc))
            printf("[nx] controller screen failed: 0x%x\n", (unsigned)rc);
    }

    int pad_parts[Players];
    bool handheld_attached = false;
    u64 last_check = 0;
    const char *pad_reason = nullptr;
    u64 pad_changed_at = 0;
    AppletOperationMode last_mode;
    u64 mode_changed_at = 0;
    constexpr char DockedReason[] = "docked while playing on the console's Joy-Con";
    constexpr char TakenOffReason[] = "Joy-Con taken off the console";
    constexpr char ConnectedReason[] = "a controller connected";

    void pad_changed(const char *reason, u64 now) {
        if (pad_reason != nullptr)
            return;
        pad_reason = reason;
        pad_changed_at = now;
    }

    void check_controllers() {
        const u64 now = armGetSystemTick();
        // A long gap means the game was suspended (HOME, sleep, the screen itself): start over from what is there now.
        const bool resumed = last_check == 0 || armTicksToNs(now - last_check) > 500000000ull;
        last_check = now;
        if (resumed)
            pad_reason = nullptr;

        const AppletOperationMode mode = appletGetOperationMode();
        const bool handheld_mode = mode == AppletOperationMode_Handheld;
        const bool mode_changed = !resumed && mode_changed_at != 0 && last_mode != mode;
        if (last_mode != mode || mode_changed_at == 0) {
            last_mode = mode;
            mode_changed_at = now;
        }
        const bool settling = armTicksToNs(now - mode_changed_at) < 3000000000ull;

        int players = handheld_attached ? 1 : 0;
        for (int i = 0; i < Players; i++)
            players += pad_parts[i] != 0;

        const bool attached = handheld_mode && npad_attributes(HidNpadIdType_Handheld) != 0;
        if (attached && !handheld_attached && pad_reason != nullptr && players <= 1)
            pad_reason = nullptr; // the Joy-Con went back on the console: handheld play goes on
        if (!resumed && handheld_mode && handheld_attached && !attached)
            pad_changed(TakenOffReason, now);
        // The Joy-Con leave handheld play a moment before the console reports the dock: that was docking.
        if (mode_changed && !handheld_mode && pad_reason == TakenOffReason)
            pad_reason = DockedReason;
        if (mode_changed && !handheld_mode && handheld_attached)
            pad_changed(DockedReason, now);
        handheld_attached = attached;

        for (int i = 0; i < Players; i++) {
            const int parts = npad_parts(npad_of(i));
            if (!resumed && parts < pad_parts[i])
                pad_changed(parts == 0 ? "a player's controller disconnected" : "a Joy-Con pair lost a half", now);
            else if (!resumed && parts != 0 && pad_parts[i] == 0)
                pad_changed(ConnectedReason, now);
            pad_parts[i] = parts;
        }

        // The second Joy-Con put back on the console takes a few seconds, and a pair joins one half at a time.
        const u64 wait = rail_joycons() != 0 ? 4000000000ull : 1000000000ull;
        if (pad_reason != nullptr && !settling && armTicksToNs(now - pad_changed_at) >= wait) {
            printf("[nx] %s; opening the controller screen (on the rails: 0x%x)\n", pad_reason, (unsigned)rail_joycons());
            // A loose Joy-Con put back onto the console leaves its player's slot: that reads as a disconnect.
            screen_single_ok = pad_reason != ConnectedReason && pad_reason != TakenOffReason;
            pad_reason = nullptr;
            show_controllers();
            last_check = 0; // the screen changes the controllers: start over from what it leaves
        }
    }

    // What each controller slot holds (No1 to No8, then the console's rails), to log a controller coming or going.
    u32 logged_styles[9];

    void log_npad_changes() {
        static const HidNpadIdType ids[9] = { HidNpadIdType_No1, HidNpadIdType_No2, HidNpadIdType_No3,
            HidNpadIdType_No4, HidNpadIdType_No5, HidNpadIdType_No6, HidNpadIdType_No7, HidNpadIdType_No8,
            HidNpadIdType_Handheld };
        for (int i = 0; i < 9; i++) {
            const u32 styles = hidGetNpadStyleSet(ids[i]);
            if (styles == logged_styles[i])
                continue;
            logged_styles[i] = styles;
            printf("[nx] controller slot %s: styles 0x%x%s\n", i == 8 ? "handheld" : std::to_string(i + 1).c_str(),
                (unsigned)styles, (styles & HidNpadStyleTag_NpadGc) ? " (GameCube)"
                                  : (styles & HidNpadStyleTag_NpadLagon) ? " (N64)" : "");
        }
    }
    u64 last_controller_check = 0;
    int reported_docked = -1;

    int reported_charging = -1;

    // The charger, as nx_platform.cpp's clock keeper last read it, for the Framerate's Auto (60 on a charger).
    void check_charging() {
        const int charging = nx_charging() ? 1 : 0;
        if (charging == reported_charging)
            return;
        reported_charging = charging;
        recompui::config::graphics::power_changed(charging != 0);
    }

    // The system's messages: the operation mode (dock and undock), focus and the request to exit. libnx keeps the
    // mode appletGetOperationMode returns from these, so without them it stays what it was at the start: SDL handles
    // them only with its video, which the port doesn't use (RT64 draws on the NWindow). An exit request is SDL_QUIT,
    // which recompinput closes the game on, as Party Board NX (MP4) does.
    bool quit_sent = false;

    void process_applet_messages() {
        if (!appletMainLoop() && !quit_sent) {
            SDL_Event quit;
            SDL_zero(quit);
            quit.type = SDL_QUIT;
            quit_sent = SDL_PushEvent(&quit) == 1;
            printf("[nx] exit requested\n");
        }
    }

    void check_operation_mode() {
        const int docked = appletGetOperationMode() == AppletOperationMode_Console ? 1 : 0;
        if (docked == reported_docked)
            return;
        const bool changed = reported_docked != -1;
        reported_docked = docked;
        printf("[nx] %s\n", docked ? "docked" : "handheld");
        if (changed)
            nx_size_window_for_mode(docked != 0);
        recompui::config::graphics::operation_mode_changed(docked != 0);
    }
}

// devkitPro's SDL shows the system's controller screen for eight players (hidLaShowControllerSupportForSystem) the moment
// the Joy-Con leave the console, before check_controllers can show its own for the game's four, which then never came
// (the game is suspended meanwhile). SDL is its only caller (switch_post.cmake wraps it): it does nothing, and
// check_controllers' screen comes a moment later.
extern "C" Result __wrap_hidLaShowControllerSupportForSystem(HidLaControllerSupportResultInfo *, const HidLaControllerSupportArg *,
                                                             bool) {
    printf("[nx] SDL's eight-player controller screen skipped\n");
    return 0;
}

// Controls tab > Connect Controllers (RecompFrontend's ui_config_page_controls.cpp): the screen for up to four players.
extern "C" void nx_show_controller_screen() {
    printf("[nx] Connect Controllers\n");
    screen_single_ok = false;
    show_controllers();
    last_check = 0; // the screen changes the controllers: start over from what it leaves
}

// Each poll: a lone Joy-Con's shift (- or +) with ZL or ZR opens the port's menu, as it opens NSO's suspend menu.
static void poll_lone_joycon_menu() {
    for (int i = 0; i < Players; i++) {
        HidNpadCommonState state;
        bool left;
        const bool down = single_joycon_state((HidNpadIdType)(HidNpadIdType_No1 + i), state, left)
                          && (state.buttons & (left ? HidNpadButton_Minus : HidNpadButton_Plus)) != 0
                          && (state.buttons & (left ? HidNpadButton_ZL : HidNpadButton_ZR)) != 0;
        if (down && !lone_menu_down[i] && !recompinput::game_input_disabled()) // not with a menu open already
            recompui::config::open();
        lone_menu_down[i] = down;
    }
}

// RecompFrontend's menu (ui_state.cpp) asks it before its Back opens the menu: not while a lone Joy-Con holds its - or
// + (SDL gives a lone right Joy-Con's + as Back), the shift there (poll_lone_joycon_menu opens the menu with the shift
// and ZL or ZR, as NSO opens its suspend menu).
bool nx_input_lone_joycon_start_held() {
    // Read now, not from the last poll: the menu's event can come before the game's next poll.
    for (int i = 0; i < Players; i++) {
        HidNpadCommonState state;
        bool left;
        if (single_joycon_state((HidNpadIdType)(HidNpadIdType_No1 + i), state, left)
            && (state.buttons & (left ? HidNpadButton_Minus : HidNpadButton_Plus)) != 0)
            return true;
    }
    return false;
}

void nx_fps_poll(); // nx_fps.cpp
void nx_glyphs_poll(); // nx_glyphs.cpp

void nx_input_poll() {
    recompinput::poll_inputs();
    poll_lone_joycon_menu();
    nx_options_apply_startup();
    nx_update_poll();
    nx_language_poll();
    nx_fps_poll();
    nx_glyphs_poll();
    const u64 now = armGetSystemTick();
    if (armTicksToNs(now - last_controller_check) >= 100000000ull) { // ten times a second is plenty
        last_controller_check = now;
        process_applet_messages();
        check_operation_mode();
        check_charging();
        log_npad_changes();
        check_controllers();
    }
}

// A whole Switch controller (Pro Controller, a pair of Joy-Con, the console in handheld mode) as NSO's Nintendo 64 reads
// it, beyond what the bindings give (nx_input_set_bindings): X is C-Down and Y C-Left, and with ZR held the four face
// buttons are the four C buttons by position (X C-Up, A C-Right, B C-Down, Y C-Left), not A and B.
static void full_controller_c(int controller_num, uint16_t *buttons) {
    HidNpadCommonState state;
    const HidNpadIdType id = npad_of(controller_num);
    const u32 styles = hidGetNpadStyleSet(id);
    bool got = false;
    if (styles & HidNpadStyleTag_NpadFullKey) {
        got = hidGetNpadStatesFullKey(id, &state, 1) != 0;
    } else if (styles & HidNpadStyleTag_NpadJoyDual) {
        got = hidGetNpadStatesJoyDual(id, &state, 1) != 0
              && (state.attributes & HidNpadAttribute_IsLeftConnected)
              && (state.attributes & HidNpadAttribute_IsRightConnected);
    }
    if (!got && controller_num == 0 && (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld))
        got = hidGetNpadStatesHandheld(HidNpadIdType_Handheld, &state, 1) != 0;
    if (!got || !(state.attributes & HidNpadAttribute_IsConnected))
        return;
    const u64 b = state.buttons;
    if (b & HidNpadButton_ZR) {
        *buttons &= ~(N64_A | N64_B);
        if (b & HidNpadButton_X) *buttons |= N64_CU;
        if (b & HidNpadButton_A) *buttons |= N64_CR;
        if (b & HidNpadButton_B) *buttons |= N64_CD;
        if (b & HidNpadButton_Y) *buttons |= N64_CL;
    } else {
        if (b & HidNpadButton_X) *buttons |= N64_CD;
        if (b & HidNpadButton_Y) *buttons |= N64_CL;
    }
}

bool nx_input_get(int controller_num, uint16_t *buttons, float *x, float *y) {
    bool ok = recompinput::profiles::get_n64_input(controller_num, buttons, x, y);
    if (controller_num >= 0 && controller_num < Players && is_n64(npad_of(controller_num))
        && read_n64(npad_of(controller_num), buttons, x, y))
        return true;
    if (controller_num >= 0 && controller_num < Players && read_single_joycon(npad_of(controller_num), buttons, x, y))
        return true;
    if (ok && controller_num >= 0 && controller_num < Players && !is_gamecube(npad_of(controller_num)))
        full_controller_c(controller_num, buttons);
    if (controller_num >= 0 && controller_num < Players && is_gamecube(npad_of(controller_num))) {
        HidNpadGcState gc;
        if (hidGetNpadStatesGc(npad_of(controller_num), &gc, 1) != 0) {
            const bool z = (gc.buttons & HidNpadButton_ZR) != 0;
            const bool r = (gc.buttons & HidNpadButton_R) != 0;
            if (z) {
                *buttons |= N64_Z;
                if (!r)
                    *buttons &= ~N64_R;
            }
        }
    }
    return ok;
}

// RecompFrontend's profiles::is_input_held asks it for Fast-Forward: a single Joy-Con's stick click, which SDL does
// not see as R3 on a Joy-Con alone.
bool nx_input_fast_forward_held() {
    for (int i = 0; i < Players; i++) {
        HidNpadCommonState state;
        bool left;
        if (!single_joycon_state(npad_of(i), state, left))
            continue;
        const u64 keys = left ? HidNpadButton_StickL : HidNpadButton_StickR;
        if ((state.buttons & keys) && !(state.buttons & (left ? HidNpadButton_Minus : HidNpadButton_Plus)))
            return true; // with the shift held, the click is Z
    }
    return false;
}

// The Rumble Pak, as the game turns its motor on and off. RecompFrontend's rumble (update_rumble) reaches only
// assigned players' SDL controllers, and here the pads play in the order they connected, unassigned: so the motors are
// driven here, through HID, as Party Board NX does. The GameCube controller's motor is on or off; the Switch's
// controllers' HD rumble shakes at Rumble Strength (General; 0 turns it off), the N64's motor's low buzz.
namespace {
    // Vibrates the controller of the given npad, all its motors; amplitude 0 stops it.
    void vibrate_npad(HidNpadIdType id, float amplitude) {
        const u32 styles = hidGetNpadStyleSet(id);
        if (styles & HidNpadStyleTag_NpadGc) {
            HidVibrationDeviceHandle handle;
            if (R_SUCCEEDED(hidInitializeVibrationDevices(&handle, 1, id, HidNpadStyleTag_NpadGc)))
                hidSendVibrationGcErmCommand(handle, amplitude > 0.0f ? HidVibrationGcErmCommand_Start
                                                                      : HidVibrationGcErmCommand_Stop);
            return;
        }
        HidNpadStyleTag style;
        if (styles & HidNpadStyleTag_NpadFullKey)
            style = HidNpadStyleTag_NpadFullKey;
        else if (styles & HidNpadStyleTag_NpadHandheld)
            style = HidNpadStyleTag_NpadHandheld;
        else if (styles & HidNpadStyleTag_NpadJoyDual)
            style = HidNpadStyleTag_NpadJoyDual;
        else if (styles & HidNpadStyleTag_NpadJoyLeft)
            style = HidNpadStyleTag_NpadJoyLeft;
        else if (styles & HidNpadStyleTag_NpadJoyRight)
            style = HidNpadStyleTag_NpadJoyRight;
        else
            return;
        HidVibrationDeviceHandle handles[2];
        const int count = (style == HidNpadStyleTag_NpadJoyLeft || style == HidNpadStyleTag_NpadJoyRight) ? 1 : 2;
        if (R_FAILED(hidInitializeVibrationDevices(handles, count, id, style)))
            return;
        HidVibrationValue value{};
        value.freq_low = 160.0f;
        value.freq_high = 320.0f;
        value.amp_low = amplitude;
        value.amp_high = amplitude * 0.5f;
        HidVibrationValue values[2] = { value, value };
        hidSendVibrationValues(handles, values, count);
    }

    int rumble_logged = 0;
}

void nx_input_rumble(int controller_num, bool on) {
    if (controller_num < 0 || controller_num >= Players)
        return;
    float amplitude = 0.0f;
    if (on) {
        // HD rumble is faint low down: the strength's 1-100 % make 0.3-1.0 of the motors' amplitude.
        float strength = 0.25f;
        if (recompui::config::general::has_rumble_strength_option())
            strength = (float)recompui::config::general::get_rumble_strength() / 100.0f;
        strength = strength > 1.0f ? 1.0f : strength;
        amplitude = strength <= 0.0f ? 0.0f : 0.3f + 0.7f * strength;
    }
    if (rumble_logged < 6) {
        rumble_logged++;
        printf("[nx] rumble player %d %s (amplitude %.2f)\n", controller_num + 1, on ? "on" : "off", amplitude);
    }
    vibrate_npad(npad_of(controller_num), amplitude);
    // Player 1 also plays on the console in handheld mode.
    if (controller_num == 0 && (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld))
        vibrate_npad(HidNpadIdType_Handheld, amplitude);
}

// The Switch's controllers play as Nintendo Switch Online's N64 layout does, as the other N64 recompilations on the
// Switch (DK64Recomp-NX after PaperBoat-NX): A is A and B is B by their letters, ZL is Z, L is L, R is R, + is Start,
// the right stick the C buttons, X C-Down and Y C-Left, ZR with A, B, X or Y the C buttons (full_controller_c), the
// D-pad the D-pad; - opens the menu (NSO's suspend menu), where A accepts and B goes back.
// After SDL_Init, whose padConfigureInput named eight players and the standard styles only: GameCube controllers on
// Nintendo's adapter too, and four players, as the game has (the controller screen and the console's own assignment
// then stop at four).
static void configure_npads() {
    static const HidNpadIdType ids[] = { HidNpadIdType_No1, HidNpadIdType_No2, HidNpadIdType_No3, HidNpadIdType_No4,
        HidNpadIdType_Handheld };
    Result rc_ids = hidSetSupportedNpadIdType(ids, sizeof(ids) / sizeof(ids[0]));
    Result rc = hidSetSupportedNpadStyleSet(HidNpadStyleSet_NpadStandard | HidNpadStyleTag_NpadGc
                                            | HidNpadStyleTag_NpadLagon);
    printf("[nx] GameCube controllers %s, four players (0x%x)\n", R_SUCCEEDED(rc) ? "enabled" : "not available",
        (unsigned)rc_ids);
}

void nx_input_set_bindings() {
    configure_npads();
    using recompinput::GameInput;
    using recompinput::InputField;
    // devkitPro's SDL keeps buttons by position whatever SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS says: its
    // "A" is the bottom button, printed B on the Switch, and its "B" the right one, printed A.
    constexpr SDL_GameControllerButton SWITCH_A = SDL_CONTROLLER_BUTTON_B;
    constexpr SDL_GameControllerButton SWITCH_B = SDL_CONTROLLER_BUTTON_A;
    auto set = [](GameInput input, std::vector<InputField> fields) {
        recompinput::set_default_mapping_for_controller(input, fields);
    };
    set(GameInput::A,       { InputField::controller_digital(SWITCH_A) });
    set(GameInput::B,       { InputField::controller_digital(SWITCH_B) });
    set(GameInput::Z,       { InputField::controller_analog(SDL_CONTROLLER_AXIS_TRIGGERLEFT, true) });
    set(GameInput::L,       { InputField::controller_digital(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) });
    // ZR is no R: as in NSO, it is held for the C buttons on the face buttons (full_controller_c).
    set(GameInput::R,       { InputField::controller_digital(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) });
    set(GameInput::START,   { InputField::controller_digital(SDL_CONTROLLER_BUTTON_START) });
    set(GameInput::C_LEFT,  { InputField::controller_analog(SDL_CONTROLLER_AXIS_RIGHTX, false) });
    set(GameInput::C_RIGHT, { InputField::controller_analog(SDL_CONTROLLER_AXIS_RIGHTX, true) });
    set(GameInput::C_UP,    { InputField::controller_analog(SDL_CONTROLLER_AXIS_RIGHTY, false) });
    set(GameInput::C_DOWN,  { InputField::controller_analog(SDL_CONTROLLER_AXIS_RIGHTY, true) });
    set(GameInput::TOGGLE_MENU, { InputField::controller_digital(SDL_CONTROLLER_BUTTON_BACK) });
    set(GameInput::ACCEPT_MENU, { InputField::controller_digital(SWITCH_A) });
    set(GameInput::BACK_MENU,   { InputField::controller_digital(SWITCH_B) });
    set(GameInput::APPLY_MENU,  { InputField::controller_digital(SDL_CONTROLLER_BUTTON_X),
                                  InputField::controller_digital(SDL_CONTROLLER_BUTTON_START) });
#ifdef RECOMPINPUT_FAST_FORWARD
    // The engine puts Fast-Forward on the right shoulder button, which is the N64's R here: it goes to the right stick's
    // click instead.
    set(GameInput::FAST_FORWARD, { InputField::controller_digital(SDL_CONTROLLER_BUTTON_RIGHTSTICK) });
#endif
    printf("[nx] Switch Online N64 layout set: accept %d, back %d\n", (int)SWITCH_A, (int)SWITCH_B);
}
