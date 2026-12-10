// Reads the Cards vs Humanity CSV format: header "typ,text", "b" for prompts, "w" for answers.
#pragma once

#include <string>
#include <string_view>

#include "packs/CardPack.h"

namespace caw {

class CsvPack final {
 public:
  static constexpr std::size_t kMaxCardBytes = 300;

  // Adds the cards of `text` to `pack`. On any bad line nothing is added and
  // `error` names the line, so a broken file never half-loads.
  static bool read(std::string_view text, CardPack& pack, std::string& error);

  // Pick = blanks ("___" or longer); a prompt without a blank takes one answer at the end.
  // Short blanks ("_", "__") are widened first, see normalizeBlanks.
  static PromptCard prompt(std::string text);

  // Widens "_" and "__" to "___" unless a letter or digit follows ("for_each" stays).
  static std::string normalizeBlanks(std::string text);

  // A prompt that reads well with answers from another pack: one answer, and the blank
  // either missing (a question) or at the very end or right after a colon. Mid-sentence
  // blanks usually need a case or a verb that a foreign answer card does not have.
  static bool mixable(const PromptCard& card);
};

}  // namespace caw
