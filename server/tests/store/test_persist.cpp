// Snapshots reach the store in the background, newest per room, all of them on stop.
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>

#include "TestPacks.h"
#include "net/Messages.h"
#include "session/SessionRegistry.h"
#include "store/PersistQueue.h"

using caw::PersistQueue;
using caw::SessionRegistry;

namespace {
// Records every save; the queue's thread writes, the test thread reads after stop().
struct FakeStore final : caw::SnapshotStore {
  std::mutex mutex;
  std::map<std::string, std::string> latest;
  std::map<std::string, int> saves;
  bool save(const std::string& code, const std::string& snapshot) override {
    std::lock_guard<std::mutex> lock(mutex);
    latest[code] = snapshot;
    ++saves[code];
    return true;
  }
  std::vector<std::pair<std::string, std::string>> loadAll() override {
    return {latest.begin(), latest.end()};
  }
};

// Simulates a single lost Redis connection after the queue has taken its batch.
struct FlakyStore final : caw::SnapshotStore {
  std::mutex mutex;
  std::condition_variable failedWake;
  bool failedOnce = false;
  int attempts = 0;
  std::map<std::string, std::string> latest;

  bool save(const std::string& code, const std::string& snapshot) override {
    std::lock_guard<std::mutex> lock(mutex);
    ++attempts;
    if (!failedOnce) {
      failedOnce = true;
      failedWake.notify_one();
      return false;
    }
    latest[code] = snapshot;
    return true;
  }
  std::vector<std::pair<std::string, std::string>> loadAll() override {
    std::lock_guard<std::mutex> lock(mutex);
    return {latest.begin(), latest.end()};
  }
};

// Holds one write open until the test releases it, like a slow Redis round trip.
struct GatedStore final : caw::SnapshotStore {
  std::mutex mutex;
  std::condition_variable wake;
  bool started = false;
  bool released = false;
  std::string saved;

  bool save(const std::string&, const std::string& snapshot) override {
    std::unique_lock<std::mutex> lock(mutex);
    started = true;
    wake.notify_all();
    wake.wait(lock, [this] { return released; });
    saved = snapshot;
    return true;
  }
  std::vector<std::pair<std::string, std::string>> loadAll() override { return {}; }
};

struct BrokenStore final : caw::SnapshotStore {
  int attempts = 0;
  bool save(const std::string&, const std::string&) override {
    ++attempts;
    return false;
  }
  std::vector<std::pair<std::string, std::string>> loadAll() override { return {}; }
};

struct FakeHistory final : caw::HistoryStore {
  std::mutex mutex;
  std::vector<caw::HistoryEvent> events;
  std::vector<caw::Feedback> feedback;
  bool record(const std::vector<caw::HistoryEvent>& batch) override {
    std::lock_guard<std::mutex> lock(mutex);
    events.insert(events.end(), batch.begin(), batch.end());
    return true;
  }
  bool saveFeedback(const std::vector<caw::Feedback>& messages) override {
    std::lock_guard<std::mutex> lock(mutex);
    feedback.insert(feedback.end(), messages.begin(), messages.end());
    return true;
  }
};
// Postgres is down for the first feedback write, then back.
struct FlakyFeedback final : caw::HistoryStore {
  std::mutex mutex;
  std::condition_variable failedWake;
  bool failedOnce = false;
  std::vector<caw::Feedback> feedback;
  bool record(const std::vector<caw::HistoryEvent>&) override { return true; }
  bool saveFeedback(const std::vector<caw::Feedback>& messages) override {
    std::lock_guard<std::mutex> lock(mutex);
    if (!failedOnce) {
      failedOnce = true;
      failedWake.notify_one();
      return false;
    }
    feedback.insert(feedback.end(), messages.begin(), messages.end());
    return true;
  }
};
}  // namespace

