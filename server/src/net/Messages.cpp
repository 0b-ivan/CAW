// Versioned, pointer-free snapshots. JSON is confined to this translation unit.
#include "Messages.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

#include "packs/CsvPack.h"

namespace caw {
namespace {
using nlohmann::json;
using namespace cardparty;

std::uint64_t number(const json& value, std::uint64_t maximum) {
  if ((!value.is_number_unsigned() && !value.is_number_integer()) ||
      (value.is_number_integer() && !value.is_number_unsigned() && value.get<std::int64_t>() < 0) ||
      value.get<std::uint64_t>() > maximum)
    throw std::runtime_error("Invalid snapshot number");
  return value.get<std::uint64_t>();
}
void arraySize(const json& value, std::size_t size) {
  if (!value.is_array() || value.size() != size) throw std::runtime_error("Invalid snapshot array");
}
// Servers before the 12-seat table saved exactly 8 seats and 8 pile slots and
// accept nothing else. Snapshots keep that length while the room fits, so a
// rollback still restores every room of up to 8 players; longer arrays appear
// only when seats or plays beyond the 8th are in use.
constexpr std::size_t kLegacySlots = 8;
static_assert(kLegacySlots <= kPlayers && kLegacySlots <= kPileMax);
std::size_t slotArray(const json& value, std::size_t maximum) {
  if (!value.is_array() || value.size() < kLegacySlots || value.size() > maximum)
    throw std::runtime_error("Invalid snapshot array");
  return value.size();
}
std::size_t savedSeats(const Game& game) {
  std::size_t seats = kLegacySlots;
  const PublicView view = game.publicView();
  for (std::size_t i = kLegacySlots; i < kPlayers; ++i)
    if (view.players[i].seated) seats = i + 1;
  return seats;
}
std::uint8_t seatNumber(const json& value, bool host = false) {
  const auto seat = number(value, kNone);
  if (seat >= kPlayers && seat != kNone && !(host && seat == kHost))
    throw std::runtime_error("Invalid snapshot seat");
  return static_cast<std::uint8_t>(seat);
}
std::uint16_t cardNumber(const json& value, std::uint16_t count) {
  const auto card = number(value, kNoCard);
  if (card != kNoCard && card >= count) throw std::runtime_error("Invalid snapshot card");
  return static_cast<std::uint16_t>(card);
}
// This is an identity check for the immutable deck, not a security hash.
std::uint64_t deckIdentity(const Deck& deck) {
  std::uint64_t hash = UINT64_C(14695981039346656037);
  const auto add = [&](std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) {
      hash ^= (value >> (8 * i)) & 255;
      hash *= UINT64_C(1099511628211);
    }
  };
  const auto text = [&](const char* value) {
    for (; *value; ++value) add(static_cast<unsigned char>(*value));
    add(0);
  };
  add(deck.promptsCount);
  add(deck.answersCount);
  for (std::uint16_t i = 0; i < deck.promptsCount; ++i) {
    text(deck.prompts[i].text);
    add(deck.prompts[i].pick);
    add(deck.prompts[i].draw);
    add(deck.promptMasks ? deck.promptMasks[i] : 0);
  }
  for (std::uint16_t i = 0; i < deck.answersCount; ++i) {
    text(deck.answers[i].text);
    add(deck.answerMasks ? deck.answerMasks[i] : 0);
  }
  return hash;
}
}  // namespace

