#include "RecentCards.h"

#include <unordered_map>

namespace caw {
using namespace cardparty;

namespace {
// Hash to card numbers; exact duplicates are merged by the deck, but two
// different texts may share a hash, so keep every match.
template <class Card>
std::unordered_multimap<std::uint32_t, std::uint16_t> byHash(const Card* cards,
                                                             std::uint16_t count) {
  std::unordered_multimap<std::uint32_t, std::uint16_t> index;
  for (std::uint16_t i = 0; i < count; ++i) index.emplace(RecentCards::hash(cards[i].text), i);
  return index;
}
}  // namespace

std::uint32_t RecentCards::hash(const char* text) {
  std::uint32_t h = 2166136261u;
  for (; *text; ++text) h = (h ^ static_cast<unsigned char>(*text)) * 16777619u;
  return h;
}

void RecentCards::add(const std::vector<std::uint32_t>& hashes) {
  for (std::uint32_t h : hashes) {
    if (hashes_.size() >= kMaxCards) return;
    hashes_.push_back(h);
  }
}

void RecentCards::holdBack(Game& game, const Deck& deck) const {
  const auto prompts = byHash(deck.prompts, deck.promptsCount);
  const auto answers = byHash(deck.answers, deck.answersCount);
  std::uint16_t promptsHeld = 0, answersHeld = 0;
  for (std::uint32_t h : hashes_) {
    auto [p, pEnd] = prompts.equal_range(h);
    for (; p != pEnd && promptsHeld < deck.promptsCount / 2; ++p)
      if (game.holdBackPrompt(p->second)) ++promptsHeld;
    auto [a, aEnd] = answers.equal_range(h);
    for (; a != aEnd && answersHeld < deck.answersCount / 2; ++a)
      if (game.holdBackAnswer(a->second)) ++answersHeld;
  }
}

}  // namespace caw
