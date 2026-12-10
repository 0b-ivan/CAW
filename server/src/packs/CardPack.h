// One card pack as loaded from its source file, with the facts the table must show about it.
#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace caw {

struct PromptCard {
  std::string text;
  std::uint8_t pick = 1;  // answers to choose, one per blank
  std::uint8_t draw = 0;  // extra cards dealt before answering
};

struct CardPack {
  std::string id;  // stable, used in snapshots: lowercase letters, digits and '-'
  std::string title;
  std::string language;
  std::string license;
  std::string rightsHolder;
  std::string sourceUrl;
  std::vector<PromptCard> prompts;
  std::vector<std::string> answers;
  std::set<std::string> jokers = {};  // answers, word for word, that score a bonus when they win
  bool defaultSelected = true;        // adult/special packs require explicit host selection
  bool awsMode = false;               // part of the AWS mode's own deck
};

// What a manifest says about one pack file.
struct PackEntry {
  std::string id;
  std::string file;
  std::string title;
  std::string language;
  std::string license;
  std::string rightsHolder;
  std::string sourceUrl;
  bool defaultSelected = true;
  bool awsMode = false;
  std::string jokers = {};  // optional file name of the joker list, empty for none
};

}  // namespace caw
