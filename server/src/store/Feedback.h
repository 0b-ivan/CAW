// One message from the feedback page or the game. No IP address, no device id, no session
// code or name: only what the visitor typed, plus what the page adds and shows beforehand.
#pragma once

#include <string>

namespace caw {

struct Feedback {
  std::string kind;          // "bug", "idea" or "card"
  std::string text;          // what the visitor wrote; may be empty for a card report
  std::string version;       // web version and build, as the page shows it
  std::string browser;       // the browser's user agent
  std::string context = {};  // what the game page saw: phase, packs, viewport, recent errors
  std::string card = {};     // "card" only: the reported card text
  std::string reason = {};   // "card" only: "typo", "grammar", "harsh" or "other"
};

}  // namespace caw
