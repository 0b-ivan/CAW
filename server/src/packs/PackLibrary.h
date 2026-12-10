// All card packs the server knows, and the decks built from chosen packs.
// Lives as long as the server; sessions point into its decks.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "game/CardPartyCore.h"
#include "packs/CardPack.h"

namespace caw {

class PackLibrary final {
 public:
  // The X4 allowed 8 (memory). The server has room for every pack in the catalog plus
  // mixed and custom ones; the deck limit of 4096 cards per kind still applies.
  static constexpr std::size_t kMaxPacks = 16;
  // "mix-<pack id>" in a choice adds only that pack's CsvPack::mixable() prompts,
  // at most a quarter of all prompts in the deck. Used by the AWS mode.
  static constexpr std::string_view kMixPrefix = "mix-";
  static constexpr std::size_t kMixShareDivisor = 3;  // mixed = own / 3, so 25 % of all

  PackLibrary() = default;
  PackLibrary(const PackLibrary&) = delete;
  PackLibrary& operator=(const PackLibrary&) = delete;

  // Loads every packs.json one level below `directory` and the CSV files it names.
  // A broken pack is logged and skipped; returns how many packs were loaded.
  std::size_t loadDirectory(const std::string& directory);
  // False for an invalid or duplicate id.
  bool add(CardPack pack);

  const std::vector<std::unique_ptr<CardPack>>& packs() const { return packs_; }
  const CardPack* find(const std::string& id) const;
  // True if this text is a card of a pack everyone can read. Room-only cards are the
  // host's own and may be about people at the table; they never go into a public report.
  bool isPublicCard(const std::string& text) const;
  // Remove a room-only pack after its active session has switched away from it.
  void remove(const std::string& id);

  // Eligible packs in this language, or other eligible packs if none match.
  // Adult/optional packs are visible but are never selected by default.
  std::vector<std::string> defaultSelection(const std::string& language) const;

  // The deck for these packs, built once and then reused. Ids are taken in sorted
  // order, so the same choice always gives the same card numbers (snapshots rely on
  // that). Nullptr for an unknown id, a duplicate, more than kMaxPacks, or a choice
  // without prompts or answers.
  const cardparty::Deck* deck(std::vector<std::string> ids);

  // Sorted and without duplicates, as deck() and snapshots use them.
  static std::vector<std::string> normalized(std::vector<std::string> ids);
  static bool validId(const std::string& id);
  // The pack a choice id draws from: "mix-a" gives "a", every other id itself.
  static std::string sourceId(const std::string& id);
  static bool isMix(const std::string& id) { return id.starts_with(kMixPrefix); }
  // True when the packs in this choice, not counting mixed prompts, are all AWS mode packs.
  bool awsMode(const std::vector<std::string>& ids) const;

 private:
  // One built combination: the game's card arrays point into the packs' strings.
  struct BuiltDeck {
    std::vector<cardparty::Prompt> prompts;
    std::vector<cardparty::Answer> answers;
    cardparty::Deck deck;
  };

  std::unique_ptr<BuiltDeck> build(const std::vector<std::string>& ids) const;

  // unique_ptr keeps the strings in place when more packs are added.
  std::vector<std::unique_ptr<CardPack>> packs_;
  std::map<std::string, std::unique_ptr<BuiltDeck>> decks_;
};

}  // namespace caw
