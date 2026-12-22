#include "port/save_states.h"

#include "common/version.h"
#include "port/config.h"
#include "port/input.h"
#include "port/overlay_ui.h"
#include "port/port_internal.h"
#include "port/state_file.h"
#include "port/state_history.h"

#include <lucent/platform.h>

#include <algorithm>
#include <array>
#include <ctime>
#include <string>

namespace {

using benefactor::state::Bytes;
using benefactor::state::Picture;

/* A state every other tick, stepped back once a tick: rewinding runs at twice
 * the game's speed and shows a new picture every tick. */
constexpr int kTicksPerState = 2;
#if defined(BENEFACTOR_ANDROID) || defined(BENEFACTOR_WEB)
constexpr std::size_t kHistoryBytes = std::size_t{24} * 1024 * 1024;
#else
constexpr std::size_t kHistoryBytes = std::size_t{64} * 1024 * 1024;
#endif
constexpr int kSaveWaitTicks = 250;

std::filesystem::path slot_path(int slot) {
    std::array<char, 1024> configured{};
    pc_cfg_string("states_dir", "", configured.data(), static_cast<int>(configured.size()));
    std::filesystem::path directory(configured.data());
    if (directory.empty()) {
        const auto data = lucent::platform::user_data_directory(BENEFACTOR_APP_NAME);
        directory = data.value_or(std::filesystem::path{}) / "states";
    }
    return directory / (slot == PC_STATE_QUICK ? std::string("quick.state")
                                               : "slot-" + std::to_string(slot) + ".state");
}

std::string current_title() {
    if (g_gameplay_active) {
        const int level = (g_mem[0x20] << 8) | g_mem[0x21];
        return std::to_string(level) + ". " + pc_static_level_name(level);
    }
    if (g_credits_active) {
        return "CREDITS";
    }
    if (g_pc_menu_visible) {
        return "MAIN MENU";
    }
    return g_overlay_active ? "TITLE" : "INTRO";
}

/* Fit the picture in a slot's box, averaging the pixels under each of the box's. */
void shrink(const Picture &from, uint32_t *to) {
    std::fill_n(to, PC_STATE_PICTURE_W * PC_STATE_PICTURE_H, 0xFF000000U);
    if (from.width <= 0 || from.height <= 0) {
        return;
    }
    const int width = std::min(PC_STATE_PICTURE_W, from.width * PC_STATE_PICTURE_H / from.height);
    const int height = std::min(PC_STATE_PICTURE_H, from.height * PC_STATE_PICTURE_W / from.width);
    const int left = (PC_STATE_PICTURE_W - width) / 2;
    const int top = (PC_STATE_PICTURE_H - height) / 2;
    for (int y = 0; y < height; y++) {
        const int y0 = y * from.height / height;
        const int y1 = std::max(y0 + 1, (y + 1) * from.height / height);
        for (int x = 0; x < width; x++) {
            const int x0 = x * from.width / width;
            const int x1 = std::max(x0 + 1, (x + 1) * from.width / width);
            uint32_t r = 0;
            uint32_t g = 0;
            uint32_t b = 0;
            for (int sy = y0; sy < y1; sy++) {
                for (int sx = x0; sx < x1; sx++) {
                    const uint32_t pixel = from.pixels[static_cast<size_t>(sy) * from.width + sx];
                    r += (pixel >> 16) & 0xFF;
                    g += (pixel >> 8) & 0xFF;
                    b += pixel & 0xFF;
                }
            }
            const auto count = static_cast<uint32_t>((y1 - y0) * (x1 - x0));
            to[(top + y) * PC_STATE_PICTURE_W + left + x] =
                0xFF000000U | ((r / count) << 16) | ((g / count) << 8) | (b / count);
        }
    }
}

class SaveStates final {
  public:
    [[nodiscard]] const PcStateSlot &slot(int index) const {
        return slots_.at(static_cast<size_t>(index));
    }

    void refresh(int index) {
        PcStateSlot &slot = slots_.at(static_cast<size_t>(index));
        slot = {};
        const auto label = benefactor::state::read_label(slot_path(index));
        if (!label) {
            return;
        }
        slot.used = 1;
        slot.loadable = label->loadable ? 1 : 0;
        label->title.copy(slot.title, sizeof slot.title - 1);
        const auto saved_at = static_cast<std::time_t>(label->saved_at);
        if (const std::tm *local = std::localtime(&saved_at)) {
            (void)std::strftime(slot.when, sizeof slot.when, "%Y-%m-%d %H:%M", local);
        }
        shrink(label->picture, slot.picture);
    }

