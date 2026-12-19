#include <gtest/gtest.h>

#include "domain/hud_text.hpp"
#include "domain/money_command.hpp"
#include "domain/zones.hpp"

TEST(HudTextTest, DropsAccentsAndColourCodes) {
    EXPECT_EQ(rp::domain::plainText("¿Comisaría? ¡Año!"), "Comisaria? Ano!");
    EXPECT_EQ(rp::domain::plainText("a~r~b"), "a-r-b");
    EXPECT_EQ(rp::domain::plainText("€ 5"), "? 5");
}

TEST(ZonesTest, PrefersTheMostSpecificZone) {
    EXPECT_EQ(rp::domain::zoneName(1642.2f, -2335.0f), "Aeropuerto de Los Santos");
    EXPECT_EQ(rp::domain::zoneName(2495.0f, -1687.0f), "Ganton");
    EXPECT_EQ(rp::domain::zoneName(2800.0f, -2000.0f), "Los Santos");
    EXPECT_EQ(rp::domain::zoneName(-2000.0f, 100.0f), "San Fierro");
    EXPECT_EQ(rp::domain::zoneName(5000.0f, 5000.0f), "San Andreas");
}

TEST(MoneyCommandTest, ReadsAmountsTypedInABox) {
    EXPECT_EQ(rp::domain::parseAmount(" 250 "), 250);
    for (const char* bad : {"", "0", "-5", "10a", "1.5", "99999999999999999999"}) {
        EXPECT_FALSE(rp::domain::parseAmount(bad)) << bad;
    }
}
