#include <gtest/gtest.h>

#include "domain/door.hpp"
#include "domain/fishing.hpp"
#include "domain/hud_text.hpp"
#include "domain/item.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "domain/money_command.hpp"
#include "domain/vehicle.hpp"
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

TEST(DoorTest, FindsEitherSideOfADoorInItsOwnWorld) {
    const std::vector<rp::domain::Door> doors{
        {1, "Bar", {10, 10, 3, 0, 0, 0}, {500, -60, 998, 0, 11, 1001}, 0, false},
        {2, "Otro bar", {50, 10, 3, 0, 0, 0}, {500, -60, 998, 0, 11, 1002}, 0, false},
    };
    EXPECT_EQ(rp::domain::doorAt(doors, {10.5f, 10, 3, 0, 0, 0}).door->id, 1);
    const auto inside = rp::domain::doorAt(doors, {500, -60, 998, 0, 11, 1002});
    EXPECT_EQ(inside.door->id, 2);
    EXPECT_TRUE(inside.inside);
    EXPECT_EQ(rp::domain::doorAt(doors, {10, 10, 3, 0, 0, 5}).door, nullptr);
    EXPECT_EQ(rp::domain::doorAt(doors, {30, 10, 3, 0, 0, 0}).door, nullptr);
}

TEST(DoorTest, SignsAndOptionsShowThePrice) {
    const rp::domain::Door door{1, "Bar", {}, {}, 400, false};
    EXPECT_NE(rp::domain::doorSign(door).find("En venta: $400"), std::string::npos);
    EXPECT_EQ(rp::domain::doorActionLabel({rp::domain::DoorAction::Buy, 400}), "Comprar por $400");
}

TEST(ItemTest, PicksTheClosestThingInReach) {
    const std::vector<rp::domain::GroundItem> items{
        {1, "soda", "Refresco", 1546, {10, 10, 3, 0, 0, 0}},
        {2, "soda", "Pizza", 1582, {11, 10, 3, 0, 0, 0}},
        {3, "soda", "Caña", 18632, {10, 10, 3, 0, 0, 7}},
    };
    EXPECT_EQ(rp::domain::itemAt(items, {10.8f, 10, 3, 0, 0, 0})->id, 2);
    EXPECT_EQ(rp::domain::itemAt(items, {20, 10, 3, 0, 0, 0}), nullptr);
}

TEST(FishingTest, TheBiteHasAShortWindow) {
    using namespace std::chrono_literals;
    const auto now = rp::domain::Cast::Clock::now();
    const rp::domain::Cast cast(now, 5000ms);
    EXPECT_EQ(cast.at(now + 4999ms), rp::domain::Cast::Step::Waiting);
    EXPECT_EQ(cast.at(now + 5000ms), rp::domain::Cast::Step::Bite);
    EXPECT_EQ(cast.at(now + 6500ms), rp::domain::Cast::Step::Bite);
    EXPECT_EQ(cast.at(now + 6501ms), rp::domain::Cast::Step::Lost);
}

TEST(HudTextTest, FindsPlacesByWhatIsTyped) {
    EXPECT_TRUE(rp::domain::matches("Comisaría", "comisaria"));
    EXPECT_TRUE(rp::domain::matches("Muelle de pesca", "MUELLE"));
    EXPECT_FALSE(rp::domain::matches("Hospital", "bar"));
    EXPECT_FALSE(rp::domain::matches("Hospital", ""));
}

TEST(LayoutTest, FillsAGridRowByRowAndPages) {
    const auto cell = rp::domain::gridCell({10, 20, 60, 50}, 5, 4, 5);
    EXPECT_FLOAT_EQ(cell.x, 75);
    EXPECT_FLOAT_EQ(cell.y, 75);
    const auto last = rp::domain::pageOf(20, 9, 7);
    EXPECT_EQ(last.number, 2u);
    EXPECT_EQ(last.from, 18u);
    EXPECT_EQ(last.to, 20u);
    EXPECT_EQ(rp::domain::pageOf(0, 9, 0).count, 1u);
}