std::optional<std::string> Messages::createLanguage(std::string_view body) {
  if (body.empty() || body.size() > 1024) return std::nullopt;
  try {
    const json request = json::parse(body);
    if (!request.is_object() || request.size() > 1) return std::nullopt;
    if (request.empty()) return "de";
    if (!request.contains("language")) return std::nullopt;
    if (!request.at("language").is_string()) return std::nullopt;
    const std::string language = request.at("language").get<std::string>();
    if (language != "de" && language != "en") return std::nullopt;
    return language;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

std::string Messages::sessionCreated(std::string_view code, std::string_view hostToken) {
  return json{{"code", std::string(code)}, {"hostToken", std::string(hostToken)}}.dump();
}

std::string Messages::publicRoom(std::string_view code, std::string_view language) {
  json response;
  response["code"] = std::string(code);
  response["language"] = std::string(language);
  response["phase"] = "lobby";
  return response.dump();
}

std::string Messages::errorResponse(std::string_view errorCode) {
  return json{{"error", std::string(errorCode)}}.dump();
}

std::string Messages::version(std::string_view build) {
  return json{{"build", std::string(build)}}.dump();
}

std::string Messages::fame(const std::vector<FamePlayer>& players,
                           const std::vector<FameLine>& lines) {
  json playerList = json::array();
  for (const FamePlayer& player : players)
    playerList.push_back({{"name", player.name},
                          {"word", player.word},
                          {"games", player.games},
                          {"wins", player.wins},
                          {"rounds", player.rounds}});
  json lineList = json::array();
  for (const FameLine& line : lines)
    lineList.push_back({{"name", line.name}, {"word", line.word}, {"sentence", line.sentence}});
  return json{{"players", playerList}, {"lines", lineList}}.dump();
}

std::string Messages::packCatalog(const std::vector<std::unique_ptr<CardPack>>& packs) {
  json list = json::array();
  for (const auto& pack : packs) {
    if (pack->id.starts_with("custom-")) continue;  // room packs are private
    const auto mixable =
        std::count_if(pack->prompts.begin(), pack->prompts.end(), CsvPack::mixable);
    list.push_back({{"id", pack->id},
                    {"title", pack->title},
                    {"language", pack->language},
                    {"license", pack->license},
                    {"rightsHolder", pack->rightsHolder},
                    {"sourceUrl", pack->sourceUrl},
                    {"prompts", pack->prompts.size()},
                    {"answers", pack->answers.size()},
                    {"mixable", mixable},
                    {"defaultSelected", pack->defaultSelected},
                    {"awsMode", pack->awsMode}});
  }
  return json{{"packs", list}}.dump();
}

std::optional<std::vector<PackEntry>> Messages::readPackManifest(std::string_view text) {
  try {
    const json manifest = json::parse(text);
    std::vector<PackEntry> entries;
    for (const json& item : manifest.at("packs")) {
      const auto text = [&item](const char* key) { return item.at(key).get<std::string>(); };
      PackEntry entry{text("id"),      text("file"),         text("title"),    text("language"),
                      text("license"), text("rightsHolder"), text("sourceUrl")};
      for (const std::string* field : {&entry.id, &entry.file, &entry.title, &entry.language,
                                       &entry.license, &entry.rightsHolder, &entry.sourceUrl})
        if (field->empty()) return std::nullopt;
      if (item.contains("defaultSelected")) {
        if (!item.at("defaultSelected").is_boolean()) return std::nullopt;
        entry.defaultSelected = item.at("defaultSelected").get<bool>();
      }
      if (item.contains("awsMode")) {
        if (!item.at("awsMode").is_boolean()) return std::nullopt;
        entry.awsMode = item.at("awsMode").get<bool>();
      }
      if (item.contains("jokers")) {
        if (!item.at("jokers").is_string()) return std::nullopt;
        entry.jokers = item.at("jokers").get<std::string>();
        if (entry.jokers.empty()) return std::nullopt;
      }
      // File names, never paths: a manifest only reaches its own directory.
      for (const std::string* name : {&entry.file, &entry.jokers})
        if (name->find('/') != std::string::npos || name->find("..") != std::string::npos)
          return std::nullopt;
      entries.push_back(entry);
    }
    return entries;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

// Reuse the CSV reader for identical blank, UTF-8, length and control-char rules.
std::optional<CardPack> Messages::readCustomCards(std::string_view body) {
  try {
    const json request = json::parse(body);
    if (!request.is_object() || request.size() != 2 || !request.contains("prompts") ||
        !request.contains("answers"))
      return std::nullopt;
    const json& prompts = request.at("prompts");
    const json& answers = request.at("answers");
    if (!prompts.is_array() || !answers.is_array() || prompts.size() > 100 || answers.size() > 100)
      return std::nullopt;
    // An empty document removes the room's existing custom card pack.
    if (prompts.empty() && answers.empty()) return CardPack{};
    std::string csv = "typ,text\n";
    const auto append = [&csv](const json& cards, char type) {
      for (const json& item : cards) {
        if (!item.is_string()) return false;
        const std::string value = item.get<std::string>();
        if (value.find_first_of("\r\n") != std::string::npos) return false;
        csv += type;
        csv += ",\"";
        for (char c : value) {
          if (c == '"') csv += '"';
          csv += c;
        }
        csv += "\"\n";
      }
      return true;
    };
    if (!append(prompts, 'b') || !append(answers, 'w')) return std::nullopt;
    CardPack pack;
    pack.title = "Eigene Karten";
    pack.language = "de";
    pack.license = "User supplied";
    pack.rightsHolder = "Session host";
    pack.sourceUrl = "local";
    pack.defaultSelected = false;
    std::string error;
    if (!CsvPack::read(csv, pack, error)) return std::nullopt;
    return pack;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

std::string Messages::customCards(const CardPack* pack) {
  json prompts = json::array();
  json answers = json::array();
  if (pack != nullptr) {
    for (const PromptCard& card : pack->prompts) prompts.push_back(card.text);
    for (const std::string& card : pack->answers) answers.push_back(card);
  }
  json response = {{"prompts", prompts}, {"answers", answers}};
  if (pack != nullptr) response["id"] = pack->id;
  return response.dump();
}

std::optional<CardProposal> Messages::readProposal(std::string_view body) {
  try {
    const json request = json::parse(body);
    if (!request.is_object() || request.size() != 2 || !request.contains("type") ||
        !request.contains("text") || !request.at("type").is_string() ||
        !request.at("text").is_string())
      return std::nullopt;
    CardProposal proposal;
    proposal.type = request.at("type").get<std::string>();
    proposal.text = request.at("text").get<std::string>();
    if (proposal.type != "prompt" && proposal.type != "answer") return std::nullopt;
    json cards = {{"prompts", json::array()}, {"answers", json::array()}};
    cards[proposal.type == "prompt" ? "prompts" : "answers"].push_back(proposal.text);
    const auto valid = readCustomCards(cards.dump());
    if (!valid) return std::nullopt;
    proposal.text =
        proposal.type == "prompt" ? valid->prompts.front().text : valid->answers.front();
    return proposal;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

std::optional<ProposalDecision> Messages::readProposalDecision(std::string_view body) {
  try {
    const json request = json::parse(body);
    if (!request.is_object() || request.size() != 2 || !request.contains("id") ||
        !request.contains("approve") || !request.at("id").is_string() ||
        !request.at("approve").is_boolean())
      return std::nullopt;
    ProposalDecision decision;
    decision.id = request.at("id").get<std::string>();
    decision.approve = request.at("approve").get<bool>();
    if (decision.id.size() != 6) return std::nullopt;
    return decision;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

namespace {
// Tabs and line breaks only where a person writes prose; nowhere in the other fields.
bool plainText(const std::string& value, bool lineBreaks) {
  for (const char c : value) {
    const auto byte = static_cast<unsigned char>(c);
    if (lineBreaks && (c == '\n' || c == '\t')) continue;
    if (byte < 0x20 || byte == 0x7f) return false;
  }
  return true;
}

// UTF-8 continuation bytes start with 10; every other byte starts a character.
std::size_t characters(const std::string& value) {
  return static_cast<std::size_t>(std::count_if(value.begin(), value.end(), [](char c) {
    return (static_cast<unsigned char>(c) & 0xc0) != 0x80;
  }));
}

std::string trimmed(const std::string& value) {
  const auto first = value.find_first_not_of(" \t\n");
  if (first == std::string::npos) return {};
  return value.substr(first, value.find_last_not_of(" \t\n") - first + 1);
}
}  // namespace

// json::parse already rejects invalid UTF-8, so every accepted string is valid text.
std::optional<FeedbackRequest> Messages::readFeedback(std::string_view body) {
  try {
    const json request = json::parse(body);
    if (!request.is_object()) return std::nullopt;
    for (const auto& [field, value] : request.items()) {
      static const std::set<std::string> known = {
          "kind", "text", "version", "browser", "website", "context", "card", "reason", "issue"};
      if (!known.contains(field) || !value.is_string()) return std::nullopt;
    }
    for (const char* field : {"kind", "text", "version", "browser", "website"})
      if (!request.contains(field)) return std::nullopt;
    const auto field = [&request](const char* name) {
      return request.contains(name) ? request.at(name).get<std::string>() : std::string();
    };
    FeedbackRequest result;
    Feedback& message = result.message;
    message.kind = field("kind");
    message.text = trimmed(field("text"));
    message.version = field("version");
    message.browser = field("browser");
    message.context = trimmed(field("context"));
    message.card = trimmed(field("card"));
    message.reason = field("reason");
    result.honeypotFilled = !field("website").empty();

    const bool card = message.kind == "card";
    const bool vote = message.kind == "vote";
    if (!card && !vote && message.kind != "bug" && message.kind != "idea") return std::nullopt;
    // A +1 names an issue and nothing else.
    if (vote) {
      const std::string issue = field("issue");
      const auto [end, error] =
          std::from_chars(issue.data(), issue.data() + issue.size(), message.vote);
      if (error != std::errc{} || end != issue.data() + issue.size() || message.vote == 0 ||
          !message.text.empty() || request.contains("card") || request.contains("reason"))
        return std::nullopt;
    } else if (request.contains("issue")) {
      return std::nullopt;
    }
    // A card report says enough with card and reason; a note is optional.
    const std::size_t length = characters(message.text);
    if ((!card && !vote && length < kFeedbackMinCharacters) || length > kFeedbackMaxCharacters ||
        !plainText(message.text, true))
      return std::nullopt;
    if (characters(message.context) > kFeedbackMaxContext || !plainText(message.context, true))
      return std::nullopt;
    if (card) {
      static const std::set<std::string> reasons = {"typo", "grammar", "harsh", "other"};
      if (message.card.empty() || characters(message.card) > kFeedbackMaxCard ||
          !plainText(message.card, false) || !reasons.contains(message.reason))
        return std::nullopt;
    } else if (!vote && (request.contains("card") || request.contains("reason"))) {
      return std::nullopt;
    }
    if (message.version.size() > 64 || !plainText(message.version, false)) return std::nullopt;
    if (message.browser.size() > 512 || !plainText(message.browser, false)) return std::nullopt;
    return result;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

namespace {

// {"<field>": "<16 hex>"} and nothing else. Same form as Codes::validPlayerId: 16 hex digits,
// not all zero. Device ids and feedback tickets both come from Codes::playerId().
std::optional<std::string> readHexId(std::string_view body, const char* field) {
  try {
    const json request = json::parse(body);
    if (!request.is_object() || request.size() != 1 || !request.contains(field) ||
        !request.at(field).is_string())
      return std::nullopt;
    const std::string id = request.at(field).get<std::string>();
    const bool hex =
        id.size() == 16 && id.find_first_not_of("0123456789abcdef") == std::string::npos;
    if (!hex || id == "0000000000000000") return std::nullopt;
    return id;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

}  // namespace

std::optional<std::string> Messages::readPlayerId(std::string_view body) {
  return readHexId(body, "player");
}

std::optional<std::string> Messages::readTicket(std::string_view body) {
  return readHexId(body, "ticket");
}

std::string Messages::feedbackAccepted(std::string_view ticket) {
  return json{{"ok", true}, {"ticket", std::string(ticket)}}.dump();
}

std::string Messages::proposalQueue(const std::vector<CardProposal>& proposals) {
  json items = json::array();
  for (const CardProposal& item : proposals)
    items.push_back(
        {{"id", item.id}, {"author", item.author}, {"type", item.type}, {"text", item.text}});
  return json{{"proposals", items}}.dump();
}

std::string Messages::saveRoom(const RoomRecord& room) {
  json identities = json::array();
  for (const Identity& identity : room.identities)
    identities.push_back(
        {{"player", identity.playerId}, {"word", identity.word}, {"fame", identity.fame}});
  json lines = json::array();
  for (const MatchLine& line : room.lines)
    lines.push_back({{"name", line.name}, {"sentence", line.sentence}});
  json custom = nullptr;
  if (room.customPack) {
    custom = json::parse(customCards(&*room.customPack));
    custom["id"] = room.customPack->id;
  }
  json record = {
      {"schema", 5},           {"language", room.language}, {"hostToken", room.hostToken},
      {"packs", room.packs},   {"identities", identities},  {"lines", lines},
      {"locked", room.locked}, {"custom", custom}};
  // Schema 6 only when proposals exist: a rollback to a server without proposals can then
  // still restore every other room.
  if (!room.proposals.empty()) {
    json proposals = json::array();
    for (const CardProposal& item : room.proposals)
      proposals.push_back({{"id", item.id},
                           {"author", item.author},
                           {"type", item.type},
                           {"text", item.text},
                           {"seat", item.seat}});
    record["schema"] = 6;
    record["proposals"] = std::move(proposals);
  }
  const std::string head = record.dump();
  // room.state is already JSON text (saveState); spliced in rather than parsed again.
  return head.substr(0, head.size() - 1) + ",\"state\":" + room.state + "}";
}

std::optional<RoomRecord> Messages::loadRoom(std::string_view text) {
  try {
    const json record = json::parse(text);
    // Older schemas lack packs or player identities; such rooms are not restored.
    if (!record.is_object() ||
        !((record.size() == 8 && record.at("schema") == 4) ||
          (record.size() == 9 && record.at("schema") == 5) ||
          (record.size() == 10 && record.at("schema") == 6)) ||
        !record.at("language").is_string() || !record.at("hostToken").is_string() ||
        !record.at("packs").is_array() || !record.at("state").is_object())
      return std::nullopt;
    RoomRecord room;
    room.language = record.at("language").get<std::string>();
    room.hostToken = record.at("hostToken").get<std::string>();
    room.packs = record.at("packs").get<std::vector<std::string>>();
    room.state = record.at("state").dump();
    room.locked = record.at("locked").get<bool>();
    if (record.at("schema") >= 5 && !record.at("custom").is_null()) {
      json content = record.at("custom");
      if (!content.is_object() || !content.contains("id") || !content.at("id").is_string())
        return std::nullopt;
      const std::string id = content.at("id").get<std::string>();
      content.erase("id");
      auto custom = readCustomCards(content.dump());
      if (!custom || (custom->prompts.empty() && custom->answers.empty())) return std::nullopt;
      custom->id = id;
      room.customPack = std::move(*custom);
    }
    if (record.at("schema") == 6) {
      const json& proposals = record.at("proposals");
      if (!proposals.is_array() || proposals.size() > 24) return std::nullopt;
      for (const json& item : proposals) {
        if (!item.is_object() || item.size() != 5 || !item.at("id").is_string() ||
            !item.at("author").is_string() || !item.at("type").is_string() ||
            !item.at("text").is_string() || !item.at("seat").is_number_unsigned())
          return std::nullopt;
        CardProposal proposal;
        proposal.id = item.at("id").get<std::string>();
        proposal.author = item.at("author").get<std::string>();
        proposal.type = item.at("type").get<std::string>();
        proposal.text = item.at("text").get<std::string>();
        proposal.seat = item.at("seat").get<std::uint8_t>();
        if (proposal.id.size() != 6 || proposal.author.empty() || proposal.author.size() > 23 ||
            proposal.seat >= cardparty::kPlayers ||
            !readProposal(json{{"type", proposal.type}, {"text", proposal.text}}.dump()))
          return std::nullopt;
        room.proposals.push_back(std::move(proposal));
      }
    }
    for (const json& identity : record.at("identities"))
      // Rooms saved before the Wall of Fame was opt-in: their players were all in it.
      room.identities.push_back({identity.at("player").get<std::string>(),
                                 identity.at("word").get<std::uint8_t>(),
                                 identity.value("fame", true)});
    for (const json& line : record.at("lines"))
      room.lines.push_back(
          {line.at("name").get<std::string>(), line.at("sentence").get<std::string>()});
    return room;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

json Messages::saveGame(const Game& game) {
  json players = json::array();
  for (std::size_t i = 0; i < savedSeats(game); ++i) {
    const auto& player = game.players_[i];
    players.push_back({{"name", player.name},
                       {"seated", player.seated},
                       {"connected", player.connected},
                       {"submitted", player.submitted},
                       {"held", player.held},
                       {"swapped", player.swapped},
                       {"hand", player.hand},
                       {"size", player.size},
                       {"selected", player.selected},
                       {"points", player.points}});
  }
  json pile = json::array();
  for (std::size_t i = 0; i < std::max<std::size_t>(kLegacySlots, game.plays_); ++i)
    pile.push_back({{"author", game.pile_[i].author}, {"cards", game.pile_[i].cards}});
  return {
      {"rules",
       {{"hand", game.rules_.hand}, {"rounds", game.rules_.rounds}, {"rando", game.rules_.rando}}},
      {"rng", game.rng_},
      {"phase", game.phase_},
      {"count", game.count_},
      {"czar", game.czar_},
      {"pick", game.pick_},
      {"draw", game.draw_},
      {"round", game.round_},
      {"prompt", game.prompt_},
      {"plays", game.plays_},
      {"selected", game.selected_},
      {"winner", game.winner_},
      {"aborted", game.aborted_},
      {"players", players},
      {"pile", pile},
      {"enabled", game.enabled_},
      {"requestedRounds", game.requestedRounds_},
      {"drawnAnswers", game.drawnAnswers_},
      {"drawnPrompts", game.drawnPrompts_}};
}

// Explicit fields keep the on-disk format independent of padding and class layout.
// Longer than the usual function budget because it mirrors one complete game record.
void Messages::loadGame(const json& state, Game& game) {
  const json& rules = state.at("rules");
  game.rules_ = Rules{static_cast<std::uint8_t>(number(rules.at("hand"), 10)),
                      static_cast<std::uint8_t>(number(rules.at("rounds"), 255)),
                      rules.at("rando").get<bool>()};
  if (!Game::validDeck(*game.deck_, game.rules_)) throw std::runtime_error("Invalid rules");
  game.rng_ = number(state.at("rng"), UINT32_MAX);
  if (!game.rng_) throw std::runtime_error("Invalid random state");
  game.phase_ = static_cast<Phase>(number(state.at("phase"), 4));
  game.count_ = number(state.at("count"), kPlayers);
  game.czar_ = seatNumber(state.at("czar"));
  game.pick_ = number(state.at("pick"), kPickMax);
  game.draw_ = number(state.at("draw"), 2);
  game.round_ = number(state.at("round"), UINT16_MAX);
  game.prompt_ = cardNumber(state.at("prompt"), game.deck_->promptsCount);
  game.plays_ = number(state.at("plays"), kPileMax);
  game.selected_ = seatNumber(state.at("selected"));
  const auto winner = number(state.at("winner"), kNone);
  if (winner >= kPlayers && winner != kNone && winner != kRando)
    throw std::runtime_error("Invalid winner");
  game.winner_ = winner;
  game.aborted_ = state.at("aborted").get<bool>();
  game.enabled_ = number(state.at("enabled"), UINT16_MAX);
  game.requestedRounds_ = number(state.at("requestedRounds"), 255);
  const json& players = state.at("players");
  const std::size_t seats = slotArray(players, kPlayers);
  unsigned seated = 0;
  for (std::size_t i = seats; i < kPlayers; ++i) game.players_[i] = Game::Player{};
  for (unsigned i = 0; i < seats; ++i) {
    auto& player = game.players_[i];
    const json& value = players[i];
    const std::string name = value.at("name").get<std::string>();
    if (name.size() > 23 || name.find('\0') != std::string::npos)
      throw std::runtime_error("Invalid name");
    std::fill(std::begin(player.name), std::end(player.name), 0);
    std::copy(name.begin(), name.end(), player.name);
    player.seated = value.at("seated").get<bool>();
    player.connected = value.at("connected").get<bool>();
    player.submitted = value.at("submitted").get<bool>();
    player.held = value.at("held").get<bool>();
    player.swapped = value.at("swapped").get<bool>();
    player.size = number(value.at("size"), kHandMax);
    player.points = number(value.at("points"), UINT16_MAX);
    arraySize(value.at("hand"), kHandMax);
    arraySize(value.at("selected"), kPickMax);
    for (unsigned j = 0; j < kHandMax; ++j) {
      player.hand[j] = cardNumber(value.at("hand")[j], game.deck_->answersCount);
      if (j < player.size && player.hand[j] == kNoCard)
        throw std::runtime_error("Missing hand card");
    }
    for (unsigned j = 0; j < kPickMax; ++j) {
      const auto slot = number(value.at("selected")[j], kNone);
      if (slot != kNone && slot >= player.size) throw std::runtime_error("Invalid hand slot");
      player.selected[j] = slot;
    }
    if (player.seated) {
      ++seated;
      if (name.empty()) throw std::runtime_error("Missing name");
    }
  }
  if (seated != game.count_) throw std::runtime_error("Invalid seat count");
  const std::size_t slots = slotArray(state.at("pile"), kPileMax);
  if (game.plays_ > slots) throw std::runtime_error("Invalid play count");
  for (std::size_t i = slots; i < kPileMax; ++i) game.pile_[i] = Game::Play{};
  for (unsigned i = 0; i < slots; ++i) {
    const json& value = state.at("pile")[i];
    const auto author = number(value.at("author"), kNone);
    if (author >= kPlayers && author != kNone && author != kRando)
      throw std::runtime_error("Invalid author");
    game.pile_[i].author = author;
    arraySize(value.at("cards"), kPickMax);
    for (unsigned j = 0; j < kPickMax; ++j) {
      game.pile_[i].cards[j] = cardNumber(value.at("cards")[j], game.deck_->answersCount);
      if (i < game.plays_ && j < game.pick_ && game.pile_[i].cards[j] == kNoCard)
        throw std::runtime_error("Missing play card");
    }
  }
  arraySize(state.at("drawnAnswers"), Game::kCardWords);
  arraySize(state.at("drawnPrompts"), Game::kCardWords);
  for (unsigned i = 0; i < Game::kCardWords; ++i) {
    game.drawnAnswers_[i] = number(state.at("drawnAnswers")[i], UINT32_MAX);
    game.drawnPrompts_[i] = number(state.at("drawnPrompts")[i], UINT32_MAX);
  }
  if (game.phase_ == Phase::Playing || game.phase_ == Phase::Judging) {
    if (game.czar_ >= kPlayers || !game.players_[game.czar_].seated || !game.round_ ||
        game.prompt_ == kNoCard || game.pick_ != game.deck_->prompts[game.prompt_].pick ||
        game.draw_ != game.deck_->prompts[game.prompt_].draw)
      throw std::runtime_error("Invalid active round");
  }
  if (game.selected_ != kNone && game.selected_ >= game.plays_)
    throw std::runtime_error("Invalid chosen play");
}

json Messages::saveTable(const Table& table, std::uint32_t now) {
  const Settings& settings = table.settings_;
  json offline = json::array();
  for (std::size_t i = 0; i < savedSeats(table.game_); ++i) {
    const std::uint32_t since = table.offlineSince_[i];
    offline.push_back(since ? json(static_cast<std::uint32_t>(now - since)) : json(nullptr));
  }
  return {{"settings",
           {{"hand", settings.hand},
            {"rounds", settings.rounds},
            {"answerSecs", settings.answerSecs},
            {"extensionSecs", settings.extensionSecs},
            {"jurorSecs", settings.jurorSecs},
            {"autoSecs", settings.autoSecs},
            {"rando", settings.rando}}},
          {"clock", table.clock_},
          {"remaining", table.left(now)},
          {"extended", table.extended_},
          {"ended", table.endedByHost_},
          {"pausedBy", table.pausedBy_},
          {"blockedOn", table.blockedOn_},
          {"votes", table.votes_},
          {"offline", offline},
          {"lastPhase", table.lastPhase_},
          {"lastRound", table.lastRound_}};
}
void Messages::loadTable(const json& state, Table& table, std::uint32_t now) {
  const json& settings = state.at("settings");
  Settings loaded;
  loaded.rounds = static_cast<std::uint8_t>(number(settings.at("rounds"), 255));
  loaded.answerSecs = static_cast<std::uint8_t>(number(settings.at("answerSecs"), 255));
  loaded.extensionSecs = static_cast<std::uint8_t>(number(settings.at("extensionSecs"), 255));
  loaded.jurorSecs = static_cast<std::uint8_t>(number(settings.at("jurorSecs"), 255));
  loaded.autoSecs = static_cast<std::uint8_t>(number(settings.at("autoSecs"), 255));
  loaded.rando = settings.at("rando").get<bool>();
  loaded.hand = table.game_.rules_.hand;
  if (settings.contains("hand"))
    loaded.hand = static_cast<std::uint8_t>(number(settings.at("hand"), 10));
  table.settings_ = loaded;
  // Old Redis snapshots have no hand setting; retain their game's saved
  // hand size instead of silently replacing ten cards with the new default.
  if (table.settings_.hand != table.game_.rules_.hand)
    throw std::runtime_error("Hand setting does not match game rules");
  table.clock_ = static_cast<Table::Clock>(number(state.at("clock"), 3));
  table.left_ = number(state.at("remaining"), INT32_MAX);
  table.deadline_ = now + table.left_;
  table.extended_ = state.at("extended").get<bool>();
  table.endedByHost_ = state.at("ended").get<bool>();
  table.pausedBy_ = seatNumber(state.at("pausedBy"), true);
  table.blockedOn_ = seatNumber(state.at("blockedOn"));
  table.votes_ = number(state.at("votes"), (1u << kPlayers) - 1);
  table.lastPhase_ = static_cast<Phase>(number(state.at("lastPhase"), 4));
  table.lastRound_ = number(state.at("lastRound"), UINT16_MAX);
  const std::size_t seats = slotArray(state.at("offline"), kPlayers);
  for (std::size_t i = seats; i < kPlayers; ++i) table.offlineSince_[i] = 0;
  for (unsigned i = 0; i < seats; ++i) {
    const json& elapsed = state.at("offline")[i];
    table.offlineSince_[i] = elapsed.is_null() ? 0 : now - number(elapsed, INT32_MAX);
    if (!elapsed.is_null() && !table.offlineSince_[i]) table.offlineSince_[i] = 1;
  }
}
void Messages::copyTable(const Table& source, Table& target) {
  target.settings_ = source.settings_;
  target.clock_ = source.clock_;
  target.deadline_ = source.deadline_;
  target.left_ = source.left_;
  target.extended_ = source.extended_;
  target.endedByHost_ = source.endedByHost_;
  target.pausedBy_ = source.pausedBy_;
  target.blockedOn_ = source.blockedOn_;
  target.votes_ = source.votes_;
  std::copy(std::begin(source.offlineSince_), std::end(source.offlineSince_), target.offlineSince_);
  target.lastPhase_ = source.lastPhase_;
  target.lastRound_ = source.lastRound_;
}
json Messages::saveSeats(const Sessions& seats) {
  json result = json::array();
  for (std::size_t i = 0; i < savedSeats(seats.game_); ++i) {
    const auto& seat = seats.seats_[i];
    result.push_back({{"registered", seat.registered},
                      {"connected", seat.connected},
                      {"connection", seat.connection},
                      {"revision", seat.revision},
                      {"secret", seat.secret}});
  }
  return result;
}
void Messages::loadSeats(const json& state, Sessions& seats) {
  const std::size_t count = slotArray(state, kPlayers);
  seats.reset();
  for (unsigned i = 0; i < count; ++i) {
    auto& seat = seats.seats_[i];
    const json& value = state[i];
    seat.registered = value.at("registered").get<bool>();
    seat.connected = value.at("connected").get<bool>();
    seat.connection = number(value.at("connection"), UINT32_MAX);
    seat.revision = number(value.at("revision"), UINT32_MAX);
    arraySize(value.at("secret"), kTicketBytes);
    for (unsigned j = 0; j < kTicketBytes; ++j) seat.secret[j] = number(value.at("secret")[j], 255);
    if (!seat.registered) {
      if (seat.connected) throw std::runtime_error("Unregistered connection");
      continue;
    }
    if (!seats.game_.players_[i].seated || !Sessions::validSecret(seat.secret) ||
        (seat.connected && seat.connection == kNoConnection))
      throw std::runtime_error("Invalid registered seat");
    for (unsigned j = 0; j < i; ++j) {
      const auto& prior = seats.seats_[j];
      if (prior.registered &&
          (Sessions::sameSecret(prior.secret, seat.secret) ||
           (prior.connected && seat.connected && prior.connection == seat.connection)))
        throw std::runtime_error("Duplicate seat binding");
    }
  }
}
std::string Messages::saveState(const Game& game, const Table& table, const Sessions& seats,
                                std::uint32_t now) {
  if (!game.deck_ || &table.game_ != &game || &seats.game_ != &game)
    throw std::runtime_error("Snapshot requires a configured game and matching owners");
  return json{{"schema", 1},
              {"deck", deckIdentity(*game.deck_)},
              {"game", saveGame(game)},
              {"table", saveTable(table, now)},
              {"seats", saveSeats(seats)}}
      .dump();
}
bool Messages::loadState(std::string_view text, Game& game, Table& table, Sessions& seats,
                         std::uint32_t now) {
  if (!game.deck_ || &table.game_ != &game || &seats.game_ != &game || text.size() > 65536)
    return false;
  try {
    const json state = json::parse(text);
    if (number(state.at("schema"), UINT32_MAX) != 1 ||
        number(state.at("deck"), UINT64_MAX) != deckIdentity(*game.deck_))
      return false;
    Game candidate = game;
    Table candidateTable(candidate);
    Sessions candidateSeats(candidate);
    loadGame(state.at("game"), candidate);
    loadTable(state.at("table"), candidateTable, now);
    loadSeats(state.at("seats"), candidateSeats);
    game = candidate;
    copyTable(candidateTable, table);
    std::copy(std::begin(candidateSeats.seats_), std::end(candidateSeats.seats_), seats.seats_);
    return true;
  } catch (const json::exception&) {
    return false;
  } catch (const std::runtime_error&) {
    return false;
  }
}
}  // namespace caw