TEST_CASE("feedback survives a Postgres outage and new feedback is refused meanwhile") {
  FakeStore store;
  FlakyFeedback history;
  PersistQueue queue(store, history);
  REQUIRE(queue.pushFeedback({"bug", "Erste Nachricht", "1.3.0", "Mozilla/5.0"}));
  {
    std::unique_lock<std::mutex> lock(history.mutex);
    history.failedWake.wait(lock, [&history] { return history.failedOnce; });
  }
  // The failed write is retried after a second; until then nobody is thanked falsely.
  bool refused = false;
  for (int i = 0; i < 50 && !refused; ++i) {
    refused = !queue.pushFeedback({"idea", "Waehrend des Ausfalls", "1.3.0", "Mozilla/5.0"});
    if (!refused) std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(refused);
  for (int i = 0; i < 300; ++i) {
    {
      std::lock_guard<std::mutex> lock(history.mutex);
      if (!history.feedback.empty()) break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  queue.stop();
  REQUIRE_FALSE(history.feedback.empty());
  CHECK(history.feedback.front().text == "Erste Nachricht");
}

TEST_CASE("statistics are appended, never replaced, and all written on stop") {
  FakeStore store;
  FakeHistory history;
  {
    PersistQueue queue(store, history);
    for (int i = 0; i < 50; ++i)
      queue.pushHistory({{caw::HistoryEvent::Kind::RoundWon, "00000000000000aa", "Ada", 0, false,
                          "Satz " + std::to_string(i)}});
    queue.pushHistory({});
    queue.stop();
  }
  REQUIRE(history.events.size() == 50);
  CHECK(history.events.front().sentence == "Satz 0");
  CHECK(history.events.back().sentence == "Satz 49");
}

TEST_CASE("feedback is saved in order and all of it on stop") {
  FakeStore store;
  FakeHistory history;
  {
    PersistQueue queue(store, history);
    for (int i = 0; i < 20; ++i)
      queue.pushFeedback({"idea", "Idee " + std::to_string(i), "1.2.0", "Mozilla/5.0"});
    queue.stop();
  }
  REQUIRE(history.feedback.size() == 20);
  CHECK(history.feedback.front().text == "Idee 0");
  CHECK(history.feedback.back().text == "Idee 19");
  CHECK(store.latest.empty());
}

TEST_CASE("stop saves the newest snapshot of every room") {
  FakeStore store;
  {
    FakeHistory history;
    PersistQueue queue(store, history);
    for (int i = 0; i < 1000; ++i) queue.push("AAAAAA", std::to_string(i));
    queue.push("BBBBBB", "only");
    queue.stop();
    queue.stop();  // harmless twice
  }
  CHECK(store.latest["AAAAAA"] == "999");
  CHECK(store.latest["BBBBBB"] == "only");
  // Waiting snapshots of one room are replaced, not all written.
  CHECK(store.saves["AAAAAA"] <= 1000);
}

TEST_CASE("failed snapshots retry without replacing newer room state") {
  FlakyStore store;
  FakeHistory history;
  {
    PersistQueue queue(store, history);
    queue.push("AAAAAA", "stale");
    // Make the first failure deterministic before sending the next state.
    {
      std::unique_lock<std::mutex> lock(store.mutex);
      REQUIRE(store.failedWake.wait_for(lock, std::chrono::seconds(3),
                                        [&store] { return store.failedOnce; }));
    }
    queue.push("AAAAAA", "latest");
    queue.stop();
  }
  CHECK(store.attempts >= 2);
  REQUIRE(store.latest.count("AAAAAA") == 1);
  CHECK(store.latest["AAAAAA"] == "latest");
}

TEST_CASE("a permanent Redis error does not hang shutdown indefinitely") {
  BrokenStore store;
  FakeHistory history;
  {
    PersistQueue queue(store, history);
    queue.push("AAAAAA", "synthetic data only");
    queue.stop();
  }
  CHECK(store.attempts == 5);
}

TEST_CASE("flush waits for the write that is still on its way to Redis") {
  using namespace std::chrono_literals;
  GatedStore store;
  FakeHistory history;
  PersistQueue queue(store, history);
  queue.push("AAAAAA", "synthetic state");
  {
    std::unique_lock<std::mutex> lock(store.mutex);
    REQUIRE(store.wake.wait_for(lock, 3s, [&store] { return store.started; }));
  }
  // Nothing is waiting any more, but Redis has not answered yet.
  CHECK_FALSE(queue.flush(20ms));
  {
    std::lock_guard<std::mutex> lock(store.mutex);
    store.released = true;
  }
  store.wake.notify_all();
  CHECK(queue.flush(3s));
  CHECK(store.saved == "synthetic state");
}

TEST_CASE("flush succeeds only after a failed write was retried") {
  using namespace std::chrono_literals;
  FlakyStore store;
  FakeHistory history;
  PersistQueue queue(store, history);
  queue.push("AAAAAA", "synthetic state");
  CHECK(queue.flush(3s));
  std::lock_guard<std::mutex> lock(store.mutex);
  CHECK(store.attempts == 2);
  CHECK(store.latest.at("AAAAAA") == "synthetic state");
}

TEST_CASE("flush fails while Redis is down, and for good once shutdown gave up") {
  using namespace std::chrono_literals;
  BrokenStore store;
  FakeHistory history;
  PersistQueue queue(store, history);
  queue.push("AAAAAA", "synthetic state");
  CHECK_FALSE(queue.flush(50ms));
  queue.stop();
  CHECK_FALSE(queue.flush(20ms));
}

TEST_CASE("flush with nothing to save returns at once") {
  using namespace std::chrono_literals;
  FakeStore store;
  FakeHistory history;
  PersistQueue queue(store, history);
  CHECK(queue.flush(0ms));
}

TEST_CASE("a room survives a registry restart through its snapshot") {
  SessionRegistry first(24, testPacks());
  const auto room = first.create("en");
  const std::string snapshot = first.snapshot(room.code);
  REQUIRE_FALSE(snapshot.empty());
  CHECK(first.snapshot("ZZZZZZ").empty());

  SessionRegistry second(24, testPacks());
  REQUIRE(second.restore(room.code, snapshot));
  CHECK(second.language(room.code) == "en");
  CHECK(second.authenticatedHost(room.code, room.hostToken));
  CHECK(second.find(room.code) != nullptr);
  // The same code twice, broken text and invalid codes are refused.
  CHECK_FALSE(second.restore(room.code, snapshot));
  CHECK_FALSE(second.restore("CCCCCC", "{}"));
  CHECK_FALSE(second.restore("lower!", snapshot));
}

TEST_CASE("reading or reconnecting to a room does not outlive its Redis snapshot") {
  using namespace std::chrono_literals;
  const auto start = SessionRegistry::Clock::now();
  SessionRegistry registry(1, testPacks());
  const auto room = registry.create("de", start);

  // Repeated HTTP and WebSocket lookups are not durable activity.
  REQUIRE(registry.find(room.code, start + 30min) != nullptr);
  REQUIRE(registry.find(room.code, start + 59min) != nullptr);
  CHECK(registry.language(room.code, start + 59min) == "de");
  CHECK_FALSE(registry.language(room.code, start + 61min));
  CHECK(registry.find(room.code, start + 61min) == nullptr);

  // An already expired room cannot be revived merely by serializing it.
  CHECK(registry.snapshot(room.code, start + 61min).empty());
  registry.expire(start + 61min);
  CHECK(registry.activeCount(start + 61min) == 0);
}

TEST_CASE("saving a changed room extends the in-memory lifetime alongside Redis") {
  using namespace std::chrono_literals;
  const auto start = SessionRegistry::Clock::now();
  SessionRegistry registry(1, testPacks());
  const auto room = registry.create("de", start);
  const auto changedAt = start + 50min;

  // Only a snapshot that will be queued for persistence extends the TTL.
  const std::string snapshot = registry.snapshot(room.code, changedAt);
  REQUIRE_FALSE(snapshot.empty());
  CHECK(registry.find(room.code, start + 100min) != nullptr);
  CHECK(registry.language(room.code, start + 109min) == "de");
  CHECK(registry.find(room.code, start + 111min) == nullptr);

  // A restored room gets the same fresh window as the atomic Redis GETEX.
  SessionRegistry restored(1, testPacks());
  REQUIRE(restored.restore(room.code, snapshot, start + 100min));
  CHECK(restored.find(room.code, start + 159min) != nullptr);
  CHECK(restored.find(room.code, start + 161min) == nullptr);
}

TEST_CASE("rooms saved before the Wall of Fame was opt-in keep their players in it") {
  const caw::RoomRecord record{"de",         "0123456789abcdef0123456789abcdef", {"test"},
                               R"({"a":1})", {{"00000000000000aa", 7}},          {},
                               false};
  auto saved = nlohmann::json::parse(caw::Messages::saveRoom(record));
  saved["identities"][0].erase("fame");
  const auto loaded = caw::Messages::loadRoom(saved.dump());
  REQUIRE(loaded);
  CHECK(loaded->identities[0].fame);
}

TEST_CASE("room records keep language, host token and state together") {
  const caw::RoomRecord record{"de",
                               "0123456789abcdef0123456789abcdef",
                               {"test"},
                               R"({"a":1})",
                               {{"00000000000000aa", 7}, {"00000000000000bb", 3, false}},
                               {{"Ada", "Ein ganzer Satz."}},
                               true};
  const auto loaded = caw::Messages::loadRoom(caw::Messages::saveRoom(record));
  REQUIRE(loaded);
  CHECK(loaded->language == "de");
  CHECK(loaded->hostToken == record.hostToken);
  CHECK(loaded->packs == record.packs);
  REQUIRE(loaded->identities.size() == 2);
  CHECK(loaded->identities[0].playerId == "00000000000000aa");
  CHECK(loaded->identities[0].word == 7);
  CHECK(loaded->identities[0].fame);
  CHECK_FALSE(loaded->identities[1].fame);  // did not choose the Wall of Fame
  REQUIRE(loaded->lines.size() == 1);
  CHECK(loaded->lines[0].sentence == "Ein ganzer Satz.");
  CHECK(loaded->locked);
  CHECK(nlohmann::json::parse(loaded->state) == nlohmann::json::parse(record.state));
  CHECK_FALSE(caw::Messages::loadRoom(R"({"schema":2})"));
  CHECK_FALSE(caw::Messages::loadRoom("[]"));
}

TEST_CASE("a room's own card pack survives Redis restore but stays isolated") {
  caw::PackLibrary packs;
  REQUIRE(packs.add(caw::syntheticPack()));
  SessionRegistry first(24, packs);
  const auto room = first.create("de");
  const auto other = first.create("de");
  auto cards = caw::Messages::readCustomCards(
      R"({"prompts":["Meine Testfrage ___."],"answers":["Meine Testantwort"]})");
  REQUIRE(cards);
  REQUIRE(first.updateCustomCards(room.code, *cards));
  REQUIRE(first.customCards(room.code));
  const std::string previousId = first.customCards(room.code)->id;
  REQUIRE(packs.find(previousId) != nullptr);

  auto strangerChoice = first.find(other.code)->packs();
  strangerChoice.push_back(previousId);
  CHECK_FALSE(first.find(other.code)->activatePacks(strangerChoice, caw::millisNow()));

  cards->answers = {"Neue Testantwort"};
  REQUIRE(first.updateCustomCards(room.code, *cards));
  CHECK(packs.find(previousId) == nullptr);
  REQUIRE(first.customCards(room.code));
  CHECK(first.customCards(room.code)->answers[0] == "Neue Testantwort");
  const std::string saved = first.snapshot(room.code);

  caw::PackLibrary restoredPacks;
  REQUIRE(restoredPacks.add(caw::syntheticPack()));
  SessionRegistry restored(24, restoredPacks);
  REQUIRE(restored.restore(room.code, saved));
  REQUIRE(restored.customCards(room.code));
  CHECK(restored.customCards(room.code)->answers[0] == "Neue Testantwort");
  CHECK(restored.find(room.code)->packs() == first.find(room.code)->packs());
  CHECK_FALSE(restored.customCards(other.code));

  // Removing the final cards removes their pack and keeps the base deck playable.
  auto cleared = caw::Messages::readCustomCards(R"({"prompts":[],"answers":[]})");
  REQUIRE(cleared);
  const std::string activeId = restored.customCards(room.code)->id;
  REQUIRE(restored.updateCustomCards(room.code, *cleared));
  CHECK_FALSE(restored.customCards(room.code));
  CHECK(restoredPacks.find(activeId) == nullptr);
  CHECK(restored.find(room.code)->packs() == std::vector<std::string>{"test"});
}

TEST_CASE("schema 4 room snapshots remain restorable without custom cards") {
  caw::RoomRecord room{"de", "0123456789abcdef0123456789abcdef", {"test"}, R"({"state":1})", {}, {},
                       false};
  auto legacy = nlohmann::json::parse(caw::Messages::saveRoom(room));
  legacy["schema"] = 4;
  legacy.erase("custom");
  legacy.erase("proposals");
  const auto decoded = caw::Messages::loadRoom(legacy.dump());
  REQUIRE(decoded);
  CHECK_FALSE(decoded->customPack);
}

TEST_CASE("pending proposals survive Redis restore and remain private") {
  caw::PackLibrary packs;
  REQUIRE(packs.add(caw::syntheticPack()));
  SessionRegistry first(24, packs);
  const auto room = first.create("de");
  const auto other = first.create("de");
  caw::Session* session = first.find(room.code);
  REQUIRE(session);
  caw::Command join;
  join.type = caw::Command::Type::Join;
  join.name = "Ada";
  session->handle(11, join, caw::millisNow());
  std::string ticket;
  for (const caw::Outgoing& outgoing : session->takeOutgoing()) {
    const auto frame = nlohmann::json::parse(outgoing.text);
    if (frame.at("type") == "welcome") ticket = frame.at("token").get<std::string>();
  }
  REQUIRE(ticket.size() == 32);
  const auto proposal =
      caw::Messages::readProposal(R"({"type":"prompt","text":"Private Testfrage ___?"})");
  REQUIRE(proposal);
  CHECK_FALSE(first.submitProposal(other.code, ticket, *proposal));
  CHECK_FALSE(first.submitProposal(room.code, room.hostToken, *proposal));
  REQUIRE(first.submitProposal(room.code, ticket, *proposal));
  REQUIRE(first.proposals(room.code).size() == 1);
  CHECK(first.proposals(other.code).empty());
  const std::string id = first.proposals(room.code).front().id;
  CHECK(first.proposals(room.code).front().author == "Ada");

  const std::string saved = first.snapshot(room.code);
  CHECK(saved.find("Private Testfrage") != std::string::npos);
  CHECK(nlohmann::json::parse(saved).at("schema") == 6);
  // Rooms without proposals keep schema 5, which the previous release restores after a rollback.
  const auto plain = nlohmann::json::parse(first.snapshot(other.code));
  CHECK(plain.at("schema") == 5);
  CHECK_FALSE(plain.contains("proposals"));
  REQUIRE(caw::Messages::loadRoom(plain.dump()));
  auto old = nlohmann::json::parse(saved);
  old["schema"] = 5;
  old.erase("proposals");
  const auto schema5 = caw::Messages::loadRoom(old.dump());
  REQUIRE(schema5);
  CHECK(schema5->proposals.empty());
  auto broken = nlohmann::json::parse(saved);
  broken["proposals"][0]["text"] = "___ ___ ___ ___";
  CHECK_FALSE(caw::Messages::loadRoom(broken.dump()));

  caw::PackLibrary restoredPacks;
  REQUIRE(restoredPacks.add(caw::syntheticPack()));
  SessionRegistry restored(24, restoredPacks);
  REQUIRE(restored.restore(room.code, saved));
  REQUIRE(restored.proposals(room.code).size() == 1);
  CHECK(restored.proposals(room.code).front().id == id);
  CHECK_FALSE(restored.find(room.code)->playerForTicket(ticket));
  REQUIRE(restored.reviewProposal(room.code, id, true));
  CHECK(restored.proposals(room.code).empty());
  REQUIRE(restored.customCards(room.code));
  CHECK(restored.customCards(room.code)->prompts.front().text == "Private Testfrage ___?");
  CHECK_FALSE(restored.reviewProposal(room.code, id, true));
  // An approved proposal is as private as an editor pack: never selected for another room.
  const caw::CardPack* approved = restored.customCards(room.code);
  CHECK_FALSE(approved->defaultSelected);
  CHECK(approved->license == "User supplied");
  CHECK(approved->rightsHolder == "Session host");
  const auto next = restored.create("de");
  const auto nextPacks = restored.find(next.code)->packs();
  CHECK(std::find(nextPacks.begin(), nextPacks.end(), approved->id) == nextPacks.end());
}

TEST_CASE("moderation rejects oversized queues, stale tickets and running games") {
  caw::PackLibrary packs;
  REQUIRE(packs.add(caw::syntheticPack()));
  SessionRegistry registry(24, packs);
  const auto room = registry.create("de");
  auto* session = registry.find(room.code);
  REQUIRE(session);
  caw::Command join;
  join.type = caw::Command::Type::Join;
  join.name = "Ada";
  session->handle(17, join, caw::millisNow());
  std::string ticket;
  for (const caw::Outgoing& outgoing : session->takeOutgoing()) {
    const auto frame = nlohmann::json::parse(outgoing.text);
    if (frame.at("type") == "welcome") ticket = frame.at("token").get<std::string>();
  }
  REQUIRE(ticket.size() == 32);
  const auto proposal = caw::Messages::readProposal(R"({"type":"answer","text":"Testantwort"})");
  REQUIRE(proposal);
  for (int i = 0; i < 3; ++i) CHECK(registry.submitProposal(room.code, ticket, *proposal));
  CHECK_FALSE(registry.submitProposal(room.code, ticket, *proposal));
  CHECK(registry.proposals(room.code).size() == 3);
  const std::string id = registry.proposals(room.code).front().id;
  REQUIRE(registry.reviewProposal(room.code, id, false));
  CHECK(registry.proposals(room.code).size() == 2);
  CHECK_FALSE(registry.reviewProposal(room.code, id, false));
  CHECK(registry.submitProposal(room.code, ticket, *proposal));
  CHECK(registry.proposals(room.code).size() == 3);
}
