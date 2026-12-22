// Whole matches through Session: frames, rights, revisions, tickets and privacy.
#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "TestPacks.h"
#include "net/Messages.h"
#include "session/Codes.h"
#include "session/RecentCards.h"
#include "session/Session.h"

using caw::Command;
using caw::ConnectionId;
using caw::Outgoing;
using caw::Session;
using nlohmann::json;

namespace {
const std::string kHostToken = "0123456789abcdef0123456789abcdef";

// Collects every frame per connection, the way the WebSocket transport would deliver them.
struct Table {
  Session session{kHostToken, testPacks(), kTestPacks, 42, 1000};
  Table() = default;
  Table(caw::PackLibrary& library, const std::vector<std::string>& selected,
        const std::string& prefix)
      : session(kHostToken, library, selected, 42, 1000, prefix) {}

  std::map<ConnectionId, std::vector<json>> inbox;
  std::map<ConnectionId, bool> closed;
  std::map<ConnectionId, std::string> tickets;
  std::uint32_t now = 1000;

  void deliver() {
    for (const Outgoing& frame : session.takeOutgoing()) {
      inbox[frame.connection].push_back(json::parse(frame.text));
      if (frame.close) closed[frame.connection] = true;
      const json& last = inbox[frame.connection].back();
      if (last.at("type") == "welcome") tickets[frame.connection] = last.at("token");
    }
  }
  void send(ConnectionId connection, const Command& command) {
    session.handle(connection, command, now);
    deliver();
  }
  const json& last(ConnectionId connection) { return inbox[connection].back(); }
  json lastState(ConnectionId connection) {
    for (auto frame = inbox[connection].rbegin(); frame != inbox[connection].rend(); ++frame)
      if (frame->at("type") == "state") return *frame;
    return json();
  }
  void join(ConnectionId connection, const std::string& name, const std::string& player = "") {
    Command command;
    command.type = Command::Type::Join;
    command.name = name;
    command.player = player;
    send(connection, command);
  }
  void host(ConnectionId connection, Command::Type type, std::uint8_t index = 0) {
    Command command;
    command.type = type;
    command.index = index;
    send(connection, command);
  }
  void claimHost(ConnectionId connection, const std::string& token = kHostToken) {
    Command command;
    command.type = Command::Type::Host;
    command.token = token;
    send(connection, command);
  }
  // Submits the first `pick` hand cards with the revision this connection last saw.
  void submit(ConnectionId connection) {
    const json state = lastState(connection);
    Command command;
    command.type = Command::Type::Submit;
    command.token = tickets[connection];
    command.revision = state.at("me").at("revision");
    for (std::uint8_t slot = 0; slot < state.at("pick").get<int>(); ++slot)
      command.slots.push_back(slot);
    send(connection, command);
  }
  void judge(ConnectionId connection, std::uint8_t index) {
    Command command;
    command.type = Command::Type::Judge;
    command.token = tickets[connection];
    command.revision = lastState(connection).at("me").at("revision");
    command.index = index;
    send(connection, command);
  }
  void playerCommand(ConnectionId connection, Command::Type type) {
    Command command;
    command.type = type;
    command.token = tickets[connection];
    send(connection, command);
  }
  // Three players on connections 1-3 and a host-only connection 9, match started.
  void startThree() {
    join(1, "Ada");
    join(2, "Bert");
    join(3, "Cyra");
    claimHost(9);
    host(9, Command::Type::Start);
  }
  ConnectionId juror() {
    for (ConnectionId c : {1u, 2u, 3u})
      if (lastState(c).at("me").at("isJuror") == true) return c;
    return 0;
  }
};
}  // namespace

TEST_CASE("joining gives a ticket, a seat and a hand only to the joining connection") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  CHECK(table.inbox[1].front().at("type") == "welcome");
  CHECK(table.tickets[1].size() == 32);
  CHECK(table.tickets[1] != table.tickets[2]);
  for (ConnectionId c : {1u, 2u})
    for (const json& frame : table.inbox[c]) {
      if (frame.at("type") != "state") continue;
      // A connection only ever sees its own seat in "me".
      CHECK(frame.at("me").at("seat") == table.inbox[c].front().at("seat"));
    }
  CHECK(table.lastState(1).at("players").size() == 2);
}

