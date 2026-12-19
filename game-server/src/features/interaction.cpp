#include "features/interaction.hpp"

#include "core/player_session.hpp"
#include "features/dialogs.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

std::vector<Option> Interaction::optionsFor(IPlayer& player, rp::core::SessionTicket ticket) const {
    std::vector<Option> options;
    for (const auto& provider : providers_) provider(player, ticket, options);
    if (const auto person = nearestPerson(player)) options.push_back(personOption(*person));
    return options;
}

std::vector<Option> Interaction::ofRole(IPlayer& player, rp::core::SessionTicket ticket, rp::domain::Role role) const {
    std::vector<Option> options;
    for (const auto& provider : providers_) provider(player, ticket, options);
    std::erase_if(options, [role](const Option& o) { return o.role != role; });
    return options;
}

std::optional<Option> Interaction::actionFor(IPlayer& player, rp::core::SessionTicket ticket) const {
    auto options = optionsFor(player, ticket);
    const auto candidates = candidatesOf(options);
    const bool any = rp::domain::primaryOf(candidates).has_value();
    const float vehicle = any && vehicle_ ? vehicle_(player) : -1.0f;
    const auto chosen = rp::domain::actionFor(candidates, vehicle);
    if (!chosen) return std::nullopt;
    return std::move(options[*chosen]);
}

void Interaction::attach() {
    tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
}

void Interaction::detach() {
    tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
}

void Interaction::onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) {
    if (!(newKeys & Key::SECONDARY_ATTACK) || (oldKeys & Key::SECONDARY_ATTACK)) return;
    if (player.getState() != PlayerState_OnFoot || dialogs_.isOpen(player)) return;
    const int id = player.getID();
    const auto now = Clock::now();
    if (const auto last = lastPress_.find(id);
        last != lastPress_.end() && rp::domain::tapIsRepeat(millis(now - last->second))) {
        return;
    }
    const auto ticket = tasks_.inWorld(id);
    if (!ticket) return;
    const auto action = actionFor(player, *ticket);
    if (!action) return;
    lastPress_.insert_or_assign(id, now);
    action->run(player, *ticket);
    if (acted_) acted_(player);
}

std::int64_t Interaction::millis(Clock::duration d) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
}

std::vector<rp::domain::Candidate> Interaction::candidatesOf(const std::vector<Option>& options) {
    std::vector<rp::domain::Candidate> candidates;
    candidates.reserve(options.size());
    for (const auto& o : options) candidates.push_back({o.role, o.priority, o.distance});
    return candidates;
}

std::optional<Interaction::Person> Interaction::nearestPerson(IPlayer& player) const {
    if (people_.empty()) return std::nullopt;
    std::optional<Person> best;
    for (const auto& other : neighbours(tasks_, player)) {
        IPlayer* them = tasks_.core.getPlayers().get(other.ticket.playerId);
        if (!them) continue;
        const Vector3 d = them->getPosition() - player.getPosition();
        const float distance = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        if (!best || distance < best->distance) best = Person{other, distance};
    }
    return best;
}

Option Interaction::personOption(const Person& person) const {
    const Neighbour other = person.who;
    return {"Interactuar con " + other.name,
            [this, other](IPlayer& p, rp::core::SessionTicket) { openPerson(p, other); },
            rp::domain::Role::Primary, rp::domain::priority::kPerson, person.distance};
}

void Interaction::openPerson(IPlayer& player, const Neighbour& other) const {
    IPlayer* them = tasks_.sessions.find(other.ticket) ? tasks_.core.getPlayers().get(other.ticket.playerId)
                                                       : nullptr;
    if (!them || !nextTo(player, *them)) {
        PlayerTasks::say(player, other.name + " ya no está a tu lado.");
        return;
    }
    std::vector<Option> options;
    for (const auto& provider : people_) provider(player, other, options);
    if (options.empty()) return;
    std::vector<std::string> rows;
    for (const auto& o : options) rows.push_back(o.label);
    dialogs_.list(player, other.name, rows,
                  [options = std::move(options)](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                      if (reply.item >= 0 && static_cast<std::size_t>(reply.item) < options.size()) {
                          options[reply.item].run(p, t);
                      }
                  });
}

}  // namespace rp::features
