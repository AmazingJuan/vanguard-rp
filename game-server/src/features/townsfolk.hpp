#pragma once

#include <sdk.hpp>

#include <Server/Components/Actors/actors.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <string>
#include <vector>

#include "domain/board_text.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"
#include "infrastructure/board_gateway.hpp"

namespace rp::features {

/// The neighbours who ask for errands, standing where the backend says. The game
/// only places them and carries their words: what they say and ask is decided
/// there. They are not hurt and do not move.
class Townsfolk final : public Feature {
public:
    Townsfolk(PlayerTasks& tasks, rp::infrastructure::BoardGateway& board, IActorsComponent*& actors,
              ITextLabelsComponent*& labels, Interaction& interaction, Gps& gps)
        : tasks_(tasks), board_(board), actors_(actors), labels_(labels), interaction_(interaction), gps_(gps) {}

    void attach() override {
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (player.getInterior() != 0 || player.getVirtualWorld() != 0) return;
            for (const auto& who : people_) {
                if (!within(player.getPosition(), who.at, reach_ + 1.0f)) continue;
                options.push_back({"Hablar con " + who.name,
                                   [this, id = who.id](IPlayer& p, rp::core::SessionTicket t) { talk(p, t, id); }});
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
                                                           std::string(rp::domain::theme::kTagMuted) + n.place());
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
                namespace theme = rp::domain::theme;
                for (const auto& line : said.lines()) {
                    bool first = true;
                    for (const auto& part : rp::domain::wrap(line, 100, said.name().size() + 2)) {
                        PlayerTasks::say(p, first ? said.name() + ": " + part : part, theme::kGold);
                        first = false;
                    }
                }
                if (!said.mark_name().empty() && said.has_mark() && !gps_.marked(p)) {
                    const auto& m = said.mark();
                    gps_.guideTo(p, {said.mark_name(), {m.x(), m.y(), m.z()}});
                }
            });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::BoardGateway& board_;
    IActorsComponent*& actors_;
    ITextLabelsComponent*& labels_;
    Interaction& interaction_;
    Gps& gps_;
    std::vector<Person> people_;
    float reach_ = 4.0f;
    bool loaded_ = false;
    TimePoint nextLoad_{};
    TimePoint nextPose_{};
};

}  // namespace rp::features