TEST_CASE("host commands need the host token") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.join(3, "Cyra");
  table.host(1, Command::Type::Start);
  CHECK(table.last(1).at("code") == "not_host");
  table.claimHost(9, "ffffffffffffffffffffffffffffffff");
  CHECK(table.last(9).at("code") == "not_host");
  table.claimHost(9);
  // The notice, then the table right away, before anything changes.
  REQUIRE(table.inbox[9].size() >= 2);
  CHECK(table.inbox[9][table.inbox[9].size() - 2].at("type") == "host");
  CHECK(table.last(9).at("type") == "state");
  CHECK(table.last(9).at("players").size() == 3);
  table.host(9, Command::Type::Start);
  CHECK(table.lastState(1).at("phase") == "playing");
  CHECK(table.lastState(9).at("me").at("isHost") == true);
  CHECK(table.lastState(9).at("me").contains("hand") == false);
}

TEST_CASE("only authenticated playing hosts are crowned in public seats") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.claimHost(9);
  // An organizer without a player seat cannot appear as a player.
  for (const json& player : table.lastState(1).at("players"))
    CHECK_FALSE(player.at("isHost").get<bool>());

  table.claimHost(1);
  const json players = table.lastState(2).at("players");
  CHECK(players.at(0).at("name") == "Ada");
  CHECK(players.at(0).at("isHost") == true);
  CHECK(players.at(1).at("isHost") == false);
  CHECK(table.lastState(2).dump().find(kHostToken) == std::string::npos);

  table.session.addScreen(50, table.now);
  table.deliver();
  CHECK(table.last(50).at("players").at(0).at("isHost") == true);
  CHECK_FALSE(table.last(50).contains("me"));

  table.session.connectionClosed(1, table.now);
  table.deliver();
  CHECK(table.lastState(2).at("players").at(0).at("isHost") == false);
  CHECK(table.last(50).at("players").at(0).at("isHost") == false);

  Command resume;
  resume.type = Command::Type::Resume;
  resume.token = table.tickets[1];
  table.send(4, resume);
  table.claimHost(4);
  CHECK(table.lastState(2).at("players").at(0).at("isHost") == true);
}

TEST_CASE("a full round: answers, anonymous judging, reveal with author and points") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.join(3, "Cyra");
  table.claimHost(9);
  // With a different hand size the shuffle can put Rando first. This test
  // checks the human winner, so disable Rando rather than depend on RNG order.
  Command noRando;
  noRando.type = Command::Type::Settings;
  noRando.settings.rando = false;
  table.send(9, noRando);
  table.host(9, Command::Type::Start);
  const ConnectionId juror = table.juror();
  REQUIRE(juror != 0);
  for (ConnectionId c : {1u, 2u, 3u})
    if (c != juror) table.submit(c);
  json state = table.lastState(juror);
  REQUIRE(state.at("phase") == "judging");
  REQUIRE(state.at("plays").size() == 2);  // only the two human answers
  for (const json& play : state.at("plays")) CHECK(play.contains("author") == false);
  table.judge(juror, 0);
  state = table.lastState(1);
  CHECK(state.at("phase") == "reveal");
  CHECK(state.at("winner") != "");
  CHECK(state.at("plays").at(state.at("selected").get<int>()).at("author") == state.at("winner"));
  int points = 0;
  for (const json& player : state.at("players")) points += player.at("points").get<int>();
  CHECK(points == 1);
}

TEST_CASE("jokers: gold in the own hand and at the reveal, hidden while judging, two points") {
  caw::PackLibrary library;
  caw::CardPack jokers = caw::syntheticPack();
  for (const std::string& answer : jokers.answers) jokers.jokers.insert(answer);
  REQUIRE(library.add(std::move(jokers)));
  Table table(library, {"test"}, "");
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.join(3, "Cyra");
  table.claimHost(9);
  Command noRando;
  noRando.type = Command::Type::Settings;
  noRando.settings.rando = false;
  table.send(9, noRando);
  table.host(9, Command::Type::Start);
  const ConnectionId juror = table.juror();
  REQUIRE(juror != 0);
  const json hand = table.lastState(1).at("me");
  REQUIRE(hand.at("jokers").size() == hand.at("hand").size());
  for (const json& flag : hand.at("jokers")) CHECK(flag == true);
  for (ConnectionId c : {1u, 2u, 3u})
    if (c != juror) table.submit(c);
  json state = table.lastState(juror);
  REQUIRE(state.at("phase") == "judging");
  for (const json& play : state.at("plays")) CHECK(play.contains("jokers") == false);
  CHECK(state.contains("jokerBonus") == false);
  table.judge(juror, 0);
  state = table.lastState(1);
  REQUIRE(state.at("phase") == "reveal");
  const json& winning = state.at("plays").at(state.at("selected").get<int>());
  for (const json& flag : winning.at("jokers")) CHECK(flag == true);
  CHECK(state.at("jokerBonus") == cardparty::kJokerBonus);
  int points = 0;
  for (const json& player : state.at("players")) points += player.at("points").get<int>();
  CHECK(points == 1 + cardparty::kJokerBonus);
}

