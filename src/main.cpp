#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <chrono>
#include <cmath>
#include <ctime>
#include <deque>
#include <sstream>
#include <algorithm>
#include <functional>

using namespace geode::prelude;

// ---------------- config ----------------
struct Config {
    bool noclipP1{}, noclipP2{}, noclipTint{}, jumpHack{}, hitboxes{};
    bool noDeathFx{}, noSpawnFx{}, noShake{}, noTrail{}, noWaveTrail{}, solidWave{};
    bool hidePlayer{}, hideAttempts{}, hideUI{}, rainbowIcon{}, rainbowWave{}, customColor{};
    bool unlockIcons{}, unlockColors{}, hideButton{};
    bool hudFps{}, hudCps{}, hudPercent{}, hudAttempts{}, hudClock{}, hudHits{}, hudCheat{true};
    bool hudAccuracy{}, hudBest{}, hudLastDeath{}, hudTime{}, hudJumps{}, hudText{};
    float speed{1.f}, speedStep{0.1f}, autoCheckpoint{}, pauseAt{};
    float hudScale{0.45f}, hudOpacity{0.8f}, hudCorner{0.f};
    float rainbowSpeed{1.f}, colR{80.f}, colG{200.f}, colB{255.f};
    float slot{1.f};
    float theme{1.f}, buttonScale{0.6f}, buttonOpacity{1.f};
    bool speedAudio{true};
} cfg;

enum Tab { Player, Practice, Bot, Global, Visual, Hud, Colors, Style, TabCount };
static char const* TAB_NAMES[] = {"Player", "Practice", "Bot", "Global", "Visual", "HUD", "Colors", "Style"};

struct Toggle { Tab tab; char const* id; char const* name; bool Config::* value; };
static const Toggle TOGGLES[] = {
    {Player, "noclip-p1", "Noclip P1", &Config::noclipP1},
    {Player, "noclip-p2", "Noclip P2", &Config::noclipP2},
    {Player, "noclip-tint", "Noclip Hit Flash", &Config::noclipTint},
    {Player, "jump-hack", "Jump Hack", &Config::jumpHack},
    {Player, "no-death", "No Death Effect", &Config::noDeathFx},
    {Player, "no-spawn", "No Spawn Effect", &Config::noSpawnFx},
    {Practice, "hitboxes", "Show Hitboxes", &Config::hitboxes},
    {Global, "speed-audio", "Speed Affects Audio", &Config::speedAudio},
    {Global, "unlock-icons", "Unlock Icons", &Config::unlockIcons},
    {Global, "unlock-colors", "Unlock Colors", &Config::unlockColors},
    {Visual, "no-shake", "No Camera Shake", &Config::noShake},
    {Visual, "no-trail", "No Player Trail", &Config::noTrail},
    {Visual, "no-wave", "No Wave Trail", &Config::noWaveTrail},
    {Visual, "solid-wave", "Solid Wave Trail", &Config::solidWave},
    {Visual, "hide-player", "Hide Player", &Config::hidePlayer},
    {Visual, "hide-attempts", "Hide Attempts", &Config::hideAttempts},
    {Visual, "hide-ui", "Hide Game UI", &Config::hideUI},
    {Hud, "hud-cheat", "Cheat Status", &Config::hudCheat},
    {Hud, "hud-fps", "FPS", &Config::hudFps},
    {Hud, "hud-cps", "CPS", &Config::hudCps},
    {Hud, "hud-percent", "Percent", &Config::hudPercent},
    {Hud, "hud-best", "Best %", &Config::hudBest},
    {Hud, "hud-last-death", "Last Death", &Config::hudLastDeath},
    {Hud, "hud-attempts", "Attempts", &Config::hudAttempts},
    {Hud, "hud-jumps", "Jumps", &Config::hudJumps},
    {Hud, "hud-time", "Run Time", &Config::hudTime},
    {Hud, "hud-hits", "Noclip Hits", &Config::hudHits},
    {Hud, "hud-accuracy", "Accuracy", &Config::hudAccuracy},
    {Hud, "hud-clock", "Clock", &Config::hudClock},
    {Hud, "hud-text", "Custom Text", &Config::hudText},
    {Colors, "rainbow-icon", "Rainbow Icon", &Config::rainbowIcon},
    {Colors, "rainbow-wave", "Rainbow Wave", &Config::rainbowWave},
    {Colors, "custom-color", "Custom Icon Color", &Config::customColor},
    {Style, "hide-button", "Hide Nova Button", &Config::hideButton},
};