TEST(ThemeTest, CutsLongTextsByCharactersNotBytes) {
    EXPECT_EQ(rp::domain::theme::fit("Pizzería", 8), "Pizzería");
    EXPECT_EQ(rp::domain::theme::fit("Comisaría central", 8), "Comisa..");
    EXPECT_EQ(rp::domain::theme::fit("ñññññ", 4), "ññ..");
}

TEST(VehicleTest, CountsDrivingButNotJumps) {
    EXPECT_FLOAT_EQ(rp::domain::drivenMetres(3, 4, 0), 5.0f);
    EXPECT_FLOAT_EQ(rp::domain::drivenMetres(500, 0, 0), 0.0f);
}

TEST(VehicleTest, TellsTheDriverWhatIsLeft) {
    EXPECT_EQ(rp::domain::fuelText(31.2f, 55), "Gasolina 32/55 L");
    EXPECT_EQ(rp::domain::fuelText(0, 55), "Sin gasolina");
}

TEST(VehicleTest, PricesShowOnlyWhereMoneyMoves) {
    using rp::domain::VehicleAction;
    EXPECT_EQ(rp::domain::vehicleActionLabel({VehicleAction::Refuel, 45}), "Repostar ($45)");
    EXPECT_EQ(rp::domain::vehicleActionLabel({VehicleAction::Lock, 0}), "Cerrar con llave");
}

TEST(Fishing, TheCardSaysSpeciesWeightAndSizeAndHighlightsRecords) {
    const auto plain = rp::domain::catchCard("Lubina", 1450, "mediano", false, false);
    EXPECT_FALSE(plain.best);
    EXPECT_EQ(plain.title, "Pesca");
    EXPECT_EQ(plain.text, "Lubina: 1,5 kg, mediano");
    const auto mine = rp::domain::catchCard("Atún", 30000, "grande", true, false);
    EXPECT_TRUE(mine.best);
    EXPECT_EQ(mine.title, "¡Récord personal!");
    EXPECT_EQ(rp::domain::catchCard("Atún", 30000, "grande", true, true).title, "¡Récord de la ciudad!");
}

TEST(VehicleCard, TheEngineLightsAndBonnetAreForTheDriverWithTheKey) {
    using namespace rp::domain;
    const Wheel full{true, true, true};
    for (const Part part : {Part::Engine, Part::Lights, Part::Bonnet}) {
        EXPECT_EQ(partDenial(part, full, true), "");
        EXPECT_EQ(partDenial(part, {false, true, true}, true), "Ponte al volante");
        EXPECT_EQ(partDenial(part, {true, false, true}, false), "No tienes la llave");
    }
    // No fuel stops starting the engine, not switching it off, and never the lights.
    EXPECT_EQ(partDenial(Part::Engine, {true, true, false}, true), "No le queda gasolina");
    EXPECT_EQ(partDenial(Part::Engine, {true, true, false}, false), "");
    EXPECT_EQ(partDenial(Part::Lights, {true, true, false}, true), "");
    EXPECT_EQ(partLabel(Part::Engine, false), "Motor: no");
    EXPECT_EQ(partLabel(Part::Bonnet, true), "Capó: sí");
}

TEST(VehicleCard, ALockedVehicleOnlySendsAwayWhoComesInFromOutside) {
    using rp::domain::sendsAway;
    EXPECT_TRUE(sendsAway(true, false));    // the owner too, if the doors are shut
    EXPECT_FALSE(sendsAway(true, true));    // locking from inside, or changing seat
    EXPECT_FALSE(sendsAway(false, false));
    EXPECT_FALSE(sendsAway(false, true));
}

TEST(VehicleCard, ButtonLabelsCarryThePrice) {
    using namespace rp::domain;
    EXPECT_EQ(vehicleButtonLabel({VehicleAction::Refuel, 105}), "Repostar $105");
    EXPECT_EQ(vehicleButtonLabel({VehicleAction::Sell, 2250}), "Vender $2250");
    EXPECT_EQ(vehicleButtonLabel({VehicleAction::Unlock, 0}), "Abrir seguros");
}
