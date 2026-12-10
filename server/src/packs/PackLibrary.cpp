#include "PackLibrary.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include "log.h"
#include "net/Messages.h"
#include "packs/CsvPack.h"
#include "packs/JokerList.h"

namespace caw {
namespace {

std::optional<std::string> readFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) return std::nullopt;
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

std::string joined(const std::vector<std::string>& ids) {
  std::string key;
  for (const std::string& id : ids) {
    if (!key.empty()) key += ',';
    key += id;
  }
  return key;
}

// The optional joker list; a pack that names a list it cannot use is not loaded at all.
bool readJokers(const std::filesystem::path& manifest, const PackEntry& entry, CardPack& pack,
                std::string& error) {
  if (entry.jokers.empty()) return true;
  const auto text = readFile(manifest.parent_path() / entry.jokers);
  if (!text) {
    error = "joker list missing";
    return false;
  }
  return JokerList::read(*text, pack, error);
}

// One manifest: every entry becomes a pack, broken ones are logged and skipped.
std::size_t loadManifest(const std::filesystem::path& manifest, PackLibrary& library) {
  const auto text = readFile(manifest);
  const auto entries = text ? Messages::readPackManifest(*text) : std::nullopt;
  if (!entries) {
    log::warn("Pack manifest unreadable: " + manifest.string());
    return 0;
  }
  std::size_t loaded = 0;
  for (const PackEntry& entry : *entries) {
    CardPack pack;
    pack.id = entry.id;
    pack.title = entry.title;
    pack.language = entry.language;
    pack.license = entry.license;
    pack.rightsHolder = entry.rightsHolder;
    pack.sourceUrl = entry.sourceUrl;
    pack.defaultSelected = entry.defaultSelected;
    pack.awsMode = entry.awsMode;
    const auto csv = readFile(manifest.parent_path() / entry.file);
    std::string error = "file missing";
    if (!csv || !CsvPack::read(*csv, pack, error) || !readJokers(manifest, entry, pack, error) ||
        !library.add(std::move(pack))) {
      log::warn("Pack " + entry.id + " skipped: " + error);
      continue;
    }
    ++loaded;
  }
  return loaded;
}

}  // namespace

std::size_t PackLibrary::loadDirectory(const std::string& directory) {
  std::error_code failure;
  std::vector<std::filesystem::path> manifests;
  for (const auto& item : std::filesystem::directory_iterator(directory, failure))
    if (std::filesystem::exists(item.path() / "packs.json"))
      manifests.push_back(item.path() / "packs.json");
  // Directory order differs between file systems; sorted keeps the pack list stable.
  std::sort(manifests.begin(), manifests.end());
  std::size_t loaded = 0;
  for (const auto& manifest : manifests) loaded += loadManifest(manifest, *this);
  return loaded;
}

bool PackLibrary::validId(const std::string& id) {
  if (id.empty() || id.size() > 40) return false;
  return std::all_of(id.begin(), id.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
  });
}

bool PackLibrary::add(CardPack pack) {
  if (!validId(pack.id) || find(pack.id) != nullptr) return false;
  packs_.push_back(std::make_unique<CardPack>(std::move(pack)));
  return true;
}

const CardPack* PackLibrary::find(const std::string& id) const {
  for (const auto& pack : packs_)
    if (pack->id == id) return pack.get();
  return nullptr;
}

bool PackLibrary::isPublicCard(const std::string& text) const {
  for (const auto& pack : packs_) {
    if (pack->id.starts_with("custom-")) continue;
    for (const PromptCard& prompt : pack->prompts)
      if (prompt.text == text) return true;
    for (const std::string& answer : pack->answers)
      if (answer == text) return true;
  }
  return false;
}

void PackLibrary::remove(const std::string& id) {
  // Every cached combination owns pointers into its source packs.
  const std::string needle = "," + id + ",";
  for (auto it = decks_.begin(); it != decks_.end();) {
    if (("," + it->first + ",").find(needle) != std::string::npos)
      it = decks_.erase(it);
    else
      ++it;
  }
  packs_.erase(std::remove_if(packs_.begin(), packs_.end(),
                              [&](const auto& pack) { return pack->id == id; }),
               packs_.end());
}

