#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace rp::domain {

inline std::string distanceText(int metres) {
    if (metres < 1000) return std::to_string(metres < 0 ? 0 : metres) + " m";
    const int tenths = (metres + 50) / 100;  // 1.2 km
    return std::to_string(tenths / 10) + "," + std::to_string(tenths % 10) + " km";
}

/// What is said about the stops of a job. Which jobs there are is the backend's call: one it adds
/// and nobody described here still reads well.
struct WorkWords {
    std::string_view hint;    // on getting there
    std::string_view doing;   // while it is being done
    std::string_view act;     // what anyone beside them sees, after their name
};

inline WorkWords workWords(std::string_view kind, bool onFoot, bool returning = false) {
    if (returning) return {"Detén el vehículo frente a la central", "Entregando el vehículo...", "entrega el vehículo en la central"};
    if (kind == "garbage") return {"Baja y acércate al contenedor", "Recogiendo la basura...", "echa las bolsas al camión de la basura"};
    if (kind == "bus") return {"Detén el autobús en la parada", "Suben y bajan pasajeros...", "abre las puertas del autobús"};
    if (kind == "truck") return {"Detén el camión para la carga", "Moviendo la carga...", "revisa la carga del camión"};
    if (onFoot) return {"Baja y acércate a pie", "Trabajando...", "termina una parada"};
    return {"Detén el vehículo aquí", "Trabajando...", "termina una parada"};
}

/// "4/10 Hospital": what the mark on the radar is called. `stop` is from 0; the last of `stops` is
/// the way back, which is not counted.
inline std::string stopName(int stop, int stops, const std::string& destination, bool returning) {
    if (returning) return "Vuelve a la central";
    return std::to_string(stop + 1) + "/" + std::to_string(stops - 1) + " " + destination;
}

/// One row for the plain (dialog) version of the centre's window.
inline std::string offerRow(const std::string& name, const std::string& detail, long long pay) {
    return name + ": " + detail + " - $" + std::to_string(pay);
}

/// Doing a stop: staying where it is done for as long as it takes.
class Hold {
public:
    enum class Step { Idle, Started, Going, Done };

    Step look(bool there, std::int64_t nowMs, std::int64_t needMs) {
        if (!there) {
            since_ = -1;
            return Step::Idle;
        }
        if (since_ < 0) {
            since_ = nowMs;
            return Step::Started;
        }
        return nowMs - since_ >= needMs ? Step::Done : Step::Going;
    }

    void reset() { since_ = -1; }

    /// What is left of it, rounded up. Only once started.
    int secondsLeft(std::int64_t nowMs, std::int64_t needMs) const {
        const std::int64_t left = needMs - (nowMs - since_);
        return left <= 0 ? 0 : static_cast<int>((left + 999) / 1000);
    }

private:
    std::int64_t since_ = -1;
};

}  // namespace rp::domain
