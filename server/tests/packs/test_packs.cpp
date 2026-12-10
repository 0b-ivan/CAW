// Pack files, the manifest and the decks built from chosen packs. Synthetic cards only.
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <set>

#include "net/Messages.h"
#include "packs/CsvPack.h"
#include "packs/JokerList.h"
#include "packs/PackLibrary.h"

using caw::CardPack;
using caw::CsvPack;
using caw::PackLibrary;

namespace {
CardPack pack(const std::string& id, const std::string& language, const std::string& csv) {
  CardPack result{id, "Titel " + id, language, "CC0", "Test", "https://example.org", {}, {}};
  std::string error;
  REQUIRE(CsvPack::read(csv, result, error));
  return result;
}
}  // namespace

TEST_CASE("CSV cards: quotes, line breaks, blanks, Pick and Draw") {
  CardPack result;
  std::string error;
  const std::string csv =
      "\xEF\xBB\xBFtyp,text\r\n"
      "b,\"Frage mit ___.\"\r\n"
      "b,\"___ und ___ und ____.\"\n"
      "b,Frage ohne Lücke?\n"
      "w,\"Antwort mit \"\"Zitat\"\"\"\n"
      "\n"
      "w,Grüße\n"
      "b,\"Schritt 1: ___.\r\nSchritt 2: Gewinn\"\n";
  REQUIRE(CsvPack::read(csv, result, error));
  REQUIRE(result.prompts.size() == 4);
  // A line break inside a quoted card is a space.
  CHECK(result.prompts[3].text == "Schritt 1: ___. Schritt 2: Gewinn");
  CHECK(result.prompts[0].pick == 1);
  CHECK(result.prompts[1].pick == 3);
  CHECK(result.prompts[1].draw == 2);
  CHECK(result.prompts[2].pick == 1);  // no blank: the answer goes at the end
  REQUIRE(result.answers.size() == 2);
  CHECK(result.answers[0] == "Antwort mit \"Zitat\"");
  CHECK(result.answers[1] == "Grüße");
}

TEST_CASE("a broken CSV adds nothing and names the line") {
  for (const std::string& csv :
       {std::string("text,typ\nb,Frage ___.\n"),       // wrong header
        std::string("typ,text\nx,Unbekannter Typ\n"),  // type
        std::string("typ,text\nw,\n"),                 // empty
        std::string("typ,text\nb,___ ___ ___ ___\n"),  // four blanks
        std::string("typ,text\nw,\"offenes Zitat\n"),  // quote
        std::string("typ,text\nw,kaputt \xC3\n"),      // UTF-8
        std::string("typ,text\nw,Tab\tdrin\n"),        // control character
        std::string("typ,text\n"),                     // no cards
        "typ,text\nw," + std::string(CsvPack::kMaxCardBytes + 1, 'a') + "\n"}) {
    CardPack result;
    result.answers.push_back("schon da");
    std::string error;
    CHECK_FALSE(CsvPack::read(csv, result, error));
    CHECK_FALSE(error.empty());
    CHECK(result.answers.size() == 1);
    CHECK(result.prompts.empty());
  }
}

