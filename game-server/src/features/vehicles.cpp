#include "features/vehicles.hpp"

#include "core/player_session.hpp"
#include "features/hud.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/vehicle_gateway.hpp"

namespace rp::features {

Vehicles::Vehicles(PlayerTasks& tasks, rp::infrastructure::VehicleGateway& gateway, IVehiclesComponent*& component,
                   Hud& hud)
    : tasks_(tasks), gateway_(gateway), component_(component), hud_(hud) {}

void Vehicles::attach() {
    if (component_) component_->getEventDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
}

void Vehicles::detach() {
    if (component_) component_->getEventDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

int Vehicles::nearest(IPlayer& player, float reach) {
    if (player.getInterior() || player.getVirtualWorld()) return 0;
    const Vector3 at = player.getPosition();
    int best = 0;
    float distance = reach * reach;
    for (const auto& [id, entry] : entries_) {
        IVehicle* v = find(entry);
        if (!v) continue;
        const Vector3 d = v->getPosition() - at;
        const float squared = d.x * d.x + d.y * d.y + d.z * d.z;
        if (squared <= distance) {
            distance = squared;
            best = id;
        }
    }
    return best;
}

float Vehicles::nearestAny(IPlayer& player, float reach) const {
    if (!component_ || player.getInterior()) return -1.0f;
    const Vector3 at = player.getPosition();
    float best = reach * reach + 1.0f;
    for (IVehicle* v : *component_) {
        if (!v || v->getVirtualWorld() != player.getVirtualWorld() || v->isDead()) continue;
        const Vector3 d = v->getPosition() - at;
        best = std::min(best, d.x * d.x + d.y * d.y + d.z * d.z);
    }
    return best <= reach * reach ? std::sqrt(best) : -1.0f;
}

bool Vehicles::stateOf(int id, rp::vehicles::VehicleState& out) {
    const auto it = entries_.find(id);
    IVehicle* v = it == entries_.end() ? nullptr : find(it->second);
    if (!v) return false;
    out = read(*v);
    return true;
}

int Vehicles::drivenBy(IPlayer& player) const {
    const auto it = driving_.find(player.getID());
    return it == driving_.end() ? 0 : it->second;
}

bool Vehicles::isOn(int id, rp::domain::Part part) {
    const auto it = entries_.find(id);
    IVehicle* v = it == entries_.end() ? nullptr : find(it->second);
    if (!v) return false;
    const VehicleParams params = v->getParams();
    return (part == rp::domain::Part::Engine ? params.engine : part == rp::domain::Part::Lights ? params.lights
                                                                                                : params.bonnet) == 1;
}

rp::domain::Wheel Vehicles::wheelOf(IPlayer& player, int id) {
    const auto it = entries_.find(id);
    rp::domain::Wheel wheel;
    if (it == entries_.end()) return wheel;
    wheel.driving = drivenBy(player) == id;
    wheel.key = holdsKey(player, it->second.data);
    wheel.fuel = it->second.data.fuel() > 0.0f;
    return wheel;
}

std::string Vehicles::switchPart(IPlayer& player, int id, rp::domain::Part part) {
    const auto it = entries_.find(id);
    IVehicle* v = it == entries_.end() ? nullptr : find(it->second);
    if (!v) return "Ponte al volante";
    const bool turnOn = !isOn(id, part);
    const std::string why = rp::domain::partDenial(part, wheelOf(player, id), turnOn);
    if (!why.empty()) return why;
    VehicleParams params = v->getParams();
    const int value = turnOn ? 1 : 0;
    if (part == rp::domain::Part::Engine) params.engine = value;
    else if (part == rp::domain::Part::Lights) params.lights = value;
    else params.bonnet = value;
    v->setParams(params);
    return {};
}

bool Vehicles::occupied(int id) {
    const auto it = entries_.find(id);
    IVehicle* v = it == entries_.end() ? nullptr : find(it->second);
    return v && (v->getDriver() || !v->getPassengers().empty());
}

void Vehicles::apply(const rp::vehicles::Vehicle& data, bool place) {
    Entry& entry = entries_[data.id()];
    entry.data = data;
    IVehicle* v = find(entry);
    if (data.impounded()) {
        despawn(entry);
        return;
    }
    if (!v) {
        spawn(entry);
        return;
    }
    if (place) restore(*v, data.state());
    entry.last = v->getPosition();
    // Only the doors (and the engine when the tank is dry): lights and bonnet are the driver's.
    VehicleParams params = v->getParams();
    params.doors = data.locked();
    if (data.fuel() <= 0.0f) params.engine = 0;
    v->setParams(params);
}

void Vehicles::remove(int id) {
    const auto it = entries_.find(id);
    if (it == entries_.end()) return;
    despawn(it->second);
    entries_.erase(it);
}

void Vehicles::onTick(TimePoint now) {
    if (!loaded_) {
        load(now);
        return;
    }
    if (now - lastLook_ >= std::chrono::seconds(1)) {
        lastLook_ = now;
        look();
    }
    if (now - lastReport_ >= kReportEvery) {
        lastReport_ = now;
        report();
    }
}

void Vehicles::onVehicleDeath(IVehicle& vehicle, IPlayer&) {
    if (Entry* entry = entryOf(vehicle)) {
        entry->destroyed = entry->dirty = true;
        lastReport_ = TimePoint{};  // report it on the next tick
    }
}

void Vehicles::onVehicleDamageStatusUpdate(IVehicle& vehicle, IPlayer&) {
    if (Entry* entry = entryOf(vehicle)) entry->dirty = true;
}

void Vehicles::onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState before) {
    if (before == PlayerState_Driver) leftWheel(player);
    if (state != PlayerState_Driver && state != PlayerState_Passenger) {
        seated_.erase(player.getID());
        return;
    }
    auto* data = queryExtension<IPlayerVehicleData>(player);
    IVehicle* v = data ? data->getVehicle() : nullptr;
    Entry* entry = v ? entryOf(*v) : nullptr;
    if (!entry) return;
    // The doors are locked for every client; this is for one that ignores it. Whoever was already in
    // (the owner locking from inside, or moving to another seat) stays.
    const auto seat = seated_.find(player.getID());
    const bool inside = (before == PlayerState_Driver || before == PlayerState_Passenger) &&
                        seat != seated_.end() && seat->second == entry->data.id();
    if (rp::domain::sendsAway(entry->data.locked(), inside)) {
        seated_.erase(player.getID());
        player.removeFromVehicle(true);
        PlayerTasks::fail(player, "Está cerrado con llave.");
        return;
    }
    seated_[player.getID()] = entry->data.id();
    if (state != PlayerState_Driver) return;
    driving_[player.getID()] = entry->data.id();
    if (!holdsKey(player, entry->data)) PlayerTasks::fail(player, "No tienes la llave: no puedes arrancarlo.");
    else if (entry->data.fuel() <= 0.0f) PlayerTasks::fail(player, "No le queda gasolina.");
    else setEngine(*v, true);
    entry->dirty = true;
    showFuel(player, *entry);
}

bool Vehicles::onPlayerCommandText(IPlayer& player, StringView message) {
    if (std::string_view(message.data(), message.size()) != "/motor") return false;
    const auto it = driving_.find(player.getID());
    const auto entry = it == driving_.end() ? entries_.end() : entries_.find(it->second);
    IVehicle* v = entry == entries_.end() ? nullptr : find(entry->second);
    if (!v) PlayerTasks::fail(player, "Tienes que ir al volante de tu vehículo.");
    else if (!holdsKey(player, entry->second.data)) PlayerTasks::fail(player, "No tienes la llave.");
    else if (entry->second.data.fuel() <= 0.0f) PlayerTasks::fail(player, "No le queda gasolina.");
    else setEngine(*v, v->getParams().engine != 1);
    return true;
}

void Vehicles::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    seated_.erase(player.getID());
    leftWheel(player);
}

