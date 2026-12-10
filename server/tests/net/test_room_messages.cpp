// Test the strict public M2 session REST protocol and reject malformed bodies.
#include <doctest/doctest.h>

#include <string>

#include "net/Messages.h"

TEST_CASE("Session creation accepts only a small JSON object") {
  CHECK(caw::Messages::createLanguage("{}") == "de");
  CHECK(caw::Messages::createLanguage(R"({"language":"de"})") == "de");
  CHECK(caw::Messages::createLanguage(R"({"language":"en"})") == "en");
  CHECK_FALSE(caw::Messages::createLanguage("").has_value());
  CHECK_FALSE(caw::Messages::createLanguage("[]").has_value());
  CHECK_FALSE(caw::Messages::createLanguage(R"({"language":"fr"})").has_value());
  CHECK_FALSE(caw::Messages::createLanguage(R"({"language":null})").has_value());
  CHECK_FALSE(caw::Messages::createLanguage(R"({"language":"de","host":true})").has_value());
  CHECK_FALSE(caw::Messages::createLanguage("{malformed").has_value());
  CHECK_FALSE(caw::Messages::createLanguage(std::string(1025, ' ')).has_value());
}

TEST_CASE("Public room metadata never carries host tokens") {
  const std::string secret = "0123456789abcdef0123456789abcdef";
  const std::string created = caw::Messages::sessionCreated("ABC234", secret);
  const std::string publicRoom = caw::Messages::publicRoom("ABC234", "en");
  CHECK(created.find(secret) != std::string::npos);
  CHECK(publicRoom.find(secret) == std::string::npos);
  CHECK(publicRoom.find(R"("phase":"lobby")") != std::string::npos);
  CHECK(publicRoom.find(R"("language":"en")") != std::string::npos);
  CHECK(caw::Messages::errorResponse("invalid_request") == R"({"error":"invalid_request"})");
  CHECK(caw::Messages::version("sha-abc123") == R"({"build":"sha-abc123"})");
}

TEST_CASE("custom cards use the same syntax limits as CSV packs") {
  const auto cards = caw::Messages::readCustomCards(
      R"({"prompts":["Test ___ und ___ und ___."],"answers":["Antwort, \"Zitat\""]})");
  REQUIRE(cards);
  REQUIRE(cards->prompts.size() == 1);
  CHECK(cards->prompts[0].pick == 3);
  CHECK(cards->prompts[0].draw == 2);
  REQUIRE(cards->answers.size() == 1);
  CHECK(cards->answers[0] == "Antwort, \"Zitat\"");
  const auto cleared = caw::Messages::readCustomCards(R"({"prompts":[],"answers":[]})");
  REQUIRE(cleared);
  CHECK(cleared->prompts.empty());
  CHECK(cleared->answers.empty());
  CHECK_FALSE(caw::Messages::readCustomCards(R"({"prompts":["___ ___ ___ ___"],"answers":[]})"));
  CHECK_FALSE(caw::Messages::readCustomCards(R"({"prompts":["A"],"answers":[],"host":"secret"})"));
  CHECK_FALSE(caw::Messages::readCustomCards(R"({"prompts":[3],"answers":[]})"));
  CHECK_FALSE(caw::Messages::readCustomCards(R"({"prompts":["A"],"answers":[""]})"));
  CHECK_FALSE(caw::Messages::readCustomCards(R"({"prompts":["A"],"answers":["B\tC"]})"));
  const std::string tooLong = R"({"prompts":["A"],"answers":[")" + std::string(301, 'x') + R"("]})";
  CHECK_FALSE(caw::Messages::readCustomCards(tooLong));
  CHECK_FALSE(caw::Messages::readCustomCards("not json"));
  CHECK(caw::Messages::customCards(nullptr) == R"({"answers":[],"prompts":[]})");
}

TEST_CASE("player proposals reuse card validation and strict review decisions") {
  const auto prompt =
      caw::Messages::readProposal(R"({"type":"prompt","text":"Synthese ___ und ___ und ___."})");
  REQUIRE(prompt);
  CHECK(prompt->type == "prompt");
  CHECK(prompt->text == "Synthese ___ und ___ und ___.");
  const auto answer =
      caw::Messages::readProposal(R"({"type":"answer","text":"Ein synthetischer Vorschlag."})");
  REQUIRE(answer);
  CHECK(answer->type == "answer");
  CHECK_FALSE(caw::Messages::readProposal(R"({"type":"prompt","text":"___ ___ ___ ___"})"));
  CHECK_FALSE(caw::Messages::readProposal(R"({"type":"answer","text":""})"));
  CHECK_FALSE(caw::Messages::readProposal(R"({"type":"other","text":"Test"})"));
  CHECK_FALSE(caw::Messages::readProposal(R"({"type":"answer","text":"Test","token":"x"})"));
  CHECK_FALSE(caw::Messages::readProposal(R"({"type":"prompt","text":42})"));
  CHECK_FALSE(caw::Messages::readProposal("[]"));
  const std::string oversized = R"({"type":"answer","text":")" + std::string(301, 'a') + R"("})";
  CHECK_FALSE(caw::Messages::readProposal(oversized));

  auto queueItem = *prompt;
  queueItem.id = "ABC234";
  queueItem.author = "Ada";
  queueItem.seat = 1;
  const std::string queue = caw::Messages::proposalQueue({queueItem});
  CHECK(queue.find("Synthese") != std::string::npos);
  CHECK(queue.find(R"("author":"Ada")") != std::string::npos);
  CHECK(queue.find("seat") == std::string::npos);
  CHECK(queue.find("hostToken") == std::string::npos);

  const auto decision = caw::Messages::readProposalDecision(R"({"id":"ABC234","approve":true})");
  REQUIRE(decision);
  CHECK(decision->approve);
  CHECK(decision->id == "ABC234");
  CHECK_FALSE(caw::Messages::readProposalDecision(R"({"id":"ABC234","approve":"yes"})"));
  CHECK_FALSE(caw::Messages::readProposalDecision(R"({"id":"ABC234","approve":true,"token":"x"})"));
  CHECK_FALSE(caw::Messages::readProposalDecision(R"({"id":"wrong","approve":false})"));
}

