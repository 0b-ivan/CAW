// Reads a pack's joker list: one answer card text per line, word for word as in the CSV.
#pragma once

#include <string>
#include <string_view>

#include "packs/CardPack.h"

namespace caw {

class JokerList final {
 public:
  // Marks the listed answers of `pack` as jokers. Blank lines and lines starting with '#'
  // are skipped. A line that is not an answer of the pack (a typo, a prompt, a card that
  // was reworded) fails the whole list, so a joker never silently stops being one.
  static bool read(std::string_view text, CardPack& pack, std::string& error);
};

}  // namespace caw