struct Number { Tab tab; char const* id; char const* name; float Config::* value; float min, max, step; };
static const Number NUMBERS[] = {
    {Practice, "auto-checkpoint", "Auto Checkpoint (sec)", &Config::autoCheckpoint, 0.f, 60.f, 1.f},
    {Practice, "pause-at", "Pause at % (0 = off)", &Config::pauseAt, 0.f, 100.f, 5.f},
    {Bot, "slot", "Macro Slot (1-9)", &Config::slot, 1.f, 9.f, 1.f},
    {Global, "speed", "Speedhack", &Config::speed, 0.1f, 3.f, 0.1f},
    {Global, "speed-step", "Speed Hotkey Step", &Config::speedStep, 0.05f, 0.5f, 0.05f},
    {Colors, "rainbow-speed", "Rainbow Speed", &Config::rainbowSpeed, 0.2f, 5.f, 0.2f},
    {Colors, "col-r", "Color Red", &Config::colR, 0.f, 255.f, 15.f},
    {Colors, "col-g", "Color Green", &Config::colG, 0.f, 255.f, 15.f},
    {Colors, "col-b", "Color Blue", &Config::colB, 0.f, 255.f, 15.f},
    {Style, "theme", "Menu Theme (1-5)", &Config::theme, 1.f, 5.f, 1.f},
    {Style, "button-scale", "Nova Button Size", &Config::buttonScale, 0.3f, 1.f, 0.1f},
    {Style, "button-opacity", "Nova Button Opacity", &Config::buttonOpacity, 0.1f, 1.f, 0.1f},
    {Style, "hud-scale", "HUD Size", &Config::hudScale, 0.2f, 1.f, 0.05f},
    {Style, "hud-opacity", "HUD Opacity", &Config::hudOpacity, 0.1f, 1.f, 0.1f},
    {Style, "hud-corner", "HUD Corner (0-3)", &Config::hudCorner, 0.f, 3.f, 1.f},
};

static std::string fmtNum(Number const& n, float v) {
    return n.step >= 1.f ? fmt::format("{:.0f}", v) : fmt::format("{:.2f}", v);
}

$on_mod(Loaded) {
    for (auto& t : TOGGLES) cfg.*t.value = Mod::get()->getSavedValue<bool>(t.id, cfg.*t.value);
    for (auto& n : NUMBERS)
        cfg.*n.value = static_cast<float>(Mod::get()->getSavedValue<double>(n.id, cfg.*n.value));
}

static void saveAll() {
    for (auto& t : TOGGLES) Mod::get()->setSavedValue<bool>(t.id, cfg.*t.value);
    for (auto& n : NUMBERS) Mod::get()->setSavedValue<double>(n.id, cfg.*n.value);
}

// ---------------- macro bot ----------------
enum class BotMode { Off, Record, Play };
struct MacroEvent { int frame; int button; bool down; bool p1; };
struct MacroState {
    BotMode mode = BotMode::Off;
    std::vector<MacroEvent> events;
    size_t idx = 0;
    int step = 0;
} macro;

