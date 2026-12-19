#include <gtest/gtest.h>

#include <map>

#include "domain/board_text.hpp"
#include "domain/hud_text.hpp"
#include "domain/key_hint.hpp"
#include "domain/world_clock.hpp"

using namespace rp::domain;

TEST(WorldClockTest, ADayLastsTwoRealHours) {
    EXPECT_EQ(clockText(gameTime(0)), "00:00");
    EXPECT_EQ(clockText(gameTime(5)), "00:01");
    EXPECT_EQ(clockText(gameTime(3600)), "12:00");
    EXPECT_EQ(clockText(gameTime(7199)), "23:59");
    EXPECT_EQ(clockText(gameTime(7200)), "00:00");
    // The same instant gives the same hour, restart or not.
    EXPECT_EQ(clockText(gameTime(1'800'000'000)), clockText(gameTime(1'800'000'000 + 7200)));
}

TEST(WorldClockTest, WeatherIsWorkedOutNotDrawn) {
    for (std::int64_t slot = 0; slot < 50; ++slot) EXPECT_EQ(weatherOfSlot(slot), weatherOfSlot(slot));
    const std::int64_t start = 5 * kWeatherSeconds;
    EXPECT_EQ(weatherAt(start), weatherAt(start + kWeatherSeconds - 1));
}

// The backend's tests (clock.test.js) check the same vectors: both sides must agree.
TEST(WorldClockTest, AgreesWithTheBackend) {
    const char letters[] = {'C', 'N', 'R', 'F'};
    std::string slots;
    for (std::int64_t slot = 0; slot < 48; ++slot) slots += letters[static_cast<int>(weatherOfSlot(slot))];
    EXPECT_EQ(slots, "CNCCNCRRCCNCCFCCFNNCCCCNCCCNFCCNCCRFNRCCFCCCCCCN");
    EXPECT_EQ(letters[static_cast<int>(weatherOfSlot(1000000))], 'C');
    EXPECT_EQ(letters[static_cast<int>(weatherOfSlot(987654321))], 'F');
    EXPECT_EQ(letters[static_cast<int>(weatherOfSlot(1000000000000))], 'C');
    EXPECT_EQ(letters[static_cast<int>(weatherOfSlot(9007199254740993))], 'C');
    EXPECT_EQ(clockText(gameTime(1800000123)), "00:24");
    EXPECT_EQ(clockText(gameTime(3665)), "12:13");
}

TEST(WorldClockTest, MostlyClearAndNeverASandstorm) {
    std::map<Weather, int> seen;
    for (std::int64_t slot = 0; slot < 20000; ++slot) {
        const Weather w = weatherOfSlot(slot);
        ++seen[w];
        const int id = weatherId(w);
        EXPECT_TRUE(id == 1 || id == 4 || id == 8 || id == 9) << id;
    }
    EXPECT_GT(seen[Weather::Clear], 20000 * 55 / 100);
    EXPECT_GT(seen[Weather::Rain], 0);
    EXPECT_GT(seen[Weather::Fog], 0);
    EXPECT_LT(seen[Weather::Rain] + seen[Weather::Fog], 20000 * 25 / 100);
}

TEST(WorldClockTest, RainAndFogAreAnnouncedShortlyBefore) {
    // Find a half hour where rain follows something else.
    std::int64_t slot = 0;
    while (!(weatherOfSlot(slot + 1) == Weather::Rain && weatherOfSlot(slot) != Weather::Rain)) ++slot;
    const std::int64_t end = (slot + 1) * kWeatherSeconds;
    Weather coming = Weather::Clear;
    EXPECT_FALSE(badWeatherAhead(end - kWeatherWarning - 1, coming));
    EXPECT_TRUE(badWeatherAhead(end - kWeatherWarning, coming));
    EXPECT_EQ(coming, Weather::Rain);
    EXPECT_TRUE(badWeatherAhead(end - 1, coming));
    EXPECT_NE(std::string(weatherWarning(Weather::Rain)), weatherWarning(Weather::Fog));
}

TEST(KeyHintTest, NamesWhatATapDoes) {
    EXPECT_EQ(keyHint("", false), "");
    EXPECT_EQ(keyHint("Pescar", false), "Pescar");
    EXPECT_EQ(keyHint("Pescar", true), "Pescar");
    EXPECT_LE(plainText(keyHint(std::string(80, 'a'), false)).size(), kHintChars);
    EXPECT_LE(plainText(keyHint(std::string(80, 'a'), true)).size(), kHintCharsMore);
}

TEST(BoardTextTest, TheLinesOfTheBoardSayWhatIsMissing) {
    EXPECT_EQ(streakText(0, 0), "");
    EXPECT_EQ(streakText(1, 0), "Racha de 1 día");
    EXPECT_EQ(streakText(4, 30), "Racha de 4 días  +30 %");
    EXPECT_EQ(stepText(1, 3), "Paso 2 de 3");
    EXPECT_EQ(skyText("Lluvia", ""), "Lluvia");
    EXPECT_EQ(skyText("Lluvia", "Despejado"), "Lluvia, luego Despejado");
    EXPECT_EQ(errandRow("Chucho", "Tres direcciones", "Reparte 3 paquetes", 33, 130, false),
              "Chucho: Tres direcciones  Reparte 3 paquetes  33%  $130");
    EXPECT_NE(errandRow("Chucho", "Tres direcciones", "", 100, 130, true).find("cobrado $130"), std::string::npos);
}

TEST(BoardTextTest, LongSpeechesBreakBetweenWordsAndKeepTheirPrefixRoom) {
    const auto lines = wrap("Un cuerpo alimentado piensa mejor, así que cómprese algo de comer y siga con su día.", 30, 8);
    ASSERT_GE(lines.size(), 3u);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        EXPECT_LE(plainText(lines[i]).size(), i == 0 ? 22u : 30u) << lines[i];
    }
    std::string joined;
    for (const auto& line : lines) joined += (joined.empty() ? "" : " ") + line;
    EXPECT_EQ(joined, "Un cuerpo alimentado piensa mejor, así que cómprese algo de comer y siga con su día.");
    EXPECT_TRUE(wrap("", 30).empty());
}
