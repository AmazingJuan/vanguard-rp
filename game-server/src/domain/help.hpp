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
    if (at.shop) return "Estás en una tienda: ve al mostrador (el icono) para comprar o vender; si no lo ves, toca Y.";
    if (at.indoors) return "Estás dentro: pulsa F junto a la puerta para salir.";
    if (at.driving) return "Al volante: /motor enciende o apaga. Baja y toca Y junto al vehículo.";
    if (starts("Central de reparto")) return "Aquí se reparte: párate en el icono de la central y elige un pedido.";
    if (starts("Almacén")) return "Aquí se preparan cajas de comida y salen los camiones: párate en el icono del almacén.";
    if (starts("Muelle")) return "Con una caña (24/7) puedes pescar: toca Y. Cuando pique, espacio.";
    if (starts("Concesionario")) return "Aquí se compran vehículos: párate en el icono del concesionario.";
    if (starts("Depósito")) return "Aquí recuperas un vehículo destrozado o lejano: párate en el icono.";
    if (starts("Gasolinera")) return "Para repostar, baja junto a tu vehículo y toca Y.";
    if (starts("Taller")) return "Para reparar, baja junto a tu vehículo y toca Y.";
    return "¿Sin plan? Mantén Y y elige GPS: hay reparto en la central y pesca en el muelle.";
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