static std::filesystem::path macroDir() {
    auto dir = Mod::get()->getSaveDir() / "macros";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

static int currentLevelId() {
    auto pl = PlayLayer::get();
    return pl && pl->m_level ? pl->m_level->m_levelID.value() : 0;
}

static std::filesystem::path macroPath(bool json) {
    return macroDir() / fmt::format("{}_{}.{}", currentLevelId(), static_cast<int>(cfg.slot), json ? "json" : "nova");
}

static std::string saveMacro(bool json) {
    if (macro.events.empty()) return "Nothing to save: record a macro first";
    std::string out;
    if (json) {
        out = fmt::format("{{\n  \"format\": \"nova\",\n  \"version\": 1,\n  \"level\": {},\n  \"events\": [\n", currentLevelId());
        for (size_t i = 0; i < macro.events.size(); ++i) {
            auto& e = macro.events[i];
            out += fmt::format("    {{\"frame\": {}, \"button\": {}, \"down\": {}, \"player1\": {}}}{}\n",
                e.frame, e.button, e.down ? "true" : "false", e.p1 ? "true" : "false",
                i + 1 < macro.events.size() ? "," : "");
        }
        out += "  ]\n}\n";
    } else {
        out = fmt::format("NOVA 1\n# frame button down player1\nlevel {}\n", currentLevelId());
        for (auto& e : macro.events) out += fmt::format("{} {} {} {}\n", e.frame, e.button, e.down ? 1 : 0, e.p1 ? 1 : 0);
    }
    auto path = macroPath(json);
    auto res = utils::file::writeString(path, out);
    if (res.isErr()) return "Save failed: " + res.unwrapErr();
    return fmt::format("Saved {} events to {}", macro.events.size(), path.filename().string());
}

static std::string loadMacro(bool json) {
    auto path = macroPath(json);
    std::vector<MacroEvent> loaded;
    if (json) {
        auto res = utils::file::readJson(path);
        if (res.isErr()) return "Load failed: " + res.unwrapErr();
        auto value = res.unwrap();
        auto arr = value["events"].asArray();
        if (arr.isErr()) return "Invalid macro: no events array";
        for (auto& ev : arr.unwrap()) {
            loaded.push_back({
                static_cast<int>(ev["frame"].asInt().unwrapOr(0)),
                static_cast<int>(ev["button"].asInt().unwrapOr(1)),
                ev["down"].asBool().unwrapOr(false),
                ev["player1"].asBool().unwrapOr(true)
            });
        }
    } else {
        auto res = utils::file::readString(path);
        if (res.isErr()) return "Load failed: " + res.unwrapErr();
        std::istringstream in(res.unwrap());
        std::string line;
        if (!std::getline(in, line) || line.rfind("NOVA", 0) != 0) return "Not a .nova file";
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#' || line.rfind("level", 0) == 0) continue;
            std::istringstream ls(line);
            int frame, button, down, p1;
            if (ls >> frame >> button >> down >> p1) loaded.push_back({frame, button, down != 0, p1 != 0});
        }
    }
    std::stable_sort(loaded.begin(), loaded.end(), [](auto& a, auto& b) { return a.frame < b.frame; });
    macro.events = std::move(loaded);
    macro.idx = 0;
    return fmt::format("Loaded {} events from {}", macro.events.size(), path.filename().string());
}

static void setBotMode(BotMode mode) {
    macro.mode = mode;
    macro.idx = 0;
    if (mode == BotMode::Record) macro.events.clear();
    char const* msg = mode == BotMode::Record ? "Recording: restart the level to begin"
                    : mode == BotMode::Play   ? "Playback: restart the level to begin"
                                              : "Bot off";
    Notification::create(msg, NotificationIcon::None, 1.f)->show();
}

static std::string botStatus() {
    char const* m = macro.mode == BotMode::Record ? "RECORDING" : macro.mode == BotMode::Play ? "PLAYING" : "idle";
    return fmt::format("Bot: {} | {} events | slot files go in the macros folder", m, macro.events.size());
}

static bool cheating() {
    return cfg.noclipP1 || cfg.noclipP2 || cfg.jumpHack || cfg.hitboxes || macro.mode == BotMode::Play ||
           std::abs(cfg.speed - 1.f) > 0.001f;
}