TEST_CASE("Feedback accepts a short plain message with version and browser") {
  const auto feedback = caw::Messages::readFeedback(
      R"json({"kind":"bug","text":"  Die Karten\nflackern.  ","version":"1.2.0 (build sha-1)",)json"
      R"json("browser":"Mozilla/5.0","website":""})json");
  REQUIRE(feedback.has_value());
  CHECK(feedback->message.kind == "bug");
  CHECK(feedback->message.text == "Die Karten\nflackern.");
  CHECK(feedback->message.version == "1.2.0 (build sha-1)");
  CHECK(feedback->message.browser == "Mozilla/5.0");
  CHECK_FALSE(feedback->honeypotFilled);
}

TEST_CASE("Feedback marks a filled hidden field instead of rejecting it") {
  const auto feedback = caw::Messages::readFeedback(
      R"({"kind":"idea","text":"Mehr Karten bitte","version":"","browser":"",)"
      R"("website":"http://spam.example"})");
  REQUIRE(feedback.has_value());
  CHECK(feedback->honeypotFilled);
}

TEST_CASE("Feedback rejects anything outside the strict shape and limits") {
  const auto body = [](const std::string& kind, const std::string& text,
                       const std::string& version = "1.2.0",
                       const std::string& browser = "Mozilla/5.0") {
    return R"({"kind":")" + kind + R"(","text":")" + text + R"(","version":")" + version +
           R"(","browser":")" + browser + R"(","website":""})";
  };
  CHECK(caw::Messages::readFeedback(body("idea", "Zehn Zeich")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body("spam", "Zehn Zeich")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body("bug", "zu kurz")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body("bug", "          kurz     ")).has_value());
  std::string longest;
  for (std::size_t i = 0; i < caw::Messages::kFeedbackMaxCharacters; ++i) longest += "ä";
  CHECK(caw::Messages::readFeedback(body("bug", longest)).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body("bug", longest + "x")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body("bug", "Steuer\\u0007zeichen")).has_value());
  CHECK_FALSE(
      caw::Messages::readFeedback(body("bug", "Genug Text", "1.2.0\\nX-Injected: 1")).has_value());
  CHECK_FALSE(
      caw::Messages::readFeedback(body("bug", "Genug Text", std::string(65, '1'))).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body("bug", "Genug Text", "1", std::string(513, 'b')))
                  .has_value());
  // Missing, extra or wrongly typed fields.
  CHECK_FALSE(caw::Messages::readFeedback(R"({"kind":"bug","text":"Genug Text"})").has_value());
  CHECK_FALSE(caw::Messages::readFeedback(
                  R"({"kind":"bug","text":"Genug Text","version":"","browser":"","website":"",)"
                  R"("email":"a@b.c"})")
                  .has_value());
  CHECK_FALSE(caw::Messages::readFeedback(
                  R"({"kind":"bug","text":42,"version":"","browser":"","website":""})")
                  .has_value());
  CHECK_FALSE(caw::Messages::readFeedback("[]").has_value());
  CHECK_FALSE(caw::Messages::readFeedback("{broken").has_value());
  // Invalid UTF-8 never reaches Postgres.
  CHECK_FALSE(caw::Messages::readFeedback(body("bug", "Kaputt \xff\xfe Text")).has_value());
}

TEST_CASE("Feedback carries an optional context from the game") {
  const auto feedback = caw::Messages::readFeedback(
      R"json({"kind":"bug","text":"Karte bleibt haengen","version":"1.4.0","browser":"b",)json"
      R"json("website":"","context":"phase: playing\nviewport: 390x844"})json");
  REQUIRE(feedback.has_value());
  CHECK(feedback->message.context == "phase: playing\nviewport: 390x844");
  CHECK(feedback->message.card.empty());
  std::string tooLong(caw::Messages::kFeedbackMaxContext + 1, 'x');
  CHECK_FALSE(caw::Messages::readFeedback(
                  R"({"kind":"bug","text":"Karte bleibt haengen","version":"","browser":"",)"
                  R"("website":"","context":")" +
                  tooLong + R"("})")
                  .has_value());
  CHECK_FALSE(caw::Messages::readFeedback(
                  R"({"kind":"bug","text":"Karte bleibt haengen","version":"","browser":"",)"
                  R"("website":"","context":42})")
                  .has_value());
}

