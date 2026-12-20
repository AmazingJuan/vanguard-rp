#include <sdk.hpp>

#include <Server/Components/Actors/actors.hpp>
#include <Server/Components/Checkpoints/checkpoints.hpp>
#include <Server/Components/Classes/classes.hpp>
#include <Server/Components/Dialogs/dialogs.hpp>
#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextDraws/textdraws.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>
#include <Server/Components/Vehicles/vehicles.hpp>

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "core/async_dispatcher.hpp"
#include "core/session_registry.hpp"
#include "features/anticheat.hpp"
#include "features/board.hpp"
#include "features/crates.hpp"
#include "features/dialogs.hpp"
#include "features/doors.hpp"
#include "features/entry_flow.hpp"
#include "features/feed.hpp"
#include "features/fishing.hpp"
#include "features/gps.hpp"
#include "features/guide.hpp"
#include "features/hand.hpp"
#include "features/help.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/inventory.hpp"
#include "features/key_hints.hpp"
#include "features/landmarks.hpp"
#include "features/lying_objects.hpp"
#include "features/medical.hpp"
#include "features/moderation.hpp"
#include "features/money.hpp"
#include "features/panels.hpp"
#include "features/persistence.hpp"
#include "features/personal_window.hpp"
#include "features/player_tasks.hpp"
#include "features/respawn.hpp"
#include "features/roleplay_chat.hpp"
#include "features/scenery.hpp"
#include "features/session_keeper.hpp"
#include "features/skill_bar.hpp"
#include "features/social.hpp"
#include "features/spectator.hpp"
#include "features/spots.hpp"
#include "features/staff_commands.hpp"
#include "features/telemetry.hpp"
#include "features/teleport.hpp"
#include "features/townsfolk.hpp"
#include "features/vehicle_menu.hpp"
#include "features/vehicles.hpp"
#include "features/weapons.hpp"
#include "features/work.hpp"
#include "features/world_time.hpp"
#include "infrastructure/account_gateway.hpp"
#include "infrastructure/admin_gateway.hpp"
#include "infrastructure/board_gateway.hpp"
#include "infrastructure/character_gateway.hpp"
#include "infrastructure/economy_gateway.hpp"
#include "infrastructure/guide_gateway.hpp"
#include "infrastructure/inventory_gateway.hpp"
#include "infrastructure/job_gateway.hpp"
#include "infrastructure/moderation_gateway.hpp"
#include "infrastructure/rpc.hpp"
#include "infrastructure/scenery_gateway.hpp"
#include "infrastructure/vehicle_gateway.hpp"
#include "infrastructure/work_gateway.hpp"
#include "infrastructure/world_gateway.hpp"

