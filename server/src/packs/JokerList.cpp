#include "JokerList.h"

#include <algorithm>
#include <set>

namespace caw {

bool JokerList::read(std::string_view text, CardPack& pack, std::string& error) {
  if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
  std::set<std::string> jokers;
  std::size_t number = 0;
  while (!text.empty()) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    std::string line(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    ++number;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (line.empty() || line.front() == '#') continue;
    if (std::find(pack.answers.begin(), pack.answers.end(), line) == pack.answers.end()) {
      error = "joker line " + std::to_string(number) + ": not an answer card of this pack";
      return false;
    }
    jokers.insert(std::move(line));
  }
  pack.jokers = std::move(jokers);
  return true;
}

}  // namespace caw
