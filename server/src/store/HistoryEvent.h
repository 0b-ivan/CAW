// What a match tells the statistics: a round won with its sentence, or a match played.
// Forget: the player left the Wall of Fame; everything kept about the id is deleted.
// MatchStarted, MatchFinished: anonymous usage count, carries nothing but the player count.
#pragma once

#include <cstdint>
#include <string>

namespace caw {

struct HistoryEvent {
  enum class Kind { RoundWon, MatchPlayed, Forget, MatchStarted, MatchFinished };
  Kind kind = Kind::RoundWon;
  std::string playerId;  // public label of the device, never sent to other clients
  std::string name;
  std::uint8_t word = 0;
  bool wonMatch = false;     // MatchPlayed: had the most points
  std::string sentence;      // RoundWon: the winning sentence as plain text
  std::uint8_t players = 0;  // MatchStarted: how many people sat down, Rando not counted
};

}  // namespace caw
