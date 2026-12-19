#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <string>
#include <unordered_map>

#include "domain/hud_text.hpp"
#include "domain/zones.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// What is always on screen (where you are) and short notices that fade away.
/// The money counter is the game's own.
class Hud final : public Feature {
public:
    explicit Hud(PlayerTasks& tasks) : tasks_(tasks) {}

    /// A second line under the zone, for whoever is guiding the player. Empty to remove it.
    void guide(IPlayer& player, const std::string& text) { screens_[player.getID()].guide = text; }

    /// A short notice in the middle of the lower half of the screen.
    void notice(IPlayer& player, const std::string& text) {
        Screen& screen = screens_[player.getID()];
        screen.noticeUntil = Time::now() + kNoticeTime;
        draw(player, screen.notice, {320.0f, 370.0f}, text, TextDrawAlignment_Center);
    }

    void onTick(TimePoint now) override {
        const bool refresh = now - lastRefresh_ >= kRefresh;
        if (refresh) lastRefresh_ = now;
        for (auto& [id, screen] : screens_) {
            IPlayer* player = tasks_.core.getPlayers().get(id);
            if (!player) continue;
            if (screen.notice >= 0 && now >= screen.noticeUntil) remove(*player, screen.notice);
        }
        if (!refresh) return;
        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            if (!tasks_.inWorld(player->getID())) continue;
            Screen& screen = screens_[player->getID()];
            const Vector3 at = player->getPosition();
            std::string where(player->getInterior() ? "Interior"
                                                    : rp::domain::zoneName(at.x, at.y));
            if (!screen.guide.empty()) where += "~n~" + screen.guide;
            if (where != screen.shown) {
                screen.shown = where;
                draw(*player, screen.zone, {88.0f, 428.0f}, where, TextDrawAlignment_Center);
            }
        }
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        screens_.erase(player.getID());  // the client drops its text draws with it
    }

private:
    static constexpr std::chrono::seconds kNoticeTime{4};
    static constexpr std::chrono::milliseconds kRefresh{1000};

    struct Screen {
        int zone = -1;
        int notice = -1;
        std::string shown;
        std::string guide;
        TimePoint noticeUntil{};
    };

    /// Creates the text the first time, updates it afterwards. "~n~" breaks lines.
    static void draw(IPlayer& player, int& id, Vector2 position, const std::string& text,
                     TextDrawAlignmentTypes alignment) {
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        // Line breaks are the one colour-code-like sequence that must survive.
        std::string plain;
        for (std::size_t from = 0;;) {
            const std::size_t at = text.find("~n~", from);
            plain += rp::domain::plainText(text.substr(from, at - from));
            if (at == std::string::npos) break;
            plain += "~n~";
            from = at + 3;
        }
        const StringView view(plain.data(), plain.size());
        if (id >= 0) {
            if (IPlayerTextDraw* existing = draws->get(id)) {
                existing->setText(view);
                existing->show();
                return;
            }
        }
        IPlayerTextDraw* created = draws->create(position, view);
        if (!created) return;
        created->setLetterSize({0.25f, 1.1f})
            .setAlignment(alignment)
            .setOutline(1)
            .setStyle(TextDrawStyle_1)
            .setColour(Colour::White());
        created->setTextSize({0.0f, 400.0f});
        created->show();
        id = created->getID();
    }

    static void remove(IPlayer& player, int& id) {
        if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) draws->release(id);
        id = -1;
    }

    PlayerTasks& tasks_;
    std::unordered_map<int, Screen> screens_;
    TimePoint lastRefresh_{};
};

}  // namespace rp::features