namespace {

std::string env(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return value ? value : fallback;
}

/// Composition root: builds the features and forwards open.mp events to them.
class RpCoreComponent final : public IComponent,
                              public CoreEventHandler,
                              public PlayerConnectEventHandler {
public:
    PROVIDE_UID(0x7A4E6A5264C07E01);

    StringView componentName() const override { return "vanguard-rp"; }
    SemanticVersion componentVersion() const override { return SemanticVersion(0, 1, 0, 0); }

    void onLoad(ICore* core) override { core_ = core; }

    void onInit(IComponentList* components) override {
        dialogs_ = components->queryComponent<IDialogsComponent>();
        classes_ = components->queryComponent<IClassesComponent>();
        checkpoints_ = components->queryComponent<ICheckpointsComponent>();
        pickups_ = components->queryComponent<IPickupsComponent>();
        labels_ = components->queryComponent<ITextLabelsComponent>();
        actors_ = components->queryComponent<IActorsComponent>();
        vehicles_ = components->queryComponent<IVehiclesComponent>();
        textDraws_ = components->queryComponent<ITextDrawsComponent>();
        io_ = std::make_unique<rp::core::AsyncDispatcher>(4);
        io_->onError([this](const char* what) { core_->printLn("[rp] %s", what); });
        tasks_ = std::make_unique<rp::features::PlayerTasks>(*core_, sessions_, *io_);

        rpc_ = std::make_unique<rp::infrastructure::Rpc>(
            env("BACKEND_ADDRESS", "127.0.0.1:50051"), env("GRPC_SHARED_SECRET", ""),
            env("SERVER_ID", "omp-1"));
        accounts_ = std::make_unique<rp::infrastructure::AccountGateway>(*rpc_);
        characters_ = std::make_unique<rp::infrastructure::CharacterGateway>(*rpc_);

        world_ = std::make_unique<rp::infrastructure::WorldGateway>(*rpc_);

        inventory_ = std::make_unique<rp::infrastructure::InventoryGateway>(*rpc_);

        jobs_ = std::make_unique<rp::infrastructure::JobGateway>(*rpc_);

        work_ = std::make_unique<rp::infrastructure::WorkGateway>(*rpc_);

        vehicleGateway_ = std::make_unique<rp::infrastructure::VehicleGateway>(*rpc_);

        sceneryGateway_ = std::make_unique<rp::infrastructure::SceneryGateway>(*rpc_);

        guideGateway_ = std::make_unique<rp::infrastructure::GuideGateway>(*rpc_);

        boardGateway_ = std::make_unique<rp::infrastructure::BoardGateway>(*rpc_);

        admin_ = std::make_unique<rp::infrastructure::AdminGateway>(*rpc_);

        moderationGateway_ = std::make_unique<rp::infrastructure::ModerationGateway>(*rpc_);

        economy_ = std::make_unique<rp::infrastructure::EconomyGateway>(*rpc_);

        // Order matters on leave: persistence reads the player before others forget them.
        features_.push_back(std::make_unique<rp::features::SessionKeeper>(*tasks_, *accounts_));
        auto persistence = std::make_unique<rp::features::Persistence>(*tasks_, *accounts_, *characters_);
        auto anticheat = std::make_unique<rp::features::Anticheat>(*tasks_, *admin_);
        auto& saving = *persistence;
        auto& watching = *anticheat;
        features_.push_back(std::move(persistence));
        features_.push_back(std::move(anticheat));
        features_.push_back(std::make_unique<rp::features::Telemetry>(*tasks_, *rpc_));
        auto panels = std::make_unique<rp::features::Panels>(*tasks_, textDraws_, dialogs_);
        auto dialogs = std::make_unique<rp::features::Dialogs>(*tasks_, dialogs_, *panels);
        auto interaction = std::make_unique<rp::features::Interaction>(*tasks_, *dialogs);
        auto respawn = std::make_unique<rp::features::Respawn>(*tasks_, classes_);
        auto& wardrobe = *respawn;  // keeps the skin a death brings back
        auto entry = std::make_unique<rp::features::EntryFlow>(*tasks_, dialogs_, *respawn, *accounts_, *characters_);
        auto chat = std::make_unique<rp::features::RoleplayChat>(*tasks_);
        auto& entering = *entry;
        auto& talking = *chat;
        features_.push_back(std::move(entry));
        features_.push_back(std::move(respawn));
        features_.push_back(std::move(chat));
        features_.push_back(std::make_unique<rp::features::Scenery>(*tasks_, *sceneryGateway_, pickups_));
        auto spectator = std::make_unique<rp::features::Spectator>(*tasks_);
        auto staff = std::make_unique<rp::features::StaffCommands>(*tasks_, *admin_, *spectator);
        auto moderation = std::make_unique<rp::features::Moderation>(*tasks_, *moderationGateway_, *dialogs,
                                                                     *interaction, *staff);
        auto& moderating = *moderation;
        features_.push_back(std::move(spectator));
        features_.push_back(std::move(staff));

        features_.push_back(std::make_unique<rp::features::Social>(*tasks_, *interaction, talking));
        auto spots = std::make_unique<rp::features::Spots>(*tasks_, pickups_, labels_, *interaction);
        auto& placing = *spots;
        features_.push_back(std::move(spots));
        auto hud = std::make_unique<rp::features::Hud>(*tasks_);
        auto personal = std::make_unique<rp::features::PersonalWindow>(*tasks_, *panels);
        auto gps = std::make_unique<rp::features::Gps>(*tasks_, checkpoints_, *personal, *hud);
        rp::features::addLandmarks(*gps);
        auto doors = std::make_unique<rp::features::Doors>(*tasks_, *world_, placing, *dialogs, *interaction, *hud,
                                                           *gps);
        auto hand = std::make_unique<rp::features::Hand>(*tasks_);
        auto& holding = *hand;
        features_.push_back(std::move(hand));
        auto weapons = std::make_unique<rp::features::Weapons>(*tasks_, *inventory_, holding, *hud, *dialogs);
        auto& armed = *weapons;
        watching.weapons([&armed](IPlayer& p, int weapon, TimePoint now) { return armed.allows(p, weapon, now); },
                         [&armed](IPlayer& p) { armed.restore(p); });
        features_.push_back(std::move(weapons));
        auto crates = std::make_unique<rp::features::Crates>(*tasks_, *inventory_, vehicles_, holding, armed, *interaction,
                                                             *panels, *hud, talking, *doors);
        auto& loading = *crates;
        placing.blockWhen([&loading](IPlayer& p) { return loading.carrying(p); });
        features_.push_back(std::move(crates));
        saving.alsoSave([&armed, &loading](IPlayer& p, const rp::core::PlayerSession& s) {
            return [save = armed.saver(p, s), leave = loading.leaver(p, s)] {
                save();
                leave();
            };
        });
        auto lying = std::make_unique<rp::features::LyingObjects>(*tasks_);
        auto& still = *lying;
        features_.push_back(std::move(lying));
        auto inventory = std::make_unique<rp::features::Inventory>(*tasks_, *inventory_, placing, *dialogs, *panels,
                                                                   *interaction, *hud, *doors, wardrobe, talking, *personal, holding, armed, loading, still);
        auto work = std::make_unique<rp::features::Work>(*tasks_, *work_, vehicles_, placing, *interaction, *dialogs,
                                                         *hud, *gps, *panels, talking);
        auto& working = *work;
        auto guide = std::make_unique<rp::features::Guide>(*tasks_, *guideGateway_, *work, *gps, *hud);
        entering.onArrived([&g = *guide, &moderating, &pockets = *inventory](rp::core::SessionTicket ticket) {
            pockets.arrived(ticket);
            g.arrived(ticket);
            moderating.arrived(ticket);
        });
        talking.onSpoke([&g = *guide](IPlayer& player) { g.spoke(player); });
        work->onChange([&g = *guide](IPlayer& player) { g.worked(player); });
        features_.push_back(std::move(work));
        features_.push_back(std::move(guide));
        auto skillBar = std::make_unique<rp::features::SkillBar>(*tasks_);
        auto fishing = std::make_unique<rp::features::Fishing>(*tasks_, *jobs_, holding, armed, *interaction, *hud, *gps, *skillBar,
                                                               *panels, talking);
        // Nothing starts under someone who is fishing or in a skill test.
        placing.blockWhen([&f = *fishing](IPlayer& p) { return f.busy(p); });
        placing.blockWhen([&b = *skillBar](IPlayer& p) { return b.active(p); });
        features_.push_back(std::move(fishing));
        features_.push_back(std::move(skillBar));
        auto cars = std::make_unique<rp::features::Vehicles>(*tasks_, *vehicleGateway_, vehicles_, *hud);
        // F gets into a vehicle by itself: with one this close we do nothing (rp::domain::actionFor).
        interaction->vehicleDistance([&c = *cars](IPlayer& p) { return c.nearestAny(p, rp::domain::kVehicleReach); });
        features_.push_back(std::make_unique<rp::features::VehicleMenu>(*tasks_, *vehicleGateway_, *cars, placing,
                                                                        *dialogs, *hud, *gps, talking, *personal, holding, armed));
        features_.push_back(std::move(cars));
        features_.push_back(std::make_unique<rp::features::Teleport>(*tasks_, *admin_, *dialogs, *gps));
        auto help = std::make_unique<rp::features::Help>(*tasks_, *doors, *gps, *personal);
        features_.push_back(std::move(doors));
        features_.push_back(std::move(inventory));
        features_.push_back(std::move(help));
        features_.push_back(std::make_unique<rp::features::Board>(*tasks_, *boardGateway_, *personal, *gps, working));
        features_.push_back(std::make_unique<rp::features::Feed>(*tasks_, *gps));
        features_.push_back(std::make_unique<rp::features::Townsfolk>(*tasks_, *boardGateway_, actors_, labels_,
                                                                      *interaction, *gps, *panels));
        features_.push_back(std::make_unique<rp::features::KeyHints>(*tasks_, *interaction, *dialogs));
        features_.push_back(std::make_unique<rp::features::WorldTime>(*tasks_));
        features_.push_back(std::make_unique<rp::features::Medical>(*tasks_, *economy_));
        features_.push_back(std::make_unique<rp::features::Money>(*tasks_, *economy_, *interaction, *dialogs, *personal));
        features_.push_back(std::move(moderation));
        features_.push_back(std::move(gps));
        features_.push_back(std::move(hud));
        features_.push_back(std::move(dialogs));
        features_.push_back(std::move(personal));
        features_.push_back(std::move(panels));
        features_.push_back(std::move(interaction));

        core_->getEventDispatcher().addEventHandler(this);
        core_->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);
        for (auto& feature : features_) feature->attach();
    }