TEST_CASE("the library builds one deck per choice, in a fixed order") {
  PackLibrary library;
  CHECK(library.add(pack("b-pack", "de", "typ,text\nb,Frage B ___.\nw,Antwort B\nw,Gleich\n")));
  CHECK(library.add(pack("a-pack", "de", "typ,text\nb,Frage A ___.\nw,Antwort A\nw,Gleich\n")));
  CHECK(library.add(pack("prompts-only", "de", "typ,text\nb,Nur Frage ___.\n")));
  CHECK(library.add(pack("english", "en", "typ,text\nb,Prompt ___.\nw,Answer\n")));
  CHECK_FALSE(library.add(pack("a-pack", "de", "typ,text\nw,Doppelt\n")));
  CHECK_FALSE(library.add(pack("Bad Id", "de", "typ,text\nw,X\n")));

  const cardparty::Deck* first = library.deck({"b-pack", "a-pack"});
  const cardparty::Deck* second = library.deck({"a-pack", "b-pack"});
  REQUIRE(first != nullptr);
  CHECK(first == second);  // built once, any order of the same choice
  CHECK(std::string(first->prompts[0].text) == "Frage A ___.");  // id order
  CHECK(first->answersCount == 3);  // "Gleich" is in both packs and played once

  CHECK(library.deck({"a-pack", "a-pack"}) == nullptr);
  CHECK(library.deck({"missing"}) == nullptr);
  CHECK(library.deck({}) == nullptr);
  CHECK(library.deck({"prompts-only"}) == nullptr);  // nothing to answer with
  CHECK(library.deck({"prompts-only", "a-pack"}) != nullptr);

  CHECK(library.defaultSelection("en") == std::vector<std::string>{"english"});
  CHECK(library.defaultSelection("de").size() == 3);
  PackLibrary german;
  german.add(pack("only-de", "de", "typ,text\nb,F ___.\nw,A\n"));
  CHECK(german.defaultSelection("en") ==
        std::vector<std::string>{"only-de"});  // nothing in English
}

TEST_CASE("opt-in card packs remain available without joining the default deck") {
  PackLibrary library;
  auto ordinary = pack("ordinary", "de", "typ,text\nb,Frage ___.\nw,Antwort\n");
  auto adult = pack("adult", "de", "typ,text\nb,Frage 18 ___.\nw,Antwort 18\n");
  adult.defaultSelected = false;
  REQUIRE(library.add(std::move(ordinary)));
  REQUIRE(library.add(std::move(adult)));
  CHECK(library.defaultSelection("de") == std::vector<std::string>{"ordinary"});
  CHECK(library.defaultSelection("en") == std::vector<std::string>{"ordinary"});
  REQUIRE(library.deck({"adult"}) != nullptr);

  const auto manifest = caw::Messages::readPackManifest(R"({"packs":[
    {"id":"adult","file":"adult.csv","title":"Adults","language":"de",
     "license":"TEST","rightsHolder":"TEST","sourceUrl":"https://example.org",
     "defaultSelected":false}]})");
  REQUIRE(manifest);
  CHECK_FALSE(manifest->at(0).defaultSelected);
  CHECK_FALSE(caw::Messages::readPackManifest(R"({"packs":[
    {"id":"adult","file":"adult.csv","title":"Adults","language":"de",
     "license":"TEST","rightsHolder":"TEST","sourceUrl":"https://example.org",
     "defaultSelected":"false"}]})"));
}

TEST_CASE("every pack of the catalog can play together, up to kMaxPacks") {
  PackLibrary library;
  std::vector<std::string> ids;
  for (std::size_t i = 0; i <= PackLibrary::kMaxPacks; ++i) {
    const std::string id = "p" + std::to_string(i);
    library.add(pack(id, "de", "typ,text\nb,F" + id + " ___.\nw,A" + id + "\n"));
    ids.push_back(id);
  }
  CHECK(library.deck(ids) == nullptr);
  ids.pop_back();
  CHECK(ids.size() > 9);  // more than the 6 + 3 packs the server ships today
  CHECK(library.deck(ids) != nullptr);
  CHECK(library.defaultSelection("de").size() == PackLibrary::kMaxPacks);
}

TEST_CASE("manifests need every credit and stay in their own folder") {
  const auto entries =
      caw::Messages::readPackManifest(R"({"packs":[{"id":"x","file":"x.csv","title":"X",
    "language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org"}]})");
  REQUIRE(entries);
  CHECK(entries->at(0).file == "x.csv");
  CHECK_FALSE(caw::Messages::readPackManifest(R"({"packs":[{"id":"x","file":"x.csv","title":"X",
    "language":"de","license":"","rightsHolder":"Wir","sourceUrl":"https://example.org"}]})"));
  CHECK_FALSE(caw::Messages::readPackManifest(R"({"packs":[{"id":"x","file":"../x.csv","title":"X",
    "language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org"}]})"));
  CHECK_FALSE(caw::Messages::readPackManifest("[]"));
}

