#include "features/social.hpp"

#include "features/interaction.hpp"
#include "features/roleplay_chat.hpp"

namespace rp::features {

Social::Social(PlayerTasks& tasks, Interaction& interaction, RoleplayChat& chat)
    : tasks_(tasks), interaction_(interaction), chat_(chat) {}

void Social::attach() {
    interaction_.addPerson([this](IPlayer&, const Neighbour& other, std::vector<Option>& options) {
        options.push_back({"Saludar a " + other.name, greet(other)});
        options.push_back({"Enseñar tu identificación a " + other.name, identify(other)});
    });
}

std::function<void(IPlayer&, rp::core::SessionTicket)> Social::greet(const Neighbour& other) {
    return with(other, [](IPlayer& p, IPlayer& them) {
        const std::string mine = nameOf(p);
        p.applyAnimation(AnimationData(4.1f, false, false, false, false, 0, "GANGS", "hndshkaa"),
                         PlayerAnimationSyncType_Sync);
        PlayerTasks::say(p, "Saludas a " + nameOf(them) + ".");
        PlayerTasks::say(them, mine + " te saluda.");
    });
}

std::function<void(IPlayer&, rp::core::SessionTicket)> Social::identify(const Neighbour& other) {
    return with(other, [this](IPlayer& p, IPlayer& them) {
        chat_.act(p, "muestra una identificación");
        PlayerTasks::say(p, "Enseñas tu identificación a " + nameOf(them) + ".");
        PlayerTasks::say(them, "Identificación: " + nameOf(p) + ".");
    });
}

std::string Social::nameOf(IPlayer& player) {
    const StringView name = player.getName();
    return std::string(name.data(), name.size());
}

}  // namespace rp::features