// ---------------- menu ----------------
class NovaMenu : public geode::Popup {
    CCNode* m_page = nullptr;
    Tab m_tab = Player;
    static inline NovaMenu* s_open = nullptr;

    bool init() {
        auto bg = fmt::format("GJ_square0{}.png", static_cast<int>(cfg.theme));
        if (!Popup::init(440.f, 300.f, bg.c_str())) return false;
        this->setTitle("Nova Menu");
        for (int i = 0; i < TabCount; ++i) {
            auto spr = ButtonSprite::create(TAB_NAMES[i]);
            spr->setScale(0.42f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, i](auto) { this->show(static_cast<Tab>(i)); });
            btn->setPosition({42.f + i * 51.f, 252.f});
            m_buttonMenu->addChild(btn);
        }
        auto reset = ButtonSprite::create("Reset All");
        reset->setScale(0.45f);
        auto resetBtn = CCMenuItemExt::createSpriteExtra(reset, [this](auto) {
            cfg = Config{};
            saveAll();
            this->show(m_tab);
        });
        resetBtn->setPosition({385.f, 18.f});
        m_buttonMenu->addChild(resetBtn);
        m_page = CCNode::create();
        m_mainLayer->addChild(m_page);
        this->show(Player);
        return true;
    }

    CCLabelBMFont* label(CCMenu* menu, std::string const& text, CCPoint pos, float width) {
        auto l = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        l->setAnchorPoint({0.f, 0.5f});
        l->limitLabelWidth(width, 0.45f, 0.1f);
        l->setPosition(pos);
        menu->addChild(l);
        return l;
    }

    void show(Tab tab) {
        m_tab = tab;
        m_page->removeAllChildren();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_page->addChild(menu);

        int cols = tab == Hud ? 3 : 2;
        float colW = tab == Hud ? 135.f : 200.f;
        float labelW = tab == Hud ? 85.f : 150.f;
        float top = 212.f, rowH = 28.f;

        int i = 0;
        for (auto& t : TOGGLES) {
            if (t.tab != tab) continue;
            float x = 35.f + (i % cols) * colW;
            float y = top - (i / cols) * rowH;
            auto box = CCMenuItemExt::createTogglerWithStandardSprites(0.6f, [&t](CCMenuItemToggler* self) {
                cfg.*t.value = !self->isToggled(); // state flips after the callback
                Mod::get()->setSavedValue<bool>(t.id, cfg.*t.value);
            });
            box->toggle(cfg.*t.value);
            box->setPosition({x, y});
            menu->addChild(box);
            label(menu, t.name, {x + 16.f, y}, labelW);
            ++i;
        }

        float y = top - ((i + cols - 1) / cols) * rowH;
        for (auto& n : NUMBERS) {
            if (n.tab != tab) continue;
            label(menu, n.name, {30.f, y}, 175.f);
            auto value = label(menu, fmtNum(n, cfg.*n.value), {300.f, y}, 50.f);
            for (int dir : {-1, 1}) {
                auto spr = ButtonSprite::create(dir < 0 ? "-" : "+");
                spr->setScale(0.5f);
                auto btn = CCMenuItemExt::createSpriteExtra(spr, [&n, value, dir](auto) {
                    float v = std::round((cfg.*n.value + dir * n.step) * 100.f) / 100.f;
                    cfg.*n.value = std::clamp(v, n.min, n.max);
                    Mod::get()->setSavedValue<double>(n.id, cfg.*n.value);
                    value->setString(fmtNum(n, cfg.*n.value).c_str());
                });
                btn->setPosition({dir < 0 ? 262.f : 375.f, y});
                menu->addChild(btn);
            }
            y -= rowH;
        }
        if (tab == Bot) buildBot(menu);
    }

    void buildBot(CCMenu* menu) {
        auto status = label(menu, botStatus(), {30.f, 48.f}, 380.f);
        auto setStatus = [status](std::string text) {
            status->setString(text.c_str());
            status->limitLabelWidth(380.f, 0.45f, 0.1f);
        };

        struct Row { char const* name; BotMode mode; float x; };
        for (auto row : {Row{"Record", BotMode::Record, 35.f}, Row{"Play", BotMode::Play, 235.f}}) {
            auto box = CCMenuItemExt::createTogglerWithStandardSprites(0.6f, [this, row](CCMenuItemToggler* self) {
                bool on = !self->isToggled();
                setBotMode(on ? row.mode : BotMode::Off);
                Ref<NovaMenu> keep = this;
                queueInMainThread([keep] { keep->show(Bot); });
            });
            box->toggle(macro.mode == row.mode);
            box->setPosition({row.x, 184.f});
            menu->addChild(box);
            label(menu, row.name, {row.x + 16.f, 184.f}, 120.f);
        }

        auto button = [&](char const* text, CCPoint pos, std::function<void()> fn) {
            auto spr = ButtonSprite::create(text);
            spr->setScale(0.5f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [fn](auto) { fn(); });
            btn->setPosition(pos);
            menu->addChild(btn);
        };
        button("Save .nova", {110.f, 148.f}, [setStatus] { setStatus(saveMacro(false)); });
        button("Save .json", {270.f, 148.f}, [setStatus] { setStatus(saveMacro(true)); });
        button("Load .nova", {110.f, 112.f}, [setStatus] { setStatus(loadMacro(false)); });
        button("Load .json", {270.f, 112.f}, [setStatus] { setStatus(loadMacro(true)); });
        button("Open Folder", {110.f, 76.f}, [] { utils::file::openFolder(macroDir()); });
        button("Clear Macro", {270.f, 76.f}, [setStatus] {
            macro.events.clear();
            macro.idx = 0;
            setStatus("Macro cleared");
        });
    }

