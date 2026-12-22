// Values go into SQL only through quote(); nothing here builds SQL from raw input.
#include "PostgresStore.h"

#include <pqxx/pqxx>

#include "log.h"
#include "net/Messages.h"
#include "session/PlayerWords.h"

namespace caw {
namespace {

constexpr const char* kSchema = R"SQL(
CREATE TABLE IF NOT EXISTS players (
  id text PRIMARY KEY,
  name text NOT NULL,
  word smallint NOT NULL,
  games integer NOT NULL DEFAULT 0,
  wins integer NOT NULL DEFAULT 0,
  rounds integer NOT NULL DEFAULT 0,
  last_seen timestamptz NOT NULL DEFAULT now()
);
CREATE TABLE IF NOT EXISTS winning_lines (
  id bigserial PRIMARY KEY,
  player_id text NOT NULL REFERENCES players(id) ON DELETE CASCADE,
  sentence text NOT NULL,
  created_at timestamptz NOT NULL DEFAULT now()
);
CREATE TABLE IF NOT EXISTS feedback (
  id bigserial PRIMARY KEY,
  kind text NOT NULL,
  message text NOT NULL,
  version text NOT NULL,
  browser text NOT NULL,
  created_at timestamptz NOT NULL DEFAULT now()
);
-- The GitHub issue a scheduled workflow opened for the message; NULL until then.
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS issue integer;
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS context text NOT NULL DEFAULT '';
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS card text NOT NULL DEFAULT '';
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS reason text NOT NULL DEFAULT '';
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS ticket text NOT NULL DEFAULT '';
-- Set by the operator (bin/feedback approve); only approved messages become public issues.
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS approved boolean NOT NULL DEFAULT false;
-- The sender took the report back. Its text is gone already; the row only waits until the
-- issue workflow has emptied and closed the issue (bin/feedback withdrawn, forget).
ALTER TABLE feedback ADD COLUMN IF NOT EXISTS withdrawn boolean NOT NULL DEFAULT false;
-- Since the Wall of Fame is opt-in, only players who chose it are listed. Rows from before
-- stay hidden until their device plays again with the choice made, or expire.
ALTER TABLE players ADD COLUMN IF NOT EXISTS listed boolean NOT NULL DEFAULT false;
-- How much the game is played, one row per German calendar day. Sums only: nothing here may
-- ever tell one player, device or room from another. Read with bin/usage.
CREATE TABLE IF NOT EXISTS daily_usage (
  day date PRIMARY KEY,
  matches_started integer NOT NULL DEFAULT 0,
  matches_finished integer NOT NULL DEFAULT 0,
  players integer NOT NULL DEFAULT 0
);
)SQL";

// Someone who plays two matches counts twice; telling them apart would need an id.
void countUsage(pqxx::work& tx, int started, int finished, int players) {
  tx.exec("INSERT INTO daily_usage AS total VALUES ((now() AT TIME ZONE 'Europe/Berlin')::date, " +
          std::to_string(started) + ", " + std::to_string(finished) + ", " +
          std::to_string(players) +
          ") ON CONFLICT (day) DO UPDATE SET "
          "matches_started = total.matches_started + EXCLUDED.matches_started, "
          "matches_finished = total.matches_finished + EXCLUDED.matches_finished, "
          "players = total.players + EXCLUDED.players");
}

void recordEvent(pqxx::work& tx, const HistoryEvent& event) {
  if (event.kind == HistoryEvent::Kind::MatchStarted) return countUsage(tx, 1, 0, event.players);
  if (event.kind == HistoryEvent::Kind::MatchFinished) return countUsage(tx, 0, 1, 0);
  const std::string id = tx.quote(event.playerId);
  if (event.kind == HistoryEvent::Kind::Forget) {
    tx.exec("DELETE FROM players WHERE id = " + id);  // winning_lines go with it (CASCADE)
    return;
  }
  // Only players who chose the Wall of Fame get this far, so every row written is listed.
  tx.exec("INSERT INTO players (id, name, word, last_seen, listed) VALUES (" + id + ", " +
          tx.quote(event.name) + ", " + std::to_string(event.word) +
          ", now(), true) ON CONFLICT (id) DO UPDATE SET name = EXCLUDED.name, "
          "word = EXCLUDED.word, last_seen = now(), listed = true");
  if (event.kind == HistoryEvent::Kind::RoundWon) {
    tx.exec("UPDATE players SET rounds = rounds + 1 WHERE id = " + id);
    tx.exec("INSERT INTO winning_lines (player_id, sentence) VALUES (" + id + ", " +
            tx.quote(event.sentence) + ")");
  } else {
    tx.exec("UPDATE players SET games = games + 1, wins = wins + " +
            std::string(event.wonMatch ? "1" : "0") + " WHERE id = " + id);
  }
}

// No IPs, no tickets, nothing older than needed.
void dropOldRows(pqxx::work& tx) {
  tx.exec("DELETE FROM players WHERE last_seen < now() - interval '" +
          std::to_string(PostgresStore::kKeepDays) + " days'");
  tx.exec(
      "DELETE FROM winning_lines WHERE id <= (SELECT id FROM winning_lines ORDER BY id DESC "
      "OFFSET " +
      std::to_string(PostgresStore::kKeepLines) + " LIMIT 1)");
}

// Unread reports go at once. Approved ones may be on their way to GitHub right now, so the row
// stays without its text until the workflow has dealt with the issue.
void withdraw(pqxx::work& tx, const std::string& ticket) {
  const std::string match = "ticket = " + tx.quote(ticket) + " AND NOT withdrawn";
  tx.exec("DELETE FROM feedback WHERE " + match + " AND issue IS NULL AND NOT approved");
  tx.exec(
      "UPDATE feedback SET withdrawn = true, message = '', context = '', card = '', "
      "browser = '', version = '', ticket = '' WHERE " +
      match);
}

void saveMessage(pqxx::work& tx, const Feedback& message) {
  if (message.kind == "withdraw") {
    withdraw(tx, message.ticket);
    return;
  }
  // A +1 belongs to its issue from the start, so the issue workflow never opens one for it.
  const std::string issue = message.vote ? std::to_string(message.vote) : "NULL";
  tx.exec(
      "INSERT INTO feedback (kind, message, version, browser, context, card, reason, ticket, "
      "issue) VALUES (" +
      tx.quote(message.kind) + ", " + tx.quote(message.text) + ", " + tx.quote(message.version) +
      ", " + tx.quote(message.browser) + ", " + tx.quote(message.context) + ", " +
      tx.quote(message.card) + ", " + tx.quote(message.reason) + ", " + tx.quote(message.ticket) +
      ", " + issue + ")");
}

}  // namespace

