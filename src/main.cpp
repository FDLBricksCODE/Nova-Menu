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

using namespace geode::prelude;

// ---------------- config ----------------
struct Config {
    bool noclipP1{}, noclipP2{}, noclipTint{}, jumpHack{}, hitboxes{};
    bool noDeathFx{}, noSpawnFx{}, noShake{}, noTrail{}, noWaveTrail{}, solidWave{};
    bool hidePlayer{}, hideAttempts{}, rainbowIcon{}, rainbowWave{};
    bool unlockIcons{}, unlockColors{};
    bool hudFps{}, hudCps{}, hudPercent{}, hudAttempts{}, hudClock{}, hudHits{}, hudCheat{true};
    float speed{1.f}, rainbowSpeed{1.f}, hudScale{0.45f}, hudOpacity{0.8f}, hudCorner{0.f}, theme{1.f};
    bool speedAudio{true};
} cfg;

enum Tab { Player, Global, Visual, Hud, Style, TabCount };
static char const* TAB_NAMES[] = {"Player", "Global", "Visual", "HUD", "Style"};

struct Toggle { Tab tab; char const* id; char const* name; bool Config::* value; };
static const Toggle TOGGLES[] = {
    {Player, "noclip-p1", "Noclip P1", &Config::noclipP1},
    {Player, "noclip-p2", "Noclip P2", &Config::noclipP2},
    {Player, "noclip-tint", "Noclip Hit Tint", &Config::noclipTint},
    {Player, "jump-hack", "Jump Hack", &Config::jumpHack},
    {Player, "no-death", "No Death Effect", &Config::noDeathFx},
    {Player, "no-spawn", "No Spawn Effect", &Config::noSpawnFx},
    {Global, "speed-audio", "Speed Affects Audio", &Config::speedAudio},
    {Global, "unlock-icons", "Unlock Icons", &Config::unlockIcons},
    {Global, "unlock-colors", "Unlock Colors", &Config::unlockColors},
    {Visual, "hitboxes", "Show Hitboxes", &Config::hitboxes},
    {Visual, "no-shake", "No Camera Shake", &Config::noShake},
    {Visual, "no-trail", "No Player Trail", &Config::noTrail},
    {Visual, "no-wave", "No Wave Trail", &Config::noWaveTrail},
    {Visual, "solid-wave", "Solid Wave Trail", &Config::solidWave},
    {Visual, "hide-player", "Hide Player", &Config::hidePlayer},
    {Visual, "hide-attempts", "Hide Attempts", &Config::hideAttempts},
    {Hud, "hud-fps", "FPS", &Config::hudFps},
    {Hud, "hud-cps", "CPS", &Config::hudCps},
    {Hud, "hud-percent", "Percentage", &Config::hudPercent},
    {Hud, "hud-attempts", "Session Attempts", &Config::hudAttempts},
    {Hud, "hud-clock", "Clock", &Config::hudClock},
    {Hud, "hud-hits", "Noclip Hits", &Config::hudHits},
    {Hud, "hud-cheat", "Cheat Indicator", &Config::hudCheat},
    {Style, "rainbow-icon", "Rainbow Icon", &Config::rainbowIcon},
    {Style, "rainbow-wave", "Rainbow Wave", &Config::rainbowWave},
};

struct Number { Tab tab; char const* id; char const* name; float Config::* value; float min, max, step; };
static const Number NUMBERS[] = {
    {Global, "speed", "Speedhack", &Config::speed, 0.1f, 3.f, 0.1f},
    {Hud, "hud-scale", "HUD Size", &Config::hudScale, 0.2f, 1.f, 0.05f},
    {Hud, "hud-opacity", "HUD Opacity", &Config::hudOpacity, 0.1f, 1.f, 0.1f},
    {Hud, "hud-corner", "HUD Corner (0-3)", &Config::hudCorner, 0.f, 3.f, 1.f},
    {Style, "rainbow-speed", "Rainbow Speed", &Config::rainbowSpeed, 0.2f, 5.f, 0.2f},
    {Style, "theme", "Menu Theme (1-5)", &Config::theme, 1.f, 5.f, 1.f},
};