public:
    ~NovaMenu() override { if (s_open == this) s_open = nullptr; }

    static void open() {
        if (s_open) return;
        if (auto pl = PlayLayer::get(); pl && !pl->m_isPaused) pl->pauseGame(false);
        auto ret = new NovaMenu;
        if (ret->init()) {
            ret->autorelease();
            s_open = ret;
            ret->Popup::show();
            PlatformToolbox::showCursor();
        } else delete ret;
    }
};

static void addOpenButton(CCNode* parent) {
    if (cfg.hideButton) return;
    auto spr = ButtonSprite::create("Nova");
    spr->setScale(cfg.buttonScale);
    spr->setOpacity(static_cast<GLubyte>(cfg.buttonOpacity * 255));
    auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto) { NovaMenu::open(); });
    auto menu = CCMenu::createWithItem(btn);
    menu->setPosition({35.f, CCDirector::get()->getWinSize().height - 20.f});
    parent->addChild(menu, 100);
}

static void changeSpeed(float delta) {
    cfg.speed = std::clamp(std::round((cfg.speed + delta) * 100.f) / 100.f, 0.1f, 3.f);
    Mod::get()->setSavedValue<double>("speed", cfg.speed);
    Notification::create(fmt::format("Speed: {:.2f}x", cfg.speed), NotificationIcon::None, 0.8f)->show();
}

$on_game(Loaded) {
    listenForKeybindSettingPresses("open-menu", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) NovaMenu::open();
    });
    listenForKeybindSettingPresses("toggle-noclip", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        bool on = !(cfg.noclipP1 && cfg.noclipP2);
        cfg.noclipP1 = cfg.noclipP2 = on;
        Mod::get()->setSavedValue<bool>("noclip-p1", on);
        Mod::get()->setSavedValue<bool>("noclip-p2", on);
        Notification::create(on ? "Noclip ON" : "Noclip OFF", NotificationIcon::None, 0.8f)->show();
    });
    listenForKeybindSettingPresses("bot-record", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) setBotMode(macro.mode == BotMode::Record ? BotMode::Off : BotMode::Record);
    });
    listenForKeybindSettingPresses("bot-play", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) setBotMode(macro.mode == BotMode::Play ? BotMode::Off : BotMode::Play);
    });
    listenForKeybindSettingPresses("speed-down", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) changeSpeed(-cfg.speedStep);
    });
    listenForKeybindSettingPresses("speed-up", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) changeSpeed(cfg.speedStep);
    });
}

