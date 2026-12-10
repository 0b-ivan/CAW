// Joker cards: a winning play with at least one joker scores kJokerBonus on top.
// CAW addition, not from the firmware (see UPSTREAM.md).
#include <doctest/doctest.h>

#include <cstdio>

#include "CardPartyCore.h"
using namespace cardparty;

namespace {
struct Fixture {
  char txt[160][24] = {};
  Answer white[160] = {};
  Prompt black[2] = {{"Server outage: ____.", 1, 0}, {"____ + ____", 2, 0}};
  Deck deck{};
  explicit Fixture(bool (*isJoker)(int)) {
    for (int i = 0; i < 160; ++i) {
      std::snprintf(txt[i], 24, "Example answer %d", i);
      white[i].text = txt[i];
      white[i].joker = isJoker(i);
    }
    deck = Deck{black, 2, white, 160};
  }
};

// Plays rounds until `check` has seen `wanted` of them; returns how many it saw.
int playRounds(Fixture& f, uint32_t seed, int wanted, bool (*check)(const Fixture&, const PublicPlay&, uint16_t)) {
  Game g;
  REQUIRE(g.configure(f.deck, Rules{7, 0, false}, seed));
  g.join("Ada");
  g.join("Bert");
  g.join("Cyra");
  REQUIRE(g.start());
  int seen = 0;
  for (int round = 0; round < 40 && seen < wanted; ++round) {
    PublicView view = g.publicView();
    const uint8_t slots[] = {0, 1, 2};
    for (uint8_t seat = 0; seat < 3; ++seat)
      if (seat != view.czar) REQUIRE(g.submit(seat, slots, view.pick));
    view = g.publicView();
    REQUIRE(view.phase == Phase::Judging);
    uint16_t before[kPlayers] = {};
    for (uint8_t seat = 0; seat < kPlayers; ++seat) before[seat] = view.players[seat].points;
    REQUIRE(g.judge(view.czar, 0));
    view = g.publicView();
    REQUIRE(view.winner < kPlayers);
    const uint16_t gained = view.players[view.winner].points - before[view.winner];
    if (check(f, view.pile[view.selected], gained)) ++seen;
    REQUIRE(g.nextRound());
  }
  return seen;
}

int jokersIn(const Fixture& f, const PublicPlay& play) {
  int n = 0;
  for (uint16_t card : play.cards)
    if (card != kNoCard && f.white[card].joker) ++n;
  return n;
}
}  // namespace

TEST_CASE("a winning joker scores the bonus, a plain winner one point") {
  Fixture f([](int i) { return i % 2 == 0; });
  const auto withJoker = [](const Fixture& fx, const PublicPlay& play, uint16_t gained) {
    if (jokersIn(fx, play) == 0) return false;
    CHECK(gained == 1 + kJokerBonus);
    return true;
  };
  const auto withoutJoker = [](const Fixture& fx, const PublicPlay& play, uint16_t gained) {
    if (jokersIn(fx, play) != 0) return false;
    CHECK(gained == 1);
    return true;
  };
  CHECK(playRounds(f, 7, 3, withJoker) == 3);
  CHECK(playRounds(f, 7, 3, withoutJoker) == 3);
}

TEST_CASE("two jokers in one play still score a single bonus") {
  Fixture f([](int) { return true; });
  const auto twoJokers = [](const Fixture& fx, const PublicPlay& play, uint16_t gained) {
    CHECK(gained == 1 + kJokerBonus);
    return jokersIn(fx, play) >= 2;
  };
  CHECK(playRounds(f, 11, 1, twoJokers) == 1);
}

TEST_CASE("a deck without jokers scores exactly like before") {
  Fixture f([](int) { return false; });
  const auto plain = [](const Fixture&, const PublicPlay&, uint16_t gained) {
    CHECK(gained == 1);
    return true;
  };
  CHECK(playRounds(f, 3, 10, plain) == 10);
}
