#pragma once

#include <string_view>

namespace rp::domain {

/// The first steps of a new character. Which one they are on is the backend's call.
enum class GuideStep { Speak, Depot, Deliver, Done };

struct GuideText {
    std::string_view objective;  // short, always on screen
    std::string_view how;        // one chat line, said when the step begins
};

/// `carrying` is whether they are on the route now, not only on record.
inline GuideText guideText(GuideStep step, bool carrying) {
    switch (step) {
        case GuideStep::Speak:
            return {"Meta: saluda en el chat",
                    "Pulsa T y saluda: te oye quien esté cerca. Con /me cuentas lo que haces."};
        case GuideStep::Depot:
            return {"Meta: ve a la central de trabajo",
                    "Gana tu primer dinero: sigue la marca roja hasta la central de trabajo y pulsa F junto a su icono."};
        case GuideStep::Deliver:
            if (carrying) return {"Meta: termina tu ruta", "Sigue la marca del radar de parada en parada. Al terminar la última, cobras."};
            return {"Meta: empieza otra ruta", "Tu trabajo se canceló: ve a la central de trabajo y pulsa F junto a su icono."};
        case GuideStep::Done:
            break;
    }
    return {};
}

}  // namespace rp::domain