$on_mod(Loaded) {
    for (auto& t : TOGGLES) cfg.*t.value = Mod::get()->getSavedValue<bool>(t.id, cfg.*t.value);
    for (auto& n : NUMBERS)
        cfg.*n.value = static_cast<float>(Mod::get()->getSavedValue<double>(n.id, cfg.*n.value));
}

static bool cheating() {
    return cfg.noclipP1 || cfg.noclipP2 || cfg.jumpHack || cfg.hitboxes || std::abs(cfg.speed - 1.f) > 0.001f;
}

// ---------------- menu ----------------
class NovaMenu : public geode::Popup {
    CCNode* m_page = nullptr;
    static inline NovaMenu* s_open = nullptr;

    bool init() {
        auto bg = fmt::format("GJ_square0{}.png", static_cast<int>(cfg.theme));
        if (!Popup::init(440.f, 285.f, bg.c_str())) return false;
        this->setTitle("Nova Menu");
        for (int i = 0; i < TabCount; ++i) {
            auto spr = ButtonSprite::create(TAB_NAMES[i]);
            spr->setScale(0.6f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, i](auto) { this->show(static_cast<Tab>(i)); });
            btn->setPosition({60.f + i * 80.f, 235.f});
            m_buttonMenu->addChild(btn);
        }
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
        m_page->removeAllChildren();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_page->addChild(menu);

        int i = 0;
        for (auto& t : TOGGLES) {
            if (t.tab != tab) continue;
            float x = 40.f + (i % 2) * 200.f;
            float y = 200.f - (i / 2) * 30.f;
            auto box = CCMenuItemExt::createTogglerWithStandardSprites(0.65f, [&t](CCMenuItemToggler* self) {
                cfg.*t.value = !self->isToggled(); // state flips after the callback
                Mod::get()->setSavedValue<bool>(t.id, cfg.*t.value);
            });
            box->toggle(cfg.*t.value);
            box->setPosition({x, y});
            menu->addChild(box);
            label(menu, t.name, {x + 18.f, y}, 150.f);
            ++i;
        }

        float y = 200.f - ((i + 1) / 2) * 30.f;
        for (auto& n : NUMBERS) {
            if (n.tab != tab) continue;
            label(menu, n.name, {35.f, y}, 160.f);
            auto value = label(menu, fmt::format("{:.2f}", cfg.*n.value), {270.f, y}, 60.f);
            for (int dir : {-1, 1}) {
                auto spr = ButtonSprite::create(dir < 0 ? "-" : "+");
                spr->setScale(0.6f);
                auto btn = CCMenuItemExt::createSpriteExtra(spr, [&n, value, dir](auto) {
                    float v = std::round((cfg.*n.value + dir * n.step) * 100.f) / 100.f;
                    cfg.*n.value = std::clamp(v, n.min, n.max);
                    Mod::get()->setSavedValue<double>(n.id, cfg.*n.value);
                    value->setString(fmt::format("{:.2f}", cfg.*n.value).c_str());
                });
                btn->setPosition({dir < 0 ? 245.f : 345.f, y});
                menu->addChild(btn);
            }
            y -= 28.f;
        }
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
            ret->show();
            PlatformToolbox::showCursor();
        } else delete ret;
    }
    using Popup::show;
};

static void addOpenButton(CCNode* parent) {
    auto spr = ButtonSprite::create("Nova");
    spr->setScale(0.6f);
    auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto) { NovaMenu::open(); });
    auto menu = CCMenu::createWithItem(btn);
    menu->setPosition({35.f, CCDirector::get()->getWinSize().height - 20.f});
    parent->addChild(menu, 100);
}