TEST_CASE("a pack directory loads its good packs and skips broken ones") {
  const auto root = std::filesystem::temp_directory_path() / "caw-test-packs";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "source");
  std::ofstream(root / "source" / "packs.json") << R"({"packs":[
    {"id":"good","file":"good.csv","title":"Gut","language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org"},
    {"id":"broken","file":"broken.csv","title":"Kaputt","language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org"},
    {"id":"absent","file":"absent.csv","title":"Fehlt","language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org"}]})";
  std::ofstream(root / "source" / "good.csv") << "typ,text\nb,Frage ___.\nw,Antwort\n";
  std::ofstream(root / "source" / "broken.csv") << "falsch\n";
  PackLibrary library;
  CHECK(library.loadDirectory(root.string()) == 1);
  REQUIRE(library.find("good") != nullptr);
  CHECK(library.find("good")->license == "CC0");
  CHECK(library.find("broken") == nullptr);
  CHECK(library.loadDirectory((root / "missing").string()) == 0);
  std::filesystem::remove_all(root);
}

TEST_CASE("short blanks from source packs count like ___, underscores inside words do not") {
  CHECK(CsvPack::normalizeBlanks("Ohne _ werde ich zur Diva.") == "Ohne ___ werde ich zur Diva.");
  CHECK(CsvPack::normalizeBlanks("__ und _.") == "___ und ___.");
  CHECK(CsvPack::normalizeBlanks("Jetzt erst einmal _") == "Jetzt erst einmal ___");
  CHECK(CsvPack::normalizeBlanks("Apple bringt i_ raus.") == "Apple bringt i___ raus.");
  CHECK(CsvPack::normalizeBlanks("Ein for_each und DELETE_FAILED.") ==
        "Ein for_each und DELETE_FAILED.");
  CHECK(CsvPack::normalizeBlanks("Lang ______ bleibt.") == "Lang ______ bleibt.");
  CHECK(CsvPack::normalizeBlanks("Ä_ä") == "Ä_ä");

  const auto two = CsvPack::prompt("_ und _ stehen mit meiner ersten Erfahrung in Verbindung.");
  CHECK(two.pick == 2);
  CHECK(two.text == "___ und ___ stehen mit meiner ersten Erfahrung in Verbindung.");
  CHECK(CsvPack::prompt("Mein Bildschirm zeigt ___ und dann _.").pick == 2);
  CHECK(CsvPack::prompt("Ein for_each?").pick == 1);

  CardPack tooMany;
  std::string error;
  CHECK_FALSE(CsvPack::read("typ,text\nb,_ _ _ _\n", tooMany, error));
  CHECK(error.find("more than three blanks") != std::string::npos);
}

TEST_CASE("only prompts with the blank at the end or after a colon are mixable") {
  const auto mixable = [](const std::string& text) {
    return CsvPack::mixable(CsvPack::prompt(text));
  };
  CHECK(mixable("Was liegt im Keller?"));
  CHECK(mixable("Nichts ist schlimmer als ___."));
  CHECK(mixable("Das Leben ist einfacher mit ___!"));
  CHECK(mixable("Neu im Angebot: ___ und mehr."));
  CHECK(mixable("Der dritte Weltkrieg beginnt mit ___"));
  CHECK_FALSE(mixable("Das Verbot von ___ führt zu mehr ___."));  // two answers
  CHECK_FALSE(mixable("Mein Bildschirmschoner zeigt ___ jeden Tag."));
  CHECK_FALSE(mixable("Bob Ross ist hier, um ___ zu malen."));
  CHECK_FALSE(mixable("Nestle hat neuerdings _ privatisiert."));  // short blank mid-sentence
  CHECK(mixable("Mein Startup beschäftigt sich mit _."));         // short blank at the end
  CHECK_FALSE(mixable("Ein for_each über ___ und ___."));
  CHECK_FALSE(mixable("___ und ___ und ___."));  // pick 3, draw 2
}

