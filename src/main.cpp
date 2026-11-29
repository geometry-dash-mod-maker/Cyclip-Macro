#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <fstream>
#include <vector>

using namespace geode::prelude;

struct MacroInput {
    int frame;
    int button;
    bool down;
    bool player1;
};

enum class Mode { Idle, Record, Play };

static Mode g_mode = Mode::Idle;
static std::vector<MacroInput> g_macro;
static int g_frame = 0;
static size_t g_index = 0;
static bool g_injecting = false;

static std::filesystem::path macroPath() {
    return Mod::get()->getSaveDir() / "macro.txt";
}

static void notify(std::string const& msg) {
    Notification::create(msg, NotificationIcon::None, 1.f)->show();
}

static void saveMacro() {
    std::ofstream out(macroPath());
    for (auto const& i : g_macro) {
        out << i.frame << ' ' << i.button << ' ' << i.down << ' ' << i.player1 << '\n';
    }
}

static void loadMacro() {
    g_macro.clear();
    std::ifstream in(macroPath());
    int frame, button, down, p1;
    while (in >> frame >> button >> down >> p1) {
        g_macro.push_back({frame, button, down != 0, p1 != 0});
    }
}

class $modify(MacroGameLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (g_mode == Mode::Play) {
            g_injecting = true;
            while (g_index < g_macro.size() && g_macro[g_index].frame <= g_frame) {
                auto const& i = g_macro[g_index++];
                GJBaseGameLayer::handleButton(i.down, i.button, i.player1);
            }
            g_injecting = false;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        g_frame++;
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        if (g_mode == Mode::Record && !g_injecting) {
            g_macro.push_back({g_frame, button, down, isPlayer1});
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(MacroPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        g_frame = 0;
        g_index = 0;
        if (g_mode == Mode::Record) g_macro.clear();
    }
};

$execute {
    listenForKeybindSettingPresses("record-key", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (g_mode == Mode::Record) {
            g_mode = Mode::Idle;
            saveMacro();
            notify("Recording saved (" + std::to_string(g_macro.size()) + " inputs)");
        } else {
            g_macro.clear();
            g_frame = 0;
            g_index = 0;
            g_mode = Mode::Record;
            notify("Recording... restart the attempt to begin");
        }
    });

    listenForKeybindSettingPresses("play-key", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (g_mode == Mode::Play) {
            g_mode = Mode::Idle;
            notify("Playback stopped");
        } else {
            loadMacro();
            g_frame = 0;
            g_index = 0;
            g_mode = Mode::Play;
            notify("Playback armed (" + std::to_string(g_macro.size()) + " inputs)");
        }
    });
}