TEST_CASE("without a joker list every card is plain") {
  Table table;
  table.startThree();
  for (const json& flag : table.lastState(1).at("me").at("jokers")) CHECK(flag == false);
}

TEST_CASE("a big screen follows the table without ever seeing a hand") {
  Table table;
  table.session.addScreen(50, table.now);
  table.deliver();
  REQUIRE(table.inbox[50].size() == 1);
  CHECK(table.inbox[50].back().at("type") == "screen");
  CHECK(table.inbox[50].back().at("phase") == "lobby");

  table.startThree();
  const ConnectionId juror = table.juror();
  for (ConnectionId c : {1u, 2u, 3u})
    if (c != juror) table.submit(c);
  const json screen = table.inbox[50].back();
  CHECK(screen.at("phase") == "judging");
  CHECK(screen.at("plays").size() == 3);
  // Every screen frame is public: no "me", no hand, no tickets.
  for (const json& frame : table.inbox[50]) {
    CHECK(frame.at("type") == "screen");
    CHECK(frame.contains("me") == false);
    // The public hand-size setting is fine; private cards live only in "me".
    CHECK_FALSE(frame.contains("me"));
  }

  table.session.connectionClosed(50, table.now);
  const std::size_t before = table.inbox[50].size();
  table.judge(juror, 0);
  CHECK(table.inbox[50].size() == before);  // a closed screen gets nothing more
}

TEST_CASE("a stale revision is rejected and the sender gets the current state again") {
  Table table;
  table.startThree();
  ConnectionId answerer = table.juror() == 1 ? 2 : 1;
  table.submit(answerer);
  const std::size_t frames = table.inbox[answerer].size();
  table.submit(answerer);  // same revision again: a duplicate delivery
  REQUIRE(table.inbox[answerer].size() == frames + 2);
  CHECK(table.inbox[answerer][frames].at("code") == "rejected");
  CHECK(table.inbox[answerer][frames + 1].at("type") == "state");
}

TEST_CASE("resume moves the seat to the new socket and closes the old one") {
  Table table;
  table.join(1, "Ada");
  const std::string oldTicket = table.tickets[1];
  Command resume;
  resume.type = Command::Type::Resume;
  resume.token = oldTicket;
  table.send(5, resume);
  CHECK(table.inbox[5].front().at("type") == "welcome");
  CHECK(table.tickets[5] != oldTicket);
  CHECK(table.last(1).at("type") == "replaced");
  CHECK(table.closed[1]);
  // The old ticket is spent.
  table.send(6, resume);
  CHECK(table.last(6).at("type") == "expired");
}

TEST_CASE("joining a running game is refused with a reason") {
  Table table;
  table.startThree();
  table.join(4, "Dora");
  CHECK(table.last(4).at("code") == "game_running");
}

TEST_CASE("kick tells the phone, closes its socket and frees the seat") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.claimHost(9);
  const std::uint8_t seat = table.inbox[2].front().at("seat");
  table.host(9, Command::Type::Kick, seat);
  CHECK(table.last(2).at("type") == "kicked");
  CHECK(table.closed[2]);
  CHECK(table.lastState(1).at("players").size() == 1);
}

TEST_CASE("only the pauser or the host lifts a pause") {
  Table table;
  table.startThree();
  table.playerCommand(1, Command::Type::Pause);
  CHECK(table.lastState(2).at("pausedBy") == "Ada");
  table.playerCommand(2, Command::Type::Unpause);
  CHECK(table.last(2).at("type") == "state");  // the resync after the rejection
  CHECK(table.lastState(2).at("pausedBy") == "Ada");
  table.host(9, Command::Type::HostUnpause);
  CHECK(table.lastState(2).at("pausedBy") == "");
}

TEST_CASE("a closed socket marks the seat offline without freeing it") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.session.connectionClosed(2, table.now);
  table.deliver();
  const json players = table.lastState(1).at("players");
  REQUIRE(players.size() == 2);
  CHECK(players.at(1).at("connected") == false);
}