TEST_CASE("mixed prompts join an AWS deck, capped at a quarter of all prompts") {
  PackLibrary library;
  std::string own = "typ,text\nw,Cloud-Antwort\n";
  for (int i = 0; i < 9; ++i) own += "b,Cloud " + std::to_string(i) + ": ___.\n";
  auto cloud = pack("cloud", "de", own);
  cloud.awsMode = true;
  REQUIRE(library.add(std::move(cloud)));
  std::string foreign = "typ,text\nw,Fremde Antwort\nb,Mitten ___ im Satz.\n";
  for (int i = 0; i < 10; ++i) foreign += "b,Frage " + std::to_string(i) + "?\n";
  REQUIRE(library.add(pack("other", "de", foreign)));
  REQUIRE(library.add(pack("custom-abc-x", "de", "typ,text\nb,Privat?\nw,P\n")));

  const cardparty::Deck* deck = library.deck({"cloud", "mix-other"});
  REQUIRE(deck != nullptr);
  // 9 own prompts allow 3 mixed ones: 3 of 12 is 25 %. No foreign answers come along.
  CHECK(deck->promptsCount == 12);
  CHECK(deck->answersCount == 1);
  CHECK(std::string(deck->prompts[9].text) == "Frage 0?");  // spread over the pack
  CHECK(std::string(deck->prompts[10].text) == "Frage 3?");
  CHECK(std::string(deck->prompts[11].text) == "Frage 6?");

  CHECK(library.deck({"mix-other"}) == nullptr);  // nothing to answer with
  CHECK(library.deck({"cloud", "mix-missing"}) == nullptr);
  CHECK(library.deck({"cloud", "mix-custom-abc-x"}) == nullptr);
  CHECK(library.deck({"cloud", "mix-mix-other"}) == nullptr);

  CHECK(library.awsMode({"cloud", "mix-other"}));
  CHECK(library.awsMode({"cloud"}));
  CHECK_FALSE(library.awsMode({"cloud", "other"}));
  CHECK_FALSE(library.awsMode({"mix-other"}));
  CHECK(PackLibrary::sourceId("mix-other") == "other");
  CHECK(PackLibrary::sourceId("other") == "other");

  const auto manifest = caw::Messages::readPackManifest(R"({"packs":[
    {"id":"cloud","file":"cloud.csv","title":"Cloud","language":"de",
     "license":"TEST","rightsHolder":"TEST","sourceUrl":"https://example.org",
     "awsMode":true}]})");
  REQUIRE(manifest);
  CHECK(manifest->at(0).awsMode);
  CHECK_FALSE(caw::Messages::readPackManifest(R"({"packs":[
    {"id":"cloud","file":"cloud.csv","title":"Cloud","language":"de",
     "license":"TEST","rightsHolder":"TEST","sourceUrl":"https://example.org",
     "awsMode":"yes"}]})"));
}

TEST_CASE("a joker list marks answers of its own pack and nothing else") {
  CardPack result = pack("j", "de", "typ,text\nb,Frage ___.\nw,Gut\nw,Sehr gut\nw,Mittel\n");
  std::string error;
  CHECK(caw::JokerList::read("\xEF\xBB\xBF# Kommentar\r\nSehr gut\r\n\nGut  \n", result, error));
  CHECK(result.jokers == std::set<std::string>{"Gut", "Sehr gut"});

  for (const std::string& list : {std::string("Sehr gut\nGibt es nicht\n"),  // unknown card
                                  std::string("Frage ___.\n"),               // a prompt
                                  std::string("sehr gut\n")}) {              // not word for word
    CardPack other = pack("k", "de", "typ,text\nb,Frage ___.\nw,Sehr gut\n");
    CHECK_FALSE(caw::JokerList::read(list, other, error));
    CHECK(error.find("joker line") == 0);
    CHECK(other.jokers.empty());
  }
}