$on_game(Loaded) {
    listenForKeybindSettingPresses("open-menu", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) NovaMenu::open();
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
        std::deque<std::chrono::steady_clock::time_point> clicks;
        bool tainted = false, colored = false, hidden = false;
        int hits = 0, attempts = 1;
        float hue = 0.f, fps = 60.f, tint = 0.f;
        CCLayerColor* flash = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        auto f = m_fields.self();
        f->hud = CCLabelBMFont::create("", "bigFont.fnt");
        m_uiLayer->addChild(f->hud, 100);
        f->flash = CCLayerColor::create({255, 0, 0, 0});
        m_uiLayer->addChild(f->flash, 99);
        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool skip = player == m_player2 ? cfg.noclipP2 : cfg.noclipP1;
        if (skip && object != m_anticheatSpike) {
            m_fields->tainted = true;
            m_fields->hits++;
            if (cfg.noclipTint) m_fields->tint = 80.f;
            return;
        }
        bool test = m_isTestMode;
        if (m_fields->tainted) m_isTestMode = true;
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
        f->hits = 0;
        f->attempts++;
        f->clicks.clear();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto f = m_fields.self();
        if (cheating()) f->tainted = true;

        f->hue = std::fmod(f->hue + dt * cfg.rainbowSpeed * 0.2f, 1.f);
        auto rgb = [&](float offset) {
            auto wave = [&](float o) {
                return static_cast<GLubyte>(127.5f + 127.5f * std::sin((f->hue + offset + o) * 6.2831853f));
            };
            return ccColor3B{wave(0.f), wave(0.333f), wave(0.666f)};
        };

        for (auto p : {m_player1, m_player2}) {
            if (!p) continue;
            if (cfg.rainbowIcon) {
                p->setColor(rgb(0.f));
                p->setSecondColor(rgb(0.5f));
            }
            if (p->m_waveTrail) {
                if (cfg.noWaveTrail) p->m_waveTrail->setVisible(false);
                if (cfg.solidWave) p->m_waveTrail->m_isSolid = true;
                if (cfg.rainbowWave) p->m_waveTrail->setColor(rgb(0.25f));
            }
        }
        if (f->colored && !cfg.rainbowIcon) {
            auto gm = GameManager::get();
            auto a = gm->colorForIdx(gm->getPlayerColor());
            auto b = gm->colorForIdx(gm->getPlayerColor2());
            m_player1->setColor(a); m_player1->setSecondColor(b);
            m_player2->setColor(b); m_player2->setSecondColor(a);
        }
        f->colored = cfg.rainbowIcon;

        if (cfg.hidePlayer || f->hidden) {
            m_player1->setVisible(!cfg.hidePlayer);
            if (cfg.hidePlayer) m_player2->setVisible(false);
            f->hidden = cfg.hidePlayer;
        }
        if (m_attemptLabel) m_attemptLabel->setVisible(!cfg.hideAttempts);

        if (cfg.hitboxes) {
            m_debugDrawNode->setVisible(true);
            updateDebugDraw();
        } else if (!m_isPracticeMode) {
            m_debugDrawNode->setVisible(false);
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
        if (cfg.hudCheat) text += f->tainted ? "[CHEATING]\n" : "[CLEAN]\n";
        if (cfg.hudFps) text += fmt::format("FPS {:.0f}\n", f->fps);
        if (cfg.hudCps) text += fmt::format("CPS {}\n", f->clicks.size());
        if (cfg.hudPercent) text += fmt::format("{:.2f}%\n", this->getCurrentPercent());
        if (cfg.hudAttempts) text += fmt::format("Attempt {}\n", f->attempts);
        if (cfg.hudHits) text += fmt::format("Hits {}\n", f->hits);
        if (cfg.hudClock) {
            std::time_t t = std::time(nullptr);
            char buf[16];
            std::strftime(buf, sizeof(buf), "%H:%M:%S\n", std::localtime(&t));
            text += buf;
        }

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
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (down)
            if (auto pl = PlayLayer::get(); pl && static_cast<GJBaseGameLayer*>(pl) == this)
                static_cast<NovaPlayLayer*>(pl)->m_fields->clicks.push_back(std::chrono::steady_clock::now());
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