TEST_CASE("a saved match comes back after a restart and goes on with the same tickets") {
  Table before;
  before.startThree();
  const ConnectionId juror = before.juror();
  ConnectionId answerer = juror == 1 ? 2 : 1;
  before.submit(answerer);
  const std::string saved = before.session.saveState(before.now);

  // A new process: same cards, fresh session, nobody connected yet.
  Table after;
  REQUIRE(after.session.loadState(saved, after.now));
  CHECK(after.session.takeChanged());
  after.deliver();
  CHECK(after.inbox.empty());

  // Phones reconnect on new sockets with the tickets they kept.
  for (ConnectionId c : {1u, 2u, 3u}) {
    Command resume;
    resume.type = Command::Type::Resume;
    resume.token = before.tickets[c];
    after.send(c + 20, resume);
    REQUIRE(after.inbox[c + 20].front().at("type") == "welcome");
  }
  json state = after.lastState(answerer + 20);
  CHECK(state.at("phase") == "playing");
  CHECK(state.at("me").at("submitted") == true);
  CHECK(state.at("submitted") == 1);
  for (const json& player : state.at("players")) CHECK(player.at("connected") == true);

  // The host claims the room again; the match continues to the reveal.
  after.claimHost(29);
  for (ConnectionId c : {1u, 2u, 3u})
    if (c != juror && c != answerer) after.submit(c + 20);
  after.judge(juror + 20, 0);
  CHECK(after.lastState(21).at("phase") == "reveal");
}

TEST_CASE("a snapshot that does not fit is refused and changes nothing") {
  Table table;
  table.join(1, "Ada");
  CHECK_FALSE(table.session.loadState("{}", table.now));
  CHECK_FALSE(table.session.loadState("not json", table.now));
  table.deliver();
  CHECK(table.session.seatedCount() == 1);
}

namespace {
Command settings(std::uint8_t rounds, std::uint8_t answerSecs) {
  Command command;
  command.type = Command::Type::Settings;
  command.settings.rounds = rounds;
  command.settings.answerSecs = answerSecs;
  command.settings.extensionSecs = 0;
  return command;
}
}  // namespace

TEST_CASE("new sessions deal seven cards and the host can change the hand only in the lobby") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.join(3, "Cyra");
  table.claimHost(9);
  CHECK(table.lastState(1).at("settings").at("hand") == 7);

  Command change = settings(10, 0);
  change.settings.hand = 5;
  table.send(9, change);
  CHECK(table.lastState(1).at("settings").at("hand") == 5);

  table.host(9, Command::Type::Start);
  CHECK(table.lastState(1).at("me").at("hand").size() == 5);
  const std::string before = table.session.saveState(table.now);
  change.settings.hand = 8;
  table.send(9, change);
  CHECK(table.last(9).at("code") == "rejected");
  CHECK(table.session.saveState(table.now) == before);
  CHECK(table.lastState(1).at("settings").at("hand") == 5);

  // The host may still change clocks during the match.
  change.settings.hand = 5;
  change.settings.answerSecs = 30;
  table.send(9, change);
  CHECK(table.lastState(1).at("settings").at("answerSecs") == 30);
}

TEST_CASE("new sessions start with the configured default seven-card hand") {
  Table table;
  table.startThree();
  const json state = table.lastState(1);
  CHECK(state.at("settings").at("hand") == 7);
  CHECK(state.at("me").at("hand").size() == 7);
}

TEST_CASE("the host sets rounds in the lobby and clocks at any time") {
  Table table;
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.join(3, "Cyra");
  table.claimHost(9);
  table.send(9, settings(5, 0));
  CHECK(table.lastState(1).at("settings").at("rounds") == 5);

  table.host(9, Command::Type::Start);
  // A running match keeps its number of rounds, but takes a new answer clock.
  table.send(9, settings(8, 30));
  CHECK(table.last(9).at("code") == "rejected");
  table.send(9, settings(5, 30));
  CHECK(table.lastState(1).at("settings").at("answerSecs") == 30);

  // The clock starts with the next round and closes it when it runs out.
  table.host(9, Command::Type::Abort);
  table.host(9, Command::Type::Next);
  json state = table.lastState(1);
  REQUIRE(state.at("phase") == "playing");
  CHECK(state.at("clock") == "answers");
  CHECK(state.at("left") == 30000);
  table.session.tick(table.now + 31000);
  table.deliver();
  CHECK(table.lastState(1).at("phase") != "playing");
}

TEST_CASE("the host switches packs in the lobby only") {
  caw::PackLibrary& packs = testPacks();
  if (packs.find("tiny") == nullptr) {
    caw::CardPack tiny{"tiny", "Klein", "de", "CC0", "Test", "https://example.org", {}, {}};
    tiny.prompts.push_back({"Kleine Frage ___.", 1, 0});
    for (int i = 0; i < 100; ++i) tiny.answers.push_back("Klein " + std::to_string(i));
    packs.add(tiny);
  }
  Table table;
  table.claimHost(9);
  CHECK(table.lastState(9).at("packs").at(0).at("id") == "test");
  Command command;
  command.type = Command::Type::Packs;
  command.packs = {"tiny"};
  table.send(9, command);
  json state = table.lastState(9);
  REQUIRE(state.at("packs").size() == 1);
  CHECK(state.at("packs").at(0).at("id") == "tiny");
  CHECK(state.at("packs").at(0).at("license") == "CC0");
  CHECK(table.session.packs() == std::vector<std::string>{"tiny"});

  command.packs = {"missing"};
  table.send(9, command);
  CHECK(table.last(9).at("code") == "rejected");

  table.startThree();
  CHECK(table.lastState(1).at("prompt") == "Kleine Frage ___.");
  command.packs = {"test"};
  table.send(9, command);
  CHECK(table.last(9).at("code") == "rejected");  // the match runs: cards stay
  CHECK(table.session.packs() == std::vector<std::string>{"tiny"});
}