TEST_CASE("jokers reach the deck; a card that is a joker in one pack is a joker everywhere") {
  PackLibrary library;
  CardPack first = pack("a-first", "de", "typ,text\nb,A ___.\nw,Gleich\nw,Nur A\n");
  CardPack second = pack("b-second", "de", "typ,text\nb,B ___.\nw,Gleich\nw,Nur B\n");
  second.jokers = {"Gleich", "Nur B"};
  REQUIRE(library.add(std::move(first)));
  REQUIRE(library.add(std::move(second)));
  const cardparty::Deck* deck = library.deck({"a-first", "b-second"});
  REQUIRE(deck != nullptr);
  REQUIRE(deck->answersCount == 3);
  std::map<std::string, bool> jokers;
  for (std::uint16_t i = 0; i < deck->answersCount; ++i)
    jokers[deck->answers[i].text] = deck->answers[i].joker;
  CHECK(jokers == std::map<std::string, bool>{{"Gleich", true}, {"Nur A", false}, {"Nur B", true}});
  const cardparty::Deck* plain = library.deck({"a-first"});
  REQUIRE(plain != nullptr);
  for (std::uint16_t i = 0; i < plain->answersCount; ++i) CHECK_FALSE(plain->answers[i].joker);
}

TEST_CASE("manifests may name a joker list; a broken one skips the pack") {
  CHECK_FALSE(caw::Messages::readPackManifest(R"({"packs":[{"id":"x","file":"x.csv","title":"X",
    "language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org",
    "jokers":"../jokers.txt"}]})"));
  CHECK_FALSE(caw::Messages::readPackManifest(R"({"packs":[{"id":"x","file":"x.csv","title":"X",
    "language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org",
    "jokers":true}]})"));

  const auto root = std::filesystem::temp_directory_path() / "caw-test-jokers";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "source");
  const std::string credits =
      R"("language":"de","license":"CC0","rightsHolder":"Wir","sourceUrl":"https://example.org")";
  std::ofstream(root / "source" / "packs.json")
      << R"({"packs":[)" << R"({"id":"with","file":"cards.csv","title":"Mit","jokers":"good.txt",)"
      << credits << "},"
      << R"({"id":"typo","file":"cards.csv","title":"Tippfehler","jokers":"typo.txt",)" << credits
      << "}," << R"({"id":"gone","file":"cards.csv","title":"Fehlt","jokers":"gone.txt",)"
      << credits << "}," << R"({"id":"without","file":"cards.csv","title":"Ohne",)" << credits
      << "}]}";
  std::ofstream(root / "source" / "cards.csv") << "typ,text\nb,Frage ___.\nw,Antwort\nw,Joker\n";
  std::ofstream(root / "source" / "good.txt") << "Joker\n";
  std::ofstream(root / "source" / "typo.txt") << "Jocker\n";
  PackLibrary library;
  CHECK(library.loadDirectory(root.string()) == 2);
  REQUIRE(library.find("with") != nullptr);
  CHECK(library.find("with")->jokers == std::set<std::string>{"Joker"});
  REQUIRE(library.find("without") != nullptr);
  CHECK(library.find("without")->jokers.empty());
  CHECK(library.find("typo") == nullptr);
  CHECK(library.find("gone") == nullptr);
  std::filesystem::remove_all(root);
}

TEST_CASE("only cards of public packs count as public") {
  PackLibrary library;
  REQUIRE(library.add(pack("test", "de", "typ,text\nb,Testfrage 1 ___.\nw,Testantwort 1\n")));
  REQUIRE(library.add(
      pack("custom-ab12cd-1", "de", "typ,text\nb,Eigene Frage ___.\nw,Eigene Antwort\n")));
  CHECK(library.isPublicCard("Testfrage 1 ___."));
  CHECK(library.isPublicCard("Testantwort 1"));
  CHECK_FALSE(library.isPublicCard("Eigene Antwort"));
  CHECK_FALSE(library.isPublicCard("Eigene Frage ___."));
  CHECK_FALSE(library.isPublicCard("Testantwort"));
}