class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        addOpenButton(this);
        return true;
    }
};

class $modify(PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        addOpenButton(this);
    }
};

// ---------------- gameplay ----------------
class $modify(NovaPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* hud = nullptr;
        CCLayerColor* flash = nullptr;
        std::deque<std::chrono::steady_clock::time_point> clicks;
        bool tainted = false, colored = false, hidden = false, hitFrame = false, pausedOnce = false;
        int hits = 0, attempts = 1, jumps = 0, frames = 0, hitFrames = 0;
        float hue = 0.f, fps = 60.f, tint = 0.f, runTime = 0.f, cpTimer = 0.f, lastDeath = 0.f;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        auto f = m_fields.self();
        f->hud = CCLabelBMFont::create("", "bigFont.fnt");
        this->addChild(f->hud, 1000);
        f->flash = CCLayerColor::create({255, 0, 0, 0});
        this->addChild(f->flash, 998);
        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto f = m_fields.self();
        bool skip = player == m_player2 ? cfg.noclipP2 : cfg.noclipP1;
        if (skip && object != m_anticheatSpike) {
            f->tainted = true;
            f->hitFrame = true;
            f->hits++;
            if (cfg.noclipTint) f->tint = 80.f;
            return;
        }
        f->lastDeath = this->getCurrentPercent();
        bool test = m_isTestMode;
        if (f->tainted) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = test;
    }

    void levelComplete() {
        bool test = m_isTestMode;
        if (m_fields->tainted || cheating()) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = test;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto f = m_fields.self();
        f->tainted = cheating();
        f->attempts++;
        f->hits = f->jumps = f->frames = f->hitFrames = 0;
        f->runTime = f->cpTimer = 0.f;
        f->pausedOnce = false;
        f->clicks.clear();

        int step = m_gameState.m_currentProgress;
        if (macro.mode == BotMode::Record) {
            if (step <= 0) macro.events.clear();
            else std::erase_if(macro.events, [step](MacroEvent const& e) { return e.frame >= step; });
        } else if (macro.mode == BotMode::Play) {
            macro.idx = std::lower_bound(macro.events.begin(), macro.events.end(), step,
                [](MacroEvent const& e, int s) { return e.frame < s; }) - macro.events.begin();
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto f = m_fields.self();
        if (cheating()) f->tainted = true;

        f->frames++;
        if (f->hitFrame) { f->hitFrames++; f->hitFrame = false; }
        f->runTime += dt;

        // colors
        f->hue = std::fmod(f->hue + dt * cfg.rainbowSpeed * 0.2f, 1.f);
        auto rgb = [&](float offset) {
            auto wave = [&](float o) {
                return static_cast<GLubyte>(127.5f + 127.5f * std::sin((f->hue + offset + o) * 6.2831853f));
            };
            return ccColor3B{wave(0.f), wave(0.333f), wave(0.666f)};
        };
        ccColor3B custom{static_cast<GLubyte>(cfg.colR), static_cast<GLubyte>(cfg.colG), static_cast<GLubyte>(cfg.colB)};
        ccColor3B customAlt{static_cast<GLubyte>(cfg.colR / 2), static_cast<GLubyte>(cfg.colG / 2), static_cast<GLubyte>(cfg.colB / 2)};
        bool recolor = cfg.rainbowIcon || cfg.customColor;

        for (auto p : {m_player1, m_player2}) {
            if (!p) continue;
            if (cfg.rainbowIcon) {
                p->setColor(rgb(0.f));
                p->setSecondColor(rgb(0.5f));
            } else if (cfg.customColor) {
                p->setColor(custom);
                p->setSecondColor(customAlt);
            }
            if (p->m_waveTrail) {
                if (cfg.noWaveTrail) p->m_waveTrail->setVisible(false);
                if (cfg.solidWave) p->m_waveTrail->m_isSolid = true;
                if (cfg.rainbowWave) p->m_waveTrail->setColor(rgb(0.25f));
                else if (cfg.customColor) p->m_waveTrail->setColor(custom);
            }
        }
        if (f->colored && !recolor) {
            auto gm = GameManager::get();
            auto a = gm->colorForIdx(gm->getPlayerColor());
            auto b = gm->colorForIdx(gm->getPlayerColor2());
            m_player1->setColor(a); m_player1->setSecondColor(b);
            m_player2->setColor(b); m_player2->setSecondColor(a);
        }
        f->colored = recolor;

        // visibility
        if (cfg.hidePlayer || f->hidden) {
            m_player1->setVisible(!cfg.hidePlayer);
            if (cfg.hidePlayer) m_player2->setVisible(false);
            f->hidden = cfg.hidePlayer;
        }
        if (m_attemptLabel) m_attemptLabel->setVisible(!cfg.hideAttempts);
        m_uiLayer->setVisible(!cfg.hideUI);

        if (cfg.hitboxes) {
            m_debugDrawNode->setVisible(true);
            updateDebugDraw();
        } else if (!m_isPracticeMode) {
            m_debugDrawNode->setVisible(false);
        }

        // practice tools
        if (m_isPracticeMode && cfg.autoCheckpoint > 0.f && !m_player1->m_isDead) {
            f->cpTimer += dt;
            if (f->cpTimer >= cfg.autoCheckpoint) {
                f->cpTimer = 0.f;
                this->createCheckpoint();
            }
        }
        if (cfg.pauseAt > 0.f && !f->pausedOnce && !m_isPaused && this->getCurrentPercent() >= cfg.pauseAt) {
            f->pausedOnce = true;
            this->pauseGame(true);
        }

        f->tint = std::max(0.f, f->tint - dt * 300.f);
        f->flash->setOpacity(static_cast<GLubyte>(f->tint));
        updateHud();
    }

    void updateHud() {
        auto f = m_fields.self();
        auto now = std::chrono::steady_clock::now();
        while (!f->clicks.empty() && now - f->clicks.front() > std::chrono::seconds(1)) f->clicks.pop_front();

        float real = CCDirector::get()->getDeltaTime();
        if (real > 0.f) f->fps += (1.f / real - f->fps) * 0.05f;

        std::string text;
        if (macro.mode == BotMode::Record) text += fmt::format("REC {} events\n", macro.events.size());
        if (macro.mode == BotMode::Play) text += fmt::format("PLAY {}/{}\n", macro.idx, macro.events.size());
        if (cfg.hudCheat) text += f->tainted ? "[CHEATING]\n" : "[CLEAN]\n";
        if (cfg.hudFps) text += fmt::format("FPS {:.0f}\n", f->fps);
        if (cfg.hudCps) text += fmt::format("CPS {}\n", f->clicks.size());
        if (cfg.hudPercent) text += fmt::format("{:.2f}%\n", this->getCurrentPercent());
        if (cfg.hudBest) text += fmt::format("Best {}%\n", m_level->m_normalPercent.value());
        if (cfg.hudLastDeath) text += fmt::format("Last death {:.0f}%\n", f->lastDeath);
        if (cfg.hudAttempts) text += fmt::format("Attempt {}\n", f->attempts);
        if (cfg.hudJumps) text += fmt::format("Jumps {}\n", f->jumps);
        if (cfg.hudTime) text += fmt::format("Time {:.1f}s\n", f->runTime);
        if (cfg.hudHits) text += fmt::format("Hits {}\n", f->hits);
        if (cfg.hudAccuracy && f->frames > 0)
            text += fmt::format("Accuracy {:.1f}%\n", 100.f * (1.f - static_cast<float>(f->hitFrames) / f->frames));
        if (cfg.hudClock) {
            std::time_t t = std::time(nullptr);
            char buf[16];
            std::strftime(buf, sizeof(buf), "%H:%M:%S\n", std::localtime(&t));
            text += buf;
        }
        if (cfg.hudText) text += Mod::get()->getSettingValue<std::string>("hud-text") + "\n";

        int corner = static_cast<int>(cfg.hudCorner); // 0 TL, 1 TR, 2 BL, 3 BR
        bool right = corner % 2, bottom = corner >= 2;
        auto size = CCDirector::get()->getWinSize();
        f->hud->setString(text.c_str());
        f->hud->setScale(cfg.hudScale);
        f->hud->setOpacity(static_cast<GLubyte>(cfg.hudOpacity * 255));
        f->hud->setAnchorPoint({right ? 1.f : 0.f, bottom ? 0.f : 1.f});
        f->hud->setPosition({right ? size.width - 5.f : 5.f, bottom ? 5.f : size.height - 5.f});
    }
};

