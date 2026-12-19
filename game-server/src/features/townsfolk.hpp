#pragma once

#include <sdk.hpp>

#include <Server/Components/Actors/actors.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "domain/board_text.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"
#include "infrastructure/board_gateway.hpp"

namespace rp::features {

using rp::domain::Rect;

/// The neighbours who ask for errands, standing where the backend says. The game
/// only places them and carries their words: what they say and ask is decided
/// there. They are not hurt and do not move.
class Townsfolk final : public Feature {
public:
    Townsfolk(PlayerTasks& tasks, rp::infrastructure::BoardGateway& board, IActorsComponent*& actors,
              ITextLabelsComponent*& labels, Interaction& interaction, Gps& gps, Panels& panels)
        : tasks_(tasks), board_(board), actors_(actors), labels_(labels), interaction_(interaction), gps_(gps),
          panels_(panels) {}

    void attach() override {
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (player.getInterior() != 0 || player.getVirtualWorld() != 0) return;
            for (const auto& who : people_) {
                if (!within(player.getPosition(), who.at, reach_)) continue;
                const Vector3 here = player.getPosition();
                const float dx = here.x - who.at.x, dy = here.y - who.at.y;
                options.push_back({"Hablar con " + who.name,
                                   [this, id = who.id](IPlayer& p, rp::core::SessionTicket t) { talk(p, t, id); },
                                   rp::domain::Role::Primary, rp::domain::priority::kTalk, std::sqrt(dx * dx + dy * dy)});
            }
        });
    }

    void onTick(TimePoint now) override {
        if (!loaded_ && now >= nextLoad_ && actors_) {
            nextLoad_ = now + std::chrono::seconds(40);
            tasks_.io.dispatch([this] { return board_.neighbours(); },
                               [this](rp::board::NeighboursResponse list) {
                                   if (!loaded_ && list.status() == rp::common::STATUS_CODE_OK) place(list);
                               });
        }
        // The game lets go of a pose now and then.
        if (loaded_ && now >= nextPose_) {
            nextPose_ = now + std::chrono::seconds(30);
            for (const auto& who : people_) {
                if (IActor* actor = actors_ ? actors_->get(who.actor) : nullptr) pose(*actor, who);
            }
        }
    }

    void detach() override { remove(); }

