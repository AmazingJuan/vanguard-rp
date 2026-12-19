#pragma once

#include <string_view>

namespace rp::domain {

/// The first steps of a new character. Which one they are on is the backend's call.
enum class GuideStep { Speak, Depot, Deliver, Done };

struct GuideText {
    std::string_view objective;  // short, always on screen
    std::string_view how;        // one chat line, said when the step begins
};

/// `carrying` is whether the parcel is with them now, not only on record.
inline GuideText guideText(GuideStep step, bool carrying) {
    switch (step) {
        case GuideStep::Speak:
            return {"Meta: saluda en el chat",
                    "Pulsa T y saluda: te oye quien esté cerca. Con /me cuentas lo que haces."};
        case GuideStep::Depot:
            return {"Meta: ve a la central de reparto",
                    "Gana tu primer dinero: sigue la marca roja hasta la central de reparto y pulsa F junto a su icono."};
        case GuideStep::Deliver:
            if (carrying) return {"Meta: entrega el paquete", "Sigue la marca del radar y entrega el paquete."};
            return {"Meta: recoge tu paquete", "Tienes un paquete pendiente: ve al icono de la central de reparto, pulsa F y elige un pedido."};
        case GuideStep::Done:
            break;
    }
    return {};
}

}  // namespace rp::domain