    /// Another component is going away: stop touching it.
    void onFree(IComponent* component) override {
        if (component == dialogs_) dialogs_ = nullptr;
        if (component == classes_) classes_ = nullptr;
        if (component == checkpoints_) checkpoints_ = nullptr;
        if (component == pickups_) pickups_ = nullptr;
        if (component == labels_) labels_ = nullptr;
        if (component == actors_) actors_ = nullptr;
        if (component == vehicles_) vehicles_ = nullptr;
        if (component == textDraws_) textDraws_ = nullptr;
    }

    void onTick(Microseconds, TimePoint now) override {
        for (auto& feature : features_) feature->onTick(now);
        tasks_->onTick(now);
        io_->drain();
    }

    void onPlayerConnect(IPlayer& player) override {
        for (auto& feature : features_) feature->onJoin(player);
    }

    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason) override {
        if (const auto* session = sessions_.current(player.getID())) {
            for (auto& feature : features_) feature->onLeave(player, *session);
        }
        sessions_.disconnect(player.getID());
    }

    void free() override {
        if (core_ && tasks_) {
            for (auto& feature : features_) feature->detach();
            core_->getPlayers().getPlayerConnectDispatcher().removeEventHandler(this);
            core_->getEventDispatcher().removeEventHandler(this);
        }
        if (io_) io_->stop();  // waits for calls in flight, which use the gateways
        delete this;
    }

    void reset() override {}

