#pragma once

#include <string>
#include <vector>

namespace rp::domain {

/// What the depot window says of an order (the backend decides everything in it).
struct OfferInfo {
    std::string kind;      // normal, urgent, fragile or route
    std::string kindName;  // as the backend names it
    std::vector<std::string> stops;
    int metres = 0;        // the whole way from the depot
    long long pay = 0;
};

inline std::string distanceText(int metres) {
    if (metres < 1000) return std::to_string(metres < 0 ? 0 : metres) + " m";
    const int tenths = (metres + 50) / 100;  // 1.2 km
    return std::to_string(tenths / 10) + "," + std::to_string(tenths % 10) + " km";
}

inline std::string clockText(int seconds) {
    if (seconds < 0) seconds = 0;
    const int rest = seconds % 60;
    return std::to_string(seconds / 60) + ":" + (rest < 10 ? "0" : "") + std::to_string(rest);
}

inline std::string kindNote(const std::string& kind) {
    if (kind == "urgent") return "tiempo límite y prima";
    if (kind == "fragile") return "paquete delicado";
    if (kind == "route") return "varias paradas";
    return "";
}

/// "Plaza Mayor - 850 m"; a route says where it begins and how many stops it has.
inline std::string offerDetail(const OfferInfo& offer) {
    std::string where = offer.stops.empty() ? std::string("?") : offer.stops.front();
    if (offer.stops.size() > 1) where += " y " + std::to_string(offer.stops.size() - 1) + " más";
    return where + " - " + distanceText(offer.metres);
}

/// One row for the plain (dialog) version of the window.
inline std::string offerRow(const OfferInfo& offer) {
    return offer.kindName + ": " + offerDetail(offer) + " - $" + std::to_string(offer.pay);
}

/// What is said when an order is taken or asked about again.
inline std::string orderText(const std::string& kind, const std::string& destination, long long pay, int leg,
                             int legs, int rushSecondsLeft) {
    std::string text = legs > 1 ? "Parada " + std::to_string(leg) + " de " + std::to_string(legs) + ": " + destination
                                : "Entrega en " + destination;
    text += ": pagan $" + std::to_string(pay) + ".";
    if (kind == "urgent") {
        text += rushSecondsLeft > 0 ? " Urgente: te quedan " + clockText(rushSecondsLeft) + " para la prima."
                                    : " Urgente: la prima ya se acabó.";
    } else if (kind == "fragile") {
        text += " Es frágil: llévalo con cuidado.";
    }
    return text + " Sigue la marca del radar.";
}

}  // namespace rp::domain