class $modify(GJBaseGameLayer) {
    void processCommands(float dt) {
        auto pl = PlayLayer::get();
        if (pl && static_cast<GJBaseGameLayer*>(pl) == this && macro.mode != BotMode::Off) {
            macro.step = m_gameState.m_currentProgress;
            if (macro.mode == BotMode::Play) {
                while (macro.idx < macro.events.size() && macro.events[macro.idx].frame <= macro.step) {
                    auto& e = macro.events[macro.idx++];
                    GJBaseGameLayer::handleButton(e.down, e.button, e.p1);
                }
            }
        }
        GJBaseGameLayer::processCommands(dt);
    }
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (macro.mode == BotMode::Record)
            if (auto pl = PlayLayer::get(); pl && static_cast<GJBaseGameLayer*>(pl) == this && !pl->m_player1->m_isDead)
                macro.events.push_back({macro.step, button, down, isPlayer1});
        if (down)
            if (auto pl = PlayLayer::get(); pl && static_cast<GJBaseGameLayer*>(pl) == this) {
                auto f = static_cast<NovaPlayLayer*>(pl)->m_fields.self();
                f->clicks.push_back(std::chrono::steady_clock::now());
                f->jumps++;
            }
    }
    void shakeCamera(float duration, float strength, float interval) {
        if (!cfg.noShake) GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

class $modify(PlayerObject) {
    bool pushButton(PlayerButton button) {
        if (cfg.jumpHack && button == PlayerButton::Jump && PlayLayer::get()) m_isOnGround = true;
        return PlayerObject::pushButton(button);
    }
    void playDeathEffect() { if (!cfg.noDeathFx) PlayerObject::playDeathEffect(); }
    void playSpawnEffect() { if (!cfg.noSpawnFx) PlayerObject::playSpawnEffect(); }
    void activateStreak() { if (!cfg.noTrail) PlayerObject::activateStreak(); }
};

class $modify(GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        return cfg.unlockIcons || GameManager::isIconUnlocked(id, type);
    }
    bool isColorUnlocked(int id, UnlockType type) {
        return cfg.unlockColors || GameManager::isColorUnlocked(id, type);
    }
};

class $modify(cocos2d::CCScheduler) {
    void update(float dt) {
        static float pitch = 1.f;
        float wanted = cfg.speedAudio ? cfg.speed : 1.f;
        if (wanted != pitch) {
            if (auto audio = FMODAudioEngine::sharedEngine(); audio && audio->m_system) {
                FMOD::ChannelGroup* master = nullptr;
                audio->m_system->getMasterChannelGroup(&master);
                if (master) { master->setPitch(wanted); pitch = wanted; }
            }
        }
        CCScheduler::update(dt * cfg.speed);
    }
};