private:
    struct Person {
        std::string id;
        std::string name;
        Vector3 at;
        std::string library, move;
        int actor = 0;
        int label = -1;
    };

    void place(const rp::board::NeighboursResponse& list) {
        if (!actors_) return;
        reach_ = list.reach();
        for (const auto& n : list.neighbours()) {
            const Vector3 at{n.position().x(), n.position().y(), n.position().z()};
            IActor* actor = actors_->create(n.skin(), at, n.angle());
            if (!actor) continue;
            actor->setInvulnerable(true);
            Person who{n.id(), n.name(), at, n.anim_library(), n.anim_name(), actor->getID(), -1};
            pose(*actor, who);
            if (labels_) {
                const auto text = rp::domain::utf8ToClient(std::string(rp::domain::theme::kTagGold) + n.name() + "\n" +
                                                           std::string(rp::domain::theme::kTagMuted) + n.place() + "\n[F] Hablar");
                if (ITextLabel* label = labels_->create(StringView(text.data(), text.size()), Colour::White(),
                                                        {at.x, at.y, at.z + 1.05f}, 14.0f, 0, true)) {
                    who.label = label->getID();
                }
            }
            people_.push_back(std::move(who));
        }
        loaded_ = true;
    }

    static void pose(IActor& actor, const Person& who) {
        actor.applyAnimation(AnimationData(4.1f, true, true, true, false, 0,
                                           StringView(who.library.data(), who.library.size()),
                                           StringView(who.move.data(), who.move.size())));
    }

    void remove() {
        for (const auto& who : people_) {
            if (actors_) actors_->release(who.actor);
            if (labels_ && who.label >= 0) labels_->release(who.label);
        }
        people_.clear();
        loaded_ = false;
    }

    void talk(IPlayer& player, rp::core::SessionTicket ticket, const std::string& id) {
        const auto* session = tasks_.sessions.find(ticket);
        if (!session) return;
        const Vector3 at = player.getPosition();
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), id, at] {
                return board_.talk(who, character, id, at.x, at.y, at.z);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::board::TalkResponse said) {
                if (said.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, said.message() + ".");
                    return;
                }
                converse(p, said, 0);
            });
    }

    /// The conversation: the greeting first and, after "Seguir", what they ask or say of the errand.
    void converse(IPlayer& player, const rp::board::TalkResponse& said, int page) {
        namespace theme = rp::domain::theme;
        const Rect w = rp::domain::screen::kTalk;
        const bool errandPage = page == 1;
        const Click bye = [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); };
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window(w, said.name(), bye);
            canvas.model({w.x + 10.0f, w.y + 26.0f, 44.0f, 44.0f}, said.skin(), theme::kCard, said.name() + " (" + said.place() + ")", bye);
            canvas.text({w.x + 62.0f, w.y + 30.0f}, said.name(), 1.1f, theme::kGold);
            canvas.text({w.x + 62.0f, w.y + 46.0f}, theme::fit(said.place(), 40), 0.8f, theme::kMuted);

            float y = w.y + 78.0f;
            std::size_t shown = 0;
            const auto speak = [&](const std::string& line) {
                for (const auto& part : rp::domain::wrap(line, rp::domain::board::kSpeechChars)) {
                    if (shown++ >= rp::domain::board::kSpeechLines) return;
                    if (canvas.graphic()) canvas.text({w.x + 10.0f, y}, part, 0.9f, theme::kText);
                    else canvas.row(part, [](IPlayer&, rp::core::SessionTicket) {});
                    y += 10.0f;
                }
            };
            if (errandPage) {
                for (const auto& line : said.errand_lines()) speak(line);
            } else {
                for (const auto& line : said.lines()) speak(line);
            }

            if (errandPage && said.has_errand() && !said.errand().id().empty() && canvas.graphic()) {
                const auto& e = said.errand();
                canvas.box({w.x + 8.0f, w.y + 150.0f, w.w - 16.0f, 28.0f}, theme::kCard);
                canvas.text({w.x + 14.0f, w.y + 153.0f}, "Encargo: " + theme::fit(e.title(), 30), 0.85f, theme::kGold);
                const std::string now = e.paid() ? "Hecho, cobrado " + rp::domain::money(e.pay())
                                                 : theme::fit(e.step(), 34) + "  -  " + rp::domain::stepText(e.step_index(), e.steps()) +
                                                       "  -  " + rp::domain::money(e.pay());
                canvas.text({w.x + 14.0f, w.y + 165.0f}, now, 0.8f, theme::kText);
            }

            const float by = w.y + w.h - 24.0f;
            if (!errandPage && said.errand_lines_size() > 0) {
                canvas.button({w.x + 10.0f, by, 168.0f, 18.0f}, "SEGUIR", theme::kGold, theme::kPanel,
                              [this, said](IPlayer& p, rp::core::SessionTicket) { converse(p, said, 1); });
            } else if (said.has_mark() && !said.mark_name().empty()) {
                canvas.button({w.x + 10.0f, by, 168.0f, 18.0f}, "MARCAR EN EL GPS", theme::kGold, theme::kPanel,
                              [this, said](IPlayer& p, rp::core::SessionTicket) {
                                  panels_.close(p);
                                  const auto& m = said.mark();
                                  gps_.guideTo(p, {said.mark_name(), {m.x(), m.y(), m.z()}});
                                  PlayerTasks::say(p, "Marcado en el radar: " + said.mark_name() + ".");
                              });
            }
            canvas.button({w.x + 186.0f, by, 168.0f, 18.0f}, "ADIOS", theme::kCard, theme::kText, bye);
        });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::BoardGateway& board_;
    IActorsComponent*& actors_;
    ITextLabelsComponent*& labels_;
    Interaction& interaction_;
    Gps& gps_;
    Panels& panels_;
    std::vector<Person> people_;
    float reach_ = 2.0f;
    bool loaded_ = false;
    TimePoint nextLoad_{};
    TimePoint nextPose_{};
};

}  // namespace rp::features