    void request_save(int slot) {
        save_slot_ = slot;
        save_wait_ = 0;
        picture_ready_ = false;
    }
    void request_load(int slot) {
        load_slot_ = slot;
    }
    void hold(bool held) {
        held_ = held;
    }
    [[nodiscard]] bool rewinding() const {
        return rewinding_;
    }

    void picture(const uint32_t *argb, int width, int height) {
        if (save_slot_ < 0) {
            return;
        }
        picture_.width = width;
        picture_.height = height;
        picture_.pixels.assign(argb, argb + static_cast<size_t>(width) * height);
        picture_ready_ = true;
    }

    bool tick() {
        const bool frozen = pc_pause_active() != 0 || pc_freecam_paused() != 0;
        rewinding_ = !frozen && (held_ || pc_input_active(PI_REWIND) != 0);
        if (rewinding_) {
            (void)history_.step_back();
            ticks_ = 0;
            return true;
        }
        if (load_slot_ >= 0) {
            load();
        }
        const bool saveable = pc_savestate_allowed(nullptr) != 0;
        if (save_slot_ >= 0) {
            save(saveable);
        }
        if (!frozen && saveable && ++ticks_ >= kTicksPerState) {
            ticks_ = 0;
            history_.record();
        }
        return false;
    }

  private:
    void load() {
        const auto path = slot_path(load_slot_);
        load_slot_ = -1;
        const Bytes image = benefactor::state::read_image(path);
        if (image.empty()) {
            pc_toast_show(benefactor::state::read_label(path) ? "THIS SAVE IS FROM ANOTHER VERSION"
                                                              : "NO SAVED STATE",
                          1);
            return;
        }
        benefactor::state::restore(image);
        benefactor_log_write(BENEFACTOR_LOG_INFO, "savestate", "loaded %s", path.string().c_str());
        pc_toast_show("STATE LOADED", 0);
    }

    void save(bool saveable) {
        if (!saveable || !picture_ready_) {
            if (++save_wait_ > kSaveWaitTicks) {
                save_slot_ = -1;
                pc_toast_show("COULD NOT SAVE HERE", 1);
            }
            return;
        }
        const int slot = save_slot_;
        save_slot_ = -1;
        const auto path = slot_path(slot);
        const bool written = benefactor::state::write_file(path, current_title(), picture_);
        benefactor_log_write(written ? BENEFACTOR_LOG_INFO : BENEFACTOR_LOG_ERROR, "savestate",
                             "%s %s", written ? "saved" : "could not write", path.string().c_str());
        refresh(slot);
        pc_toast_show(written ? "STATE SAVED" : "SAVE FAILED", written ? 0 : 1);
    }

    std::array<PcStateSlot, PC_STATE_SLOTS> slots_{};
    benefactor::state::History history_{kHistoryBytes};
    Picture picture_;
    bool picture_ready_{};
    int save_slot_{-1};
    int save_wait_{};
    int load_slot_{-1};
    int ticks_{};
    bool held_{};
    bool rewinding_{};
};

SaveStates &states() {
    static SaveStates only;
    return only;
}

bool valid(int slot) {
    return slot >= 0 && slot < PC_STATE_SLOTS;
}

} // namespace

extern "C" {

const PcStateSlot *pc_state_slot(int slot) {
    return &states().slot(slot);
}

void pc_state_slots_refresh(void) {
    for (int slot = 0; slot < PC_STATE_SLOTS; slot++) {
        states().refresh(slot);
    }
}

void pc_state_request_save(int slot) {
    if (valid(slot)) {
        states().request_save(slot);
    }
}

void pc_state_request_load(int slot) {
    if (valid(slot)) {
        states().request_load(slot);
    }
}

int pc_save_states_tick(void) {
    return states().tick() ? 1 : 0;
}

int pc_rewinding(void) {
    return states().rewinding() ? 1 : 0;
}

void pc_rewind_hold(int held) {
    states().hold(held != 0);
}

void pc_save_states_picture(const uint32_t *argb, int width, int height) {
    states().picture(argb, width, height);
}

int pc_savestate(const char *path) {
    return benefactor::state::write_file(path, current_title(), {}) ? 0 : -1;
}

int pc_loadstate(const char *path) {
    const Bytes image = benefactor::state::read_image(path);
    if (image.empty()) {
        return -1;
    }
    benefactor::state::restore(image);
    return 0;
}

} // extern "C"