TEST_CASE("the AWS mode shows in the state and credits mixed packs by their source") {
  caw::PackLibrary& packs = testPacks();
  if (packs.find("aws-test") == nullptr) {
    caw::CardPack aws{"aws-test", "Cloud", "de", "CC BY 4.0", "Cloud-Test", "https://example.org",
                      {},         {}};
    aws.awsMode = true;
    for (int i = 0; i < 12; ++i)
      aws.prompts.push_back({"Cloud " + std::to_string(i) + ": ___.", 1, 0});
    for (int i = 0; i < 100; ++i) aws.answers.push_back("Cloud " + std::to_string(i));
    packs.add(aws);
  }
  Table table;
  table.claimHost(9);
  CHECK_FALSE(table.lastState(9).at("awsMode"));
  Command command;
  command.type = Command::Type::Packs;
  command.packs = {"aws-test", "mix-test"};
  table.send(9, command);
  json state = table.lastState(9);
  CHECK(state.at("awsMode"));
  REQUIRE(state.at("packs").size() == 2);
  CHECK(state.at("packs").at(0).at("id") == "aws-test");
  CHECK(state.at("packs").at(1).at("id") == "mix-test");
  CHECK(state.at("packs").at(1).at("title") == "Testkarten");  // credit goes to the source
  CHECK(table.session.packs() == std::vector<std::string>{"aws-test", "mix-test"});

  table.startThree();
  CHECK(table.lastState(1).at("awsMode"));  // the sign stays up during the match
}

TEST_CASE("every seat gets a word nobody else at the table has") {
  Table table;
  // The same device id twice (two tabs of one phone) must not share an identity.
  table.join(1, "Ada", "00000000000000aa");
  table.join(2, "Ada", "00000000000000aa");
  table.join(3, "Bert");
  const json players = table.lastState(1).at("players");
  REQUIRE(players.size() == 3);
  std::set<std::string> words;
  for (const json& player : players) {
    CHECK(player.at("word") != "");
    words.insert(player.at("word").get<std::string>());
    CHECK(player.contains("player") == false);  // ids never leave the server
  }
  CHECK(words.size() == 3);
  const auto identities = table.session.identities();
  CHECK(identities[0].playerId == "00000000000000aa");
  CHECK(identities[1].playerId != "00000000000000aa");
  CHECK(identities[2].playerId.size() == 16);  // a player without an id gets one
}

TEST_CASE("rounds and matches become history, with the winning sentences of the match") {
  Table table;
  table.join(1, "Ada", "00000000000000aa");
  table.join(2, "Bert", "00000000000000bb");
  table.join(3, "Cyra", "00000000000000cc");
  table.claimHost(9);
  Command rounds;
  rounds.type = Command::Type::Settings;
  rounds.settings.rounds = 3;
  rounds.settings.rando = false;
  table.send(9, rounds);
  table.host(9, Command::Type::Start);
  for (int round = 0; round < 3; ++round) {
    const ConnectionId juror = table.juror();
    for (ConnectionId c : {1u, 2u, 3u})
      if (c != juror) table.submit(c);
    table.judge(juror, 0);
    table.host(9, Command::Type::Next);
  }
  const json final = table.lastState(1);
  REQUIRE(final.at("phase") == "finished");
  REQUIRE(final.at("lines").size() == 3);
  CHECK(final.at("lines").at(0).at("sentence").get<std::string>().find("Testfrage") == 0);

  const auto events = table.session.takeHistory();
  int roundsWon = 0, matches = 0, winners = 0, started = 0, finished = 0;
  for (const auto& event : events) {
    if (event.kind == caw::HistoryEvent::Kind::RoundWon) {
      ++roundsWon;
      CHECK(event.sentence.find("___") == std::string::npos);  // the blanks are filled
    } else if (event.kind == caw::HistoryEvent::Kind::MatchPlayed) {
      ++matches;
      if (event.wonMatch) ++winners;
    } else {
      // The usage count is anonymous: no id, no name, only how many played.
      CHECK(event.playerId.empty());
      CHECK(event.name.empty());
      if (event.kind == caw::HistoryEvent::Kind::MatchStarted) {
        ++started;
        CHECK(event.players == 3);
      }
      if (event.kind == caw::HistoryEvent::Kind::MatchFinished) ++finished;
    }
  }
  CHECK(roundsWon == 3);
  CHECK(matches == 3);
  CHECK(winners >= 1);
  CHECK(started == 1);
  CHECK(finished == 1);
  CHECK(table.session.takeHistory().empty());  // counted once

  // A rematch starts a new list of sentences and counts as a match of its own.
  table.host(9, Command::Type::Rematch);
  table.host(9, Command::Type::Start);
  CHECK(table.lastState(1).at("lines").empty());
  const auto rematch = table.session.takeHistory();
  REQUIRE(rematch.size() == 1);
  CHECK(rematch[0].kind == caw::HistoryEvent::Kind::MatchStarted);
}