private:
    ICore* core_ = nullptr;
    IDialogsComponent* dialogs_ = nullptr;
    IClassesComponent* classes_ = nullptr;
    ICheckpointsComponent* checkpoints_ = nullptr;
    IPickupsComponent* pickups_ = nullptr;
    ITextLabelsComponent* labels_ = nullptr;
    IActorsComponent* actors_ = nullptr;
    IVehiclesComponent* vehicles_ = nullptr;
    ITextDrawsComponent* textDraws_ = nullptr;
    rp::core::SessionRegistry sessions_;
    std::unique_ptr<rp::infrastructure::Rpc> rpc_;
    std::unique_ptr<rp::infrastructure::AccountGateway> accounts_;
    std::unique_ptr<rp::infrastructure::CharacterGateway> characters_;
    std::unique_ptr<rp::infrastructure::SceneryGateway> sceneryGateway_;
    std::unique_ptr<rp::infrastructure::GuideGateway> guideGateway_;
    std::unique_ptr<rp::infrastructure::BoardGateway> boardGateway_;
    std::unique_ptr<rp::infrastructure::AdminGateway> admin_;
    std::unique_ptr<rp::infrastructure::ModerationGateway> moderationGateway_;
    std::unique_ptr<rp::infrastructure::EconomyGateway> economy_;
    std::unique_ptr<rp::infrastructure::WorldGateway> world_;
    std::unique_ptr<rp::infrastructure::InventoryGateway> inventory_;
    std::unique_ptr<rp::infrastructure::JobGateway> jobs_;
    std::unique_ptr<rp::infrastructure::WorkGateway> work_;
    std::unique_ptr<rp::infrastructure::VehicleGateway> vehicleGateway_;
    std::unique_ptr<rp::core::AsyncDispatcher> io_;
    std::unique_ptr<rp::features::PlayerTasks> tasks_;
    std::vector<std::unique_ptr<rp::features::Feature>> features_;
};

}  // namespace

COMPONENT_ENTRY_POINT() {
    return new RpCoreComponent();
}