TEST_CASE("A card report needs card and reason, and a note is optional") {
  const auto body = [](const std::string& extra) {
    return R"({"kind":"card","text":"","version":"1.4.0","browser":"b","website":"")" + extra + "}";
  };
  const auto report =
      caw::Messages::readFeedback(body(R"(,"card":"Testantwort 1","reason":"typo")"));
  REQUIRE(report.has_value());
  CHECK(report->message.kind == "card");
  CHECK(report->message.card == "Testantwort 1");
  CHECK(report->message.reason == "typo");
  for (const char* reason : {"grammar", "harsh", "other"})
    CHECK(caw::Messages::readFeedback(
              body(R"(,"card":"Testantwort 1","reason":")" + std::string(reason) + R"(")"))
              .has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"card":"Testantwort 1","reason":"boring")"))
                  .has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"reason":"typo")")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"card":"   ","reason":"typo")")).has_value());
  CHECK_FALSE(
      caw::Messages::readFeedback(body(R"(,"card":"Zeile\nzwei","reason":"typo")")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(
                  body(R"(,"card":")" + std::string(301, 'x') + R"(","reason":"typo")"))
                  .has_value());
  // Bug reports and ideas never carry card fields.
  CHECK_FALSE(caw::Messages::readFeedback(
                  R"({"kind":"bug","text":"Genug Text hier","version":"","browser":"",)"
                  R"("website":"","card":"Testantwort 1"})")
                  .has_value());
}

TEST_CASE("A +1 names an open issue and nothing else") {
  const auto body = [](const std::string& extra, const std::string& text = "") {
    return R"({"kind":"vote","text":")" + text +
           R"(","version":"1.5.0","browser":"b","website":"")" + extra + "}";
  };
  const auto vote = caw::Messages::readFeedback(body(R"(,"issue":"56")"));
  REQUIRE(vote.has_value());
  CHECK(vote->message.kind == "vote");
  CHECK(vote->message.vote == 56);
  CHECK_FALSE(caw::Messages::readFeedback(body("")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"issue":"0")")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"issue":"-3")")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"issue":"56a")")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"issue":"99999999999")")).has_value());
  CHECK_FALSE(caw::Messages::readFeedback(body(R"(,"issue":"56")", "dazu noch Text")).has_value());
  CHECK_FALSE(
      caw::Messages::readFeedback(body(R"(,"issue":"56","card":"x","reason":"typo")")).has_value());
  // Only a +1 may name an issue.
  CHECK_FALSE(caw::Messages::readFeedback(
                  R"({"kind":"bug","text":"Genug Text hier","version":"","browser":"",)"
                  R"("website":"","issue":"56"})")
                  .has_value());
  CHECK(caw::Messages::feedbackAccepted("0123456789abcdef") ==
        R"({"ok":true,"ticket":"0123456789abcdef"})");
}

TEST_CASE("leaving the Wall of Fame needs exactly one valid device id") {
  CHECK(caw::Messages::readPlayerId(R"({"player":"0123456789abcdef"})") == "0123456789abcdef");
  CHECK_FALSE(caw::Messages::readPlayerId(R"({"player":"0000000000000000"})"));
  CHECK_FALSE(caw::Messages::readPlayerId(R"({"player":"xyz"})"));
  CHECK_FALSE(caw::Messages::readPlayerId(R"({"player":"0123456789abcdef","name":"Ada"})"));
  CHECK_FALSE(caw::Messages::readPlayerId(R"({"player":7})"));
  CHECK_FALSE(caw::Messages::readPlayerId("not json"));
}

TEST_CASE("withdrawing a report needs exactly one valid ticket") {
  CHECK(caw::Messages::readTicket(R"({"ticket":"0123456789abcdef"})") == "0123456789abcdef");
  CHECK_FALSE(caw::Messages::readTicket(R"({"ticket":"0000000000000000"})"));
  CHECK_FALSE(caw::Messages::readTicket(R"({"ticket":"0123456789ABCDEF"})"));
  CHECK_FALSE(caw::Messages::readTicket(R"({"ticket":"0123456789abcdef","issue":"3"})"));
  CHECK_FALSE(caw::Messages::readTicket(R"({"player":"0123456789abcdef"})"));
  CHECK_FALSE(caw::Messages::readTicket("not json"));
}

TEST_CASE("the feedback endpoint never takes a withdrawal") {
  const auto request = caw::Messages::readFeedback(
      R"({"kind":"withdraw","text":"","version":"1.0.0","browser":"Mozilla/5.0","website":""})");
  CHECK_FALSE(request);
}
