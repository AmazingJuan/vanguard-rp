#pragma once

#include <optional>
#include <string_view>

namespace rp::domain {

/// What is around someone asking for help.
struct Surroundings {
    bool driving = false;
    bool shop = false;
    bool indoors = false;
    std::string_view place;  // the closest known place, empty if none is near
};

/// The one thing worth knowing right here.
inline std::string_view tipFor(const Surroundings& at) {
    const auto starts = [&](std::string_view prefix) { return at.place.substr(0, prefix.size()) == prefix; };
    if (at.shop) return "Estás en una tienda: acércate al mostrador (el icono) y pulsa F para comprar o vender.";
    if (at.indoors) return "Estás dentro: pulsa F junto a la puerta para salir.";
    if (at.driving) return "Al volante: pulsa N para ver el vehículo (motor, luces, capó, seguros); /motor enciende o apaga.";
    if (starts("Central de reparto")) return "Aquí se reparte: acércate al icono de la central y pulsa F.";
    if (starts("Almacén")) return "Aquí se preparan cajas de comida y salen los camiones: acércate al icono del almacén y pulsa F.";
    if (starts("Muelle")) return "Con una caña (24/7) puedes pescar: pulsa F. Cuando pique, espacio.";
    if (starts("Concesionario")) return "Aquí se compran vehículos: acércate al icono del concesionario y pulsa F.";
    if (starts("Depósito")) return "Aquí recuperas un vehículo destrozado o lejano: acércate al icono y pulsa F.";
    if (starts("Gasolinera")) return "Para repostar, acércate con tu vehículo y pulsa N: «Repostar» en su ficha.";
    if (starts("Taller")) return "Para reparar, acércate con tu vehículo y pulsa N: «Reparar» en su ficha.";
    return "¿Sin plan? Pulsa N y elige Tablón o GPS: hay reparto en la central y pesca en el muelle.";
}

/// The text of "/duda ...": nothing if it is another command, empty if misused.
inline std::optional<std::string_view> parseQuestion(std::string_view input) {
    const auto space = input.find(' ');
    if (input.substr(0, space) != "/duda") return std::nullopt;
    auto text = space == std::string_view::npos ? std::string_view{} : input.substr(space + 1);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    return text;
}

}  // namespace rp::domain