void Vehicles::load(TimePoint now) {
    if (!component_ || now < nextLoad_) return;
    nextLoad_ = now + kRetryEvery;
    tasks_.io.dispatch([this] { return gateway_.list(); },
                       [this](rp::vehicles::ListVehiclesResponse list) {
                           if (loaded_) return;
                           catalogue_.assign(list.catalogue().begin(), list.catalogue().end());
                           places_.assign(list.places().begin(), list.places().end());
                           towFee_ = list.tow_fee();
                           for (const auto& data : list.vehicles()) apply(data, false);
                           loaded_ = true;
                       });
}

IVehicle* Vehicles::find(const Entry& entry) {
    return component_ && entry.handle >= 0 ? component_->get(entry.handle) : nullptr;
}

Vehicles::Entry* Vehicles::entryOf(IVehicle& vehicle) {
    for (auto& [id, entry] : entries_) {
        if (entry.handle == vehicle.getID()) return &entry;
    }
    return nullptr;
}

void Vehicles::spawn(Entry& entry) {
    if (!component_) return;
    const auto& state = entry.data.state();
    const Vector3 at = vectorOf(state.position());
    IVehicle* v = component_->create(false, entry.data.model(), at, state.angle(), entry.data.colour(),
                                     entry.data.colour(), Seconds(-1));
    if (!v) return;
    entry.handle = v->getID();
    entry.last = at;
    v->setHealth(state.health());
    v->setDamageStatus(state.panels(), state.doors(), state.lights(), state.tyres());
    VehicleParams params;
    params.engine = 0;
    params.doors = entry.data.locked();
    v->setParams(params);
}