// A dead database must not hold the persistence thread for long.
PostgresStore::PostgresStore(std::string url, FameCache& fame)
    : url_(url + (url.find('?') == std::string::npos ? "?" : "&") + "connect_timeout=2"),
      fame_(fame) {}

PostgresStore::~PostgresStore() = default;

bool PostgresStore::connect() {
  try {
    if (connection_ && connection_->is_open()) return true;
    connection_ = std::make_unique<pqxx::connection>(url_);
    if (!schemaReady_) {
      pqxx::work tx(*connection_);
      tx.exec(kSchema);
      tx.commit();
      schemaReady_ = true;
    }
    return true;
  } catch (const std::exception& error) {
    log::warn(std::string("Postgres unavailable: ") + error.what());
    connection_.reset();
    return false;
  }
}

bool PostgresStore::prepare() {
  if (!connect()) return false;
  refreshFame();
  return true;
}

// A Postgres restart leaves the old connection dead; one fresh attempt saves the batch.
bool PostgresStore::record(const std::vector<HistoryEvent>& events) {
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (!connect()) return false;
    try {
      pqxx::work tx(*connection_);
      for (const HistoryEvent& event : events) recordEvent(tx, event);
      dropOldRows(tx);
      tx.commit();
      refreshFame();
      return true;
    } catch (const std::exception& error) {
      log::warn(std::string("Statistics not saved: ") + error.what());
      connection_.reset();
    }
  }
  return false;
}

// Like the statistics: one fresh attempt after a dropped connection, old messages expire.
bool PostgresStore::saveFeedback(const std::vector<Feedback>& messages) {
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (!connect()) return false;
    try {
      pqxx::work tx(*connection_);
      for (const Feedback& message : messages) saveMessage(tx, message);
      tx.exec("DELETE FROM feedback WHERE created_at < now() - interval '" +
              std::to_string(kKeepDays) + " days'");
      tx.commit();
      return true;
    } catch (const std::exception& error) {
      log::warn(std::string("Feedback not saved: ") + error.what());
      connection_.reset();
    }
  }
  return false;
}

void PostgresStore::refreshFame() {
  try {
    pqxx::work tx(*connection_);
    std::vector<FamePlayer> players;
    for (const auto& row :
         tx.exec("SELECT name, word, games, wins, rounds FROM players WHERE listed "
                 "ORDER BY wins DESC, rounds DESC, games DESC, last_seen DESC LIMIT 100"))
      players.push_back(
          {row[0].as<std::string>(), playerWord(static_cast<std::uint8_t>(row[1].as<int>())),
           row[2].as<std::uint32_t>(), row[3].as<std::uint32_t>(), row[4].as<std::uint32_t>()});
    std::vector<FameLine> lines;
    for (const auto& row :
         tx.exec("SELECT p.name, p.word, l.sentence FROM winning_lines l "
                 "JOIN players p ON p.id = l.player_id WHERE p.listed ORDER BY l.id DESC LIMIT 20"))
      lines.push_back({row[0].as<std::string>(),
                       playerWord(static_cast<std::uint8_t>(row[1].as<int>())),
                       row[2].as<std::string>()});
    fame_.set(Messages::fame(players, lines));
  } catch (const std::exception& error) {
    log::warn(std::string("Wall of Fame not refreshed: ") + error.what());
    connection_.reset();
  }
}

}  // namespace caw
