// JSON for snapshots, REST answers and pack manifests; live game frames are in Protocol.cpp.
#pragma once
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/CardPartySessions.h"
#include "game/CardPartyTable.h"
#include "packs/CardPack.h"
#include "session/RoomExtras.h"
#include "store/Fame.h"
#include "store/Feedback.h"

namespace caw {

// One room as stored in Redis: everything needed to bring it back after a restart.
struct RoomRecord {
  std::string language;
  std::string hostToken;
  std::vector<std::string> packs;  // the deck is rebuilt from these before the state loads
  std::string state;               // Session::saveState()
  std::vector<Identity> identities;
  std::vector<MatchLine> lines;
  bool locked = false;
  std::optional<CardPack> customPack = std::nullopt;  // only this room may use these texts
  std::vector<CardProposal> proposals = {};
};

// POST /api/feedback. `website` is a field people never see; only bots fill it in.
struct FeedbackRequest {
  Feedback message;
  bool honeypotFilled = false;
};

class Messages {
 public:
  // The create endpoint currently accepts {} or a supported language only.
  static std::optional<std::string> createLanguage(std::string_view body);
  static std::string sessionCreated(std::string_view code, std::string_view hostToken);
  static std::string publicRoom(std::string_view code, std::string_view language);
  static std::string errorResponse(std::string_view errorCode);
  // GET /api/version: {"build":"sha-<commit>"}; the players' version number lives in web/.
  static std::string version(std::string_view build);
  // GET /api/fame: names with their word, counts and recent winning sentences; no ids.
  static std::string fame(const std::vector<FamePlayer>& players,
                          const std::vector<FameLine>& lines);
  // GET /api/packs: what the host can choose from, with counts and credits.
  static std::string packCatalog(const std::vector<std::unique_ptr<CardPack>>& packs);
  // {"packs":[{id,file,title,language,license,rightsHolder,sourceUrl}]}; nothing if any
  // entry lacks a field. License and rights holder are required, never guessed.
  static std::optional<std::vector<PackEntry>> readPackManifest(std::string_view text);
  // Accepts strict JSON arrays of user-authored cards using CSV validation limits.
  static std::optional<CardPack> readCustomCards(std::string_view body);
  // Only card text, never host credentials. Empty arrays if no custom pack exists.
  static std::string customCards(const CardPack* pack);
  static std::optional<CardProposal> readProposal(std::string_view body);
  static std::optional<ProposalDecision> readProposalDecision(std::string_view body);
  // Limits for a feedback message in characters, as the page counts them.
  static constexpr std::size_t kFeedbackMinCharacters = 10;
  static constexpr std::size_t kFeedbackMaxCharacters = 4000;
  static constexpr std::size_t kFeedbackMaxContext = 2000;
  static constexpr std::size_t kFeedbackMaxCard = 300;
  // {"kind":"bug"|"idea","text","version","browser","website"} plus an optional "context";
  // a card report has kind "card", "card" and "reason", and its text may be empty; a +1 has
  // kind "vote", an "issue" number as a string and empty text.
  // Nothing if any field is missing, extra, too long, or carries control characters
  // (text and context may hold line breaks). Version ≤ 64, browser ≤ 512 bytes.
  static std::optional<FeedbackRequest> readFeedback(std::string_view body);
  // {"player": "<16 hex>"}: the device id that leaves the Wall of Fame.
  static std::optional<std::string> readPlayerId(std::string_view body);
  // {"ticket": "<16 hex>"}: the status ticket of a report its sender withdraws.
  static std::optional<std::string> readTicket(std::string_view body);
  // {"ok":true,"ticket":"..."}: the sender keeps the ticket to look up the status.
  static std::string feedbackAccepted(std::string_view ticket);
  static std::string proposalQueue(const std::vector<CardProposal>& proposals);
  // Contains the host token and private hands: only for Redis.
  static std::string saveRoom(const RoomRecord& room);
  // Nothing if the text is not a complete, current room record.
  static std::optional<RoomRecord> loadRoom(std::string_view text);
  // Contains private hands and tickets: only pass this snapshot to internal persistence.
  static std::string saveState(const cardparty::Game& game, const cardparty::Table& table,
                               const cardparty::Sessions& seats, std::uint32_t now);
  // Requires the same immutable deck and reattached blocker; failure leaves all targets intact.
  static bool loadState(std::string_view text, cardparty::Game& game, cardparty::Table& table,
                        cardparty::Sessions& seats, std::uint32_t now);

 private:
  static nlohmann::json saveGame(const cardparty::Game& game);
  static void loadGame(const nlohmann::json& state, cardparty::Game& game);
  static nlohmann::json saveTable(const cardparty::Table& table, std::uint32_t now);
  static void loadTable(const nlohmann::json& state, cardparty::Table& table, std::uint32_t now);
  static nlohmann::json saveSeats(const cardparty::Sessions& seats);
  static void loadSeats(const nlohmann::json& state, cardparty::Sessions& seats);
  static void copyTable(const cardparty::Table& source, cardparty::Table& target);
};
}  // namespace caw