TEST_CASE("only players who chose the Wall of Fame become history, and can leave it") {
  Table table;
  table.join(1, "Ada", "00000000000000aa");  // chose the Wall of Fame: sends its id
  table.join(2, "Bert");                     // did not: no id
  table.join(3, "Cyra", "00000000000000cc");
  const auto identities = table.session.identities();
  CHECK(identities[0].fame);
  CHECK_FALSE(identities[1].fame);
  CHECK(identities[2].fame);
  CHECK(table.session.forgetFame("00000000000000cc"));
  CHECK_FALSE(table.session.forgetFame("00000000000000cc"));  // once is enough
  CHECK_FALSE(table.session.forgetFame("00000000000000dd"));  // not at this table
  table.claimHost(9);
  Command rounds;
  rounds.type = Command::Type::Settings;
  rounds.settings.rounds = 3;
  rounds.settings.rando = false;
  table.send(9, rounds);
  table.host(9, Command::Type::Start);
  for (int round = 0; round < 3; ++round) {
    const ConnectionId juror = table.juror();
    for (ConnectionId c : {1u, 2u, 3u})
      if (c != juror) table.submit(c);
    table.judge(juror, 0);
    table.host(9, Command::Type::Next);
  }
  REQUIRE(table.lastState(1).at("phase") == "finished");
  int matches = 0;
  for (const auto& event : table.session.takeHistory()) {
    CHECK((event.name.empty() || event.name == "Ada"));
    if (event.kind == caw::HistoryEvent::Kind::MatchPlayed) ++matches;
  }
  CHECK(matches == 1);
}

TEST_CASE("private custom decks remain in the room but not public winning history") {
  caw::PackLibrary library;
  REQUIRE(library.add(caw::syntheticPack()));
  auto own = caw::Messages::readCustomCards(
      R"({"prompts":["Meine private Frage ___."],"answers":["Meine Antwort"]})");
  REQUIRE(own);
  own->id = "custom-abc234-xyz2";
  REQUIRE(library.add(*own));

  Table table(library, {"test", own->id}, "custom-abc234-");
  table.startThree();
  const ConnectionId judge = table.juror();
  REQUIRE(judge != 0);
  for (ConnectionId player : {1u, 2u, 3u})
    if (player != judge) table.submit(player);
  table.judge(judge, 0);
  const json reveal = table.lastState(1);
  CHECK(reveal.at("phase") == "reveal");
  CHECK(table.session.matchLines().size() == 1);
  // No private winning sentences in global fame, only the anonymous count of the start.
  const auto events = table.session.takeHistory();
  REQUIRE(events.size() == 1);
  CHECK(events[0].kind == caw::HistoryEvent::Kind::MatchStarted);
  CHECK(events[0].sentence.empty());
}

TEST_CASE("a locked lobby turns new players away, seated ones keep playing") {
  Table table;
  table.join(1, "Ada");
  table.claimHost(9);
  table.host(9, Command::Type::Lock);
  CHECK(table.lastState(1).at("locked") == true);
  table.join(2, "Bert");
  CHECK(table.last(2).at("code") == "locked");
  table.host(9, Command::Type::Lock);
  CHECK(table.last(9).at("code") == "rejected");  // already locked
  table.host(9, Command::Type::Unlock);
  table.join(2, "Bert");
  CHECK(table.last(2).at("type") != "error");
  CHECK(table.lastState(1).at("players").size() == 2);
}

TEST_CASE("settings from a player are refused") {
  Table table;
  table.join(1, "Ada");
  table.send(1, settings(5, 0));
  CHECK(table.last(1).at("code") == "not_host");
}

