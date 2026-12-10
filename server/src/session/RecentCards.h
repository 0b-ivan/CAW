// Cards the host's browser saw in its last rooms, so a regular group does not
// get the same prompts and answers again in its next room.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/CardPartyCore.h"

namespace caw {

class RecentCards final {
 public:
  // Most a room keeps; the browser sends its newest cards first.
  static constexpr std::size_t kMaxCards = 600;
  // Most hashes in one "recent" message, so it stays below the message limit.
  static constexpr std::size_t kMaxPerMessage = 80;

  // FNV-1a over the card's UTF-8 text. web/play/recent.js must hash the same way.
  static std::uint32_t hash(const char* text);

  // Adds hashes in the order given (newest first); extra ones are dropped.
  void add(const std::vector<std::uint32_t>& hashes);
  // Marks the matching cards as already drawn, newest first, but never more
  // than half of each pile: the rest stays fresh, and the oldest seen cards
  // come back first. Call in the lobby, right before the match starts.
  void holdBack(cardparty::Game& game, const cardparty::Deck& deck) const;
  void clear() { hashes_.clear(); }
  std::size_t size() const { return hashes_.size(); }

 private:
  std::vector<std::uint32_t> hashes_;
};

}  // namespace caw