std::vector<std::string> PackLibrary::defaultSelection(const std::string& language) const {
  std::vector<std::string> ids;
  for (const auto& pack : packs_)
    if (pack->defaultSelected && pack->language == language) ids.push_back(pack->id);
  if (ids.empty())
    for (const auto& pack : packs_)
      if (pack->defaultSelected) ids.push_back(pack->id);
  if (ids.size() > kMaxPacks) ids.resize(kMaxPacks);
  return normalized(ids);
}

std::string PackLibrary::sourceId(const std::string& id) {
  return isMix(id) ? id.substr(kMixPrefix.size()) : id;
}

bool PackLibrary::awsMode(const std::vector<std::string>& ids) const {
  bool any = false;
  for (const std::string& id : ids) {
    if (isMix(id)) continue;
    const CardPack* pack = find(id);
    if (pack == nullptr || !pack->awsMode) return false;
    any = true;
  }
  return any;
}

std::vector<std::string> PackLibrary::normalized(std::vector<std::string> ids) {
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  return ids;
}

const cardparty::Deck* PackLibrary::deck(std::vector<std::string> ids) {
  const std::size_t requested = ids.size();
  ids = normalized(std::move(ids));
  if (ids.empty() || ids.size() != requested || ids.size() > kMaxPacks) return nullptr;
  const std::string key = joined(ids);
  auto found = decks_.find(key);
  if (found == decks_.end()) {
    auto built = build(ids);
    if (!built) return nullptr;
    found = decks_.emplace(key, std::move(built)).first;
  }
  return &found->second->deck;
}

// Packs in id order; a card that is word for word in two packs is played once.
// Mixed prompts come last, evenly spread over their packs and capped at a quarter of all.
std::unique_ptr<PackLibrary::BuiltDeck> PackLibrary::build(
    const std::vector<std::string>& ids) const {
  auto built = std::make_unique<BuiltDeck>();
  std::unordered_set<std::string> seenPrompts;
  std::unordered_map<std::string, std::size_t> seenAnswers;  // text -> index in built->answers
  std::vector<const PromptCard*> mixed;
  for (const std::string& id : ids) {
    if (isMix(id)) continue;
    const CardPack* pack = find(id);
    if (pack == nullptr) return nullptr;
    for (const PromptCard& card : pack->prompts)
      if (seenPrompts.insert(card.text).second)
        built->prompts.push_back({card.text.c_str(), card.pick, card.draw});
    for (const std::string& card : pack->answers) {
      const bool joker = pack->jokers.count(card) > 0;
      const auto [found, added] = seenAnswers.emplace(card, built->answers.size());
      if (added)
        built->answers.push_back({card.c_str(), joker});
      else if (joker)  // a joker in any pack is a joker in the deck
        built->answers[found->second].joker = true;
    }
  }
  for (const std::string& id : ids) {
    if (!isMix(id)) continue;
    const std::string source = sourceId(id);
    const CardPack* pack = find(source);
    // Only shared packs: a room's private cards and a mix of a mix are refused.
    if (pack == nullptr || source.starts_with("custom-") || isMix(source)) return nullptr;
    for (const PromptCard& card : pack->prompts)
      if (CsvPack::mixable(card) && seenPrompts.insert(card.text).second) mixed.push_back(&card);
  }
  const std::size_t room = std::min(mixed.size(), built->prompts.size() / kMixShareDivisor);
  for (std::size_t i = 0; i < room; ++i) {
    const PromptCard& card = *mixed[i * mixed.size() / room];
    built->prompts.push_back({card.text.c_str(), card.pick, card.draw});
  }
  if (built->prompts.empty() || built->answers.empty() || built->prompts.size() > 4096 ||
      built->answers.size() > 4096)
    return nullptr;
  built->deck.prompts = built->prompts.data();
  built->deck.promptsCount = static_cast<std::uint16_t>(built->prompts.size());
  built->deck.answers = built->answers.data();
  built->deck.answersCount = static_cast<std::uint16_t>(built->answers.size());
  return built;
}

}  // namespace caw