TEST_CASE("deployment gate treats an unfinished match as active even after disconnect") {
  Table table;
  CHECK_FALSE(table.session.inProgress());
  table.startThree();
  CHECK(table.session.inProgress());
  table.session.connectionClosed(1, table.now);
  CHECK(table.session.inProgress());
  table.host(9, Command::Type::End);
  CHECK_FALSE(table.session.inProgress());
}

namespace {
std::set<std::string> seenAtStart(Table& table) {
  std::set<std::string> seen{table.lastState(9).at("prompt").get<std::string>()};
  for (ConnectionId c : {1u, 2u, 3u}) {
    const json state = table.lastState(c);
    for (const json& card : state.at("me").at("hand")) seen.insert(card.get<std::string>());
  }
  return seen;
}

// The host's browser sends what it saw, newest first, in chunks below the message limit.
void sendRecent(Table& table, const std::vector<std::string>& texts) {
  Command command;
  command.type = Command::Type::Recent;
  for (const std::string& text : texts) {
    command.cards.push_back(caw::RecentCards::hash(text.c_str()));
    if (command.cards.size() == caw::RecentCards::kMaxPerMessage) {
      table.send(9, command);
      command.cards.clear();
    }
  }
  if (!command.cards.empty()) table.send(9, command);
}

void seatThree(Table& table) {
  table.join(1, "Ada");
  table.join(2, "Bert");
  table.join(3, "Cyra");
  table.claimHost(9);
}
}  // namespace

TEST_CASE("card hashes match web/play/recent.js") {
  CHECK(caw::RecentCards::hash("") == 2166136261u);
  CHECK(caw::RecentCards::hash("Testantwort 1") == 2010993093u);
  CHECK(caw::RecentCards::hash("Ein YAML-Arschgeweih") == 313995949u);
  CHECK(caw::RecentCards::hash("Wärme für ___.") == 3896801399u);
}

TEST_CASE("cards the host saw in an earlier room are not dealt again at the start") {
  Table earlier;
  earlier.startThree();
  const std::set<std::string> seen = seenAtStart(earlier);
  REQUIRE(seen.size() == 1 + 3 * 7);

  // Same seed without the list: the very same prompt and hands, so the check below means something.
  Table control;
  control.startThree();
  CHECK(seenAtStart(control) == seen);

  Table next;
  seatThree(next);
  const std::size_t frames = next.inbox[1].size() + next.inbox[9].size();
  sendRecent(next, std::vector<std::string>(seen.begin(), seen.end()));
  CHECK(next.inbox[1].size() + next.inbox[9].size() == frames);  // the list itself sends nothing
  next.host(9, Command::Type::Start);
  REQUIRE(next.lastState(9).at("phase") == "playing");
  for (const std::string& card : seenAtStart(next)) CHECK(seen.count(card) == 0);
}

TEST_CASE("at most half of each pile is held back, and only in the lobby") {
  const cardparty::Deck& deck = *testPacks().deck(kTestPacks);
  std::vector<std::string> prompts;
  for (std::uint16_t i = 0; i < deck.promptsCount; ++i) prompts.push_back(deck.prompts[i].text);

  Table table;
  seatThree(table);
  sendRecent(table, prompts);  // every prompt: only the newest half stays back
  table.host(9, Command::Type::Start);
  REQUIRE(table.lastState(9).at("phase") == "playing");
  const std::string prompt = table.lastState(9).at("prompt");
  const auto at = std::find(prompts.begin(), prompts.end(), prompt) - prompts.begin();
  CHECK(at >= deck.promptsCount / 2);

  Command late;
  late.type = Command::Type::Recent;
  late.cards = {1, 2, 3};
  table.send(9, late);
  CHECK(table.last(9).at("code") == "rejected");
}

TEST_CASE("twelve players join, the thirteenth is turned away as full") {
  Table table;
  for (ConnectionId c = 1; c <= cardparty::kPlayers; ++c)
    table.join(c, "Player " + std::to_string(c));
  CHECK(table.session.seatedCount() == 12);
  table.join(13, "Late");
  CHECK(table.last(13).at("type") == "error");
  CHECK(table.last(13).at("code") == "session_full");
  CHECK(table.lastState(12).at("players").size() == 12);
}