void Vehicles::despawn(Entry& entry) {
    if (component_ && entry.handle >= 0) component_->release(entry.handle);
    entry.handle = -1;
    entry.metres = entry.seconds = 0.0f;
    entry.dirty = entry.destroyed = false;
}

void Vehicles::restore(IVehicle& v, const rp::vehicles::VehicleState& state) {
    v.setPosition(vectorOf(state.position()));
    v.setZAngle(state.angle());
    if (state.health() >= 1000.0f) v.repair();
    v.setHealth(state.health());
    v.setDamageStatus(state.panels(), state.doors(), state.lights(), state.tyres());
}

rp::vehicles::VehicleState Vehicles::read(IVehicle& v) {
    rp::vehicles::VehicleState state;
    const Vector3 at = v.getPosition();
    state.mutable_position()->set_x(at.x);
    state.mutable_position()->set_y(at.y);
    state.mutable_position()->set_z(at.z);
    state.set_angle(v.getZAngle());
    state.set_health(v.getHealth());
    int panels = 0, doors = 0, lights = 0, tyres = 0;
    v.getDamageStatus(panels, doors, lights, tyres);
    state.set_panels(panels);
    state.set_doors(doors);
    state.set_lights(lights);
    state.set_tyres(tyres);
    return state;
}

bool Vehicles::holdsKey(IPlayer& player, const rp::vehicles::Vehicle& data) {
    const auto ticket = tasks_.inWorld(player.getID());
    if (!ticket) return false;
    const std::string character = tasks_.sessions.find(*ticket)->characterId();
    for (const auto& holder : data.key_holders()) {
        if (holder == character) return true;
    }
    return false;
}

void Vehicles::setEngine(IVehicle& v, bool on) {
    VehicleParams params = v.getParams();
    params.engine = on;
    v.setParams(params);
}

void Vehicles::leftWheel(IPlayer& player) {
    const auto it = driving_.find(player.getID());
    if (it == driving_.end()) return;
    const auto entry = entries_.find(it->second);
    driving_.erase(it);
    hud_.status(player, "");
    if (entry == entries_.end()) return;
    entry->second.dirty = true;
    if (IVehicle* v = find(entry->second)) setEngine(*v, false);
}

void Vehicles::showFuel(IPlayer& player, const Entry& entry) {
    hud_.status(player, rp::domain::fuelText(entry.data.fuel(), entry.data.tank()));
}

void Vehicles::look() {
    for (auto& [id, entry] : entries_) {
        IVehicle* v = find(entry);
        if (!v) continue;
        const Vector3 at = v->getPosition();
        const Vector3 d = at - entry.last;
        entry.last = at;
        const float metres = rp::domain::drivenMetres(d.x, d.y, d.z);
        if (metres > 0.5f) entry.dirty = true;
        if (v->getParams().engine != 1) continue;
        entry.metres += metres;
        entry.seconds += 1.0f;
        entry.dirty = true;
    }
    for (const auto& [playerId, id] : driving_) {
        IPlayer* player = tasks_.core.getPlayers().get(playerId);
        const auto entry = entries_.find(id);
        if (player && entry != entries_.end()) showFuel(*player, entry->second);
    }
}

void Vehicles::report() {
    rp::vehicles::ReportVehiclesRequest request;
    for (auto& [id, entry] : entries_) {
        IVehicle* v = find(entry);
        if (!v || !entry.dirty) continue;
        auto* r = request.add_reports();
        r->set_vehicle_id(id);
        *r->mutable_state() = read(*v);
        r->set_metres(entry.metres);
        r->set_engine_seconds(entry.seconds);
        r->set_destroyed(entry.destroyed);
        entry.metres = entry.seconds = 0.0f;
        entry.dirty = false;
        if (entry.destroyed) despawn(entry);
    }
    if (request.reports().empty()) return;
    tasks_.io.dispatch([this, request] { return gateway_.report(request); },
                       [this](rp::vehicles::ReportVehiclesResponse response) {
                           for (const auto& data : response.vehicles()) {
                               // Only what the backend computes: the game knows the rest better.
                               const auto it = entries_.find(data.id());
                               if (it == entries_.end()) continue;
                               it->second.data.set_fuel(data.fuel());
                               it->second.data.set_impounded(data.impounded());
                               *it->second.data.mutable_state() = data.state();
                               IVehicle* v = find(it->second);
                               if (v && data.fuel() <= 0.0f && v->getParams().engine == 1) setEngine(*v, false);
                           }
                       });
}

}  // namespace rp::features
