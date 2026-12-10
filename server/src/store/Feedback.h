// One message from the feedback page or the game. No IP address, no device id, no session
// code or name: only what the visitor typed, plus what the page adds and shows beforehand.
#pragma once

#include <cstdint>
#include <string>

namespace caw {

struct Feedback {
  // "bug", "idea", "card" or "vote"; "withdraw" carries only the ticket of a report its
  // sender takes back (POST /api/feedback/withdraw), see PostgresStore.
  std::string kind;
  std::string text;          // what the visitor wrote; may be empty for a card report
  std::string version;       // web version and build, as the page shows it
  std::string browser;       // the browser's user agent
  std::string context = {};  // what the game page saw: phase, packs, viewport, recent errors
  std::string card = {};     // "card" only: the reported card text
  std::string reason = {};   // "card" only: "typo", "grammar", "harsh" or "other"
  std::uint32_t vote = 0;    // "vote" only: the open feedback issue this +1 is for
  std::string ticket = {};   // random, shown to the sender to look up the status later
};

}  // namespace caw