TEST_CASE("a match of twelve deals, judges and saves seats beyond the eighth") {
  Table table;
  for (ConnectionId c = 1; c <= 12; ++c) table.join(c, "Player " + std::to_string(c));
  table.claimHost(20);
  table.host(20, Command::Type::Start);
  ConnectionId juror = 0;
  for (ConnectionId c = 1; c <= 12; ++c)
    if (table.lastState(c).at("me").at("isJuror") == true) juror = c;
  REQUIRE(juror == 1);  // seat 0 judges first, as with eight seats
  for (ConnectionId c = 2; c <= 12; ++c) table.submit(c);
  const json judging = table.lastState(juror);
  CHECK(judging.at("phase") == "judging");
  CHECK(judging.at("plays").size() == 12);  // eleven answers plus Rando: the pile needs 12 slots

  // Twelve seats need longer arrays; they survive a restart.
  const std::string saved = table.session.saveState(table.now);
  CHECK(json::parse(saved).at("game").at("players").size() == 12);
  Table after;
  REQUIRE(after.session.loadState(saved, after.now));
  CHECK(after.session.seatedCount() == 12);
  const json again = json::parse(after.session.saveState(after.now));
  CHECK(again.at("game").at("pile").size() == 12);
  CHECK(again.at("seats").size() == 12);
  CHECK(again.at("table").at("offline").size() == 12);
}

namespace {
std::string legacySnapshot() {
  std::ifstream file(CAW_FIXTURES_DIR "/legacy-8-seats-snapshot.json");
  return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}
// The resume token of a seat is its ticket secret in hex.
std::string savedTicket(const json& snapshot, unsigned seat) {
  std::vector<unsigned char> secret;
  for (const json& byte : snapshot.at("seats")[seat].at("secret"))
    secret.push_back(byte.get<unsigned char>());
  return caw::Codes::toHex(secret.data(), secret.size());
}
}  // namespace

TEST_CASE("a snapshot written by the eight-seat server loads and the round goes on") {
  // Written by the server before the 12-seat table: 8 players, seat 0 judges,
  // seats 1 and 2 (connections 2 and 3) and Rando have answered.
  const std::string legacy = legacySnapshot();
  REQUIRE(!legacy.empty());
  const json snapshot = json::parse(legacy);
  REQUIRE(snapshot.at("game").at("players").size() == 8);

  Table after;
  REQUIRE(after.session.loadState(legacy, after.now));
  CHECK(after.session.seatedCount() == 8);
  // Saved again it keeps the eight-seat format, so a rollback still loads it.
  const json again = json::parse(after.session.saveState(after.now));
  CHECK(again.at("game").at("players").size() == 8);
  CHECK(again.at("game").at("pile").size() == 8);
  CHECK(again.at("seats").size() == 8);
  CHECK(again.at("table").at("offline").size() == 8);

  for (unsigned seat = 0; seat < 8; ++seat) {
    Command resume;
    resume.type = Command::Type::Resume;
    resume.token = savedTicket(snapshot, seat);
    after.send(seat + 21, resume);
    REQUIRE(after.inbox[seat + 21].front().at("type") == "welcome");
  }
  CHECK(after.lastState(21).at("me").at("isJuror") == true);
  CHECK(after.lastState(22).at("me").at("submitted") == true);
  for (ConnectionId c = 24; c <= 28; ++c) after.submit(c);
  const json judging = after.lastState(21);
  REQUIRE(judging.at("phase") == "judging");
  CHECK(judging.at("plays").size() == 8);  // seven answers plus Rando
  after.judge(21, 0);
  CHECK(after.lastState(22).at("phase") == "reveal");
}

namespace {
// A host deck of 30 answers and one prompt without Draw 2.
caw::CardPack thirtyAnswers() {
  json cards = {{"prompts", {"Testfrage 1 ___."}}, {"answers", json::array()}};
  for (int i = 1; i <= 30; ++i) cards["answers"].push_back("Testantwort " + std::to_string(i));
  auto pack = caw::Messages::readCustomCards(cards.dump());
  REQUIRE(pack);
  pack->id = "custom-abc234-xyz3";
  return *pack;
}
}  // namespace

TEST_CASE("the deck must cover the seated players, not a full table") {
  caw::PackLibrary library;
  REQUIRE(library.add(thirtyAnswers()));
  // Three players at hand 7 need 3 * 7 + Rando's 3 = 24 of the 30 answers.
  Table three(library, {"custom-abc234-xyz3"}, "custom-abc234-");
  three.startThree();
  CHECK(three.lastState(1).at("phase") == "playing");

  // Five need 5 * 7 + 3 = 38: the host learns why the start fails.
  Table five(library, {"custom-abc234-xyz3"}, "custom-abc234-");
  for (ConnectionId c = 1; c <= 5; ++c) five.join(c, "Player " + std::to_string(c));
  five.claimHost(9);
  five.host(9, Command::Type::Start);
  CHECK(five.last(9).at("code") == "deck_too_small");
  CHECK(five.lastState(1).at("phase") == "lobby");
}
