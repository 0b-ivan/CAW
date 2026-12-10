// REST: create a room and read public lobby metadata. WebSocket: play in a room.
#include "Server.h"

#include <libusockets.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "log.h"
#include "net/Messages.h"
#include "net/Protocol.h"
#include "session/Codes.h"
#include "session/SessionRegistry.h"
#include "store/PersistQueue.h"

namespace caw {
namespace {
struct RequestBody {
  std::string content;
  bool tooLarge = false;
};

void jsonReply(uWS::HttpResponse<false>* response, std::string_view status,
               const std::string& payload) {
  response->writeStatus(status)
      ->writeHeader("Content-Type", "application/json; charset=utf-8")
      ->writeHeader("Cache-Control", "no-store")
      ->end(payload);
}

// The binary peer address, never a header: only a process in the same container
// (127.0.0.1, ::1 or ::ffff:127.0.0.1) may freeze the server.
bool isLoopback(std::string_view address) {
  const auto byte = [address](std::size_t index) {
    return static_cast<unsigned char>(address[index]);
  };
  if (address.size() == 4) return byte(0) == 127;
  if (address.size() != 16) return false;
  for (std::size_t index = 0; index < 10; ++index)
    if (byte(index) != 0) return false;
  const bool ipv6 = byte(10) == 0 && byte(11) == 0 && byte(12) == 0 && byte(13) == 0 &&
                    byte(14) == 0 && byte(15) == 1;
  const bool mappedIpv4 = byte(10) == 255 && byte(11) == 255 && byte(12) == 127;
  return ipv6 || mappedIpv4;
}

void draining(uWS::HttpResponse<false>* response) {
  jsonReply(response, "503 Service Unavailable", Messages::errorResponse("server_draining"));
}

void createRoom(uWS::HttpResponse<false>* response, SessionRegistry& sessions,
                PersistQueue& persist, const bool& frozen) {
  auto request = std::make_shared<RequestBody>();
  // onAborted keeps the request buffer alive until the client disconnects.
  response->onAborted([request]() { request->content.clear(); });
  response->onData([response, &sessions, &persist, &frozen, request](std::string_view chunk,
                                                                     bool final) {
    if (!request->tooLarge) {
      if (chunk.size() > 1024 - request->content.size())
        request->tooLarge = true;
      else
        request->content.append(chunk);
    }
    if (!final) return;
    // A slow upload can finish after the server was frozen.
    if (frozen) return draining(response);
    if (request->tooLarge) {
      jsonReply(response, "413 Payload Too Large", Messages::errorResponse("body_too_large"));
      return;
    }
    const auto language = Messages::createLanguage(request->content);
    if (!language) {
      jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_request"));
      return;
    }
    try {
      const CreatedSession room = sessions.create(*language);
      // Saved at once, so a restart right after creating keeps the room.
      persist.push(room.code, sessions.snapshot(room.code));
      jsonReply(response, "201 Created", Messages::sessionCreated(room.code, room.hostToken));
    } catch (const std::exception&) {
      // Never emit secrets, connection strings, or library errors to browsers.
      jsonReply(response, "503 Service Unavailable", Messages::errorResponse("room_unavailable"));
    }
  });
}
}  // namespace

Server::Server(SessionRegistry& sessions, const PackLibrary& packs, const FameCache& fame,
               PersistQueue& persist, Metrics& metrics, double requestsPerMinute,
               std::chrono::seconds freezeTimeout, const std::atomic<bool>& stop)
    : sessions_(sessions),
      packs_(packs),
      fame_(fame),
      persist_(persist),
      metrics_(metrics),
      // Keep the production burst at five; a raised test limit must also raise capacity.
      createLimit_(requestsPerMinute / 10, std::max(5.0, requestsPerMinute / 60)),
      roomLimit_(requestsPerMinute, requestsPerMinute / 2),
      // In production three messages at once, then one every 20 minutes: 3 per hour.
      feedbackLimit_(requestsPerMinute / 1200, std::max(3.0, requestsPerMinute / 600)),
      // Card reports: five at once, then one every six minutes: 10 per hour.
      cardReportLimit_(requestsPerMinute / 360, std::max(5.0, requestsPerMinute / 600)),
      // All visitors together: a flood from many addresses cannot fill the database.
      feedbackTotal_(kFeedbackPerHour / 60.0, kFeedbackPerHour / 3.0),
      stop_(stop),
      freezeTimeout_(freezeTimeout) {}

// Caddy is the only way in and sets X-Forwarded-For; the server port is not published.
std::string Server::clientAddress(uWS::HttpResponse<false>* response, uWS::HttpRequest* request) {
  std::string client(request->getHeader("x-forwarded-for"));
  client = client.substr(0, client.find(','));
  if (client.empty()) client = std::string(response->getRemoteAddressAsText());
  return client;
}

bool Server::admitted(RateLimiter& limiter, uWS::HttpResponse<false>* response,
                      uWS::HttpRequest* request) {
  return allowedFor(limiter, clientAddress(response, request), response);
}

bool Server::allowedFor(RateLimiter& limiter, const std::string& key,
                        uWS::HttpResponse<false>* response) {
  if (limiter.allow(key, millisNow())) return true;
  ++metrics_.rateLimited;
  jsonReply(response, "429 Too Many Requests", Messages::errorResponse("rate_limited"));
  return false;
}

void Server::registerRoutes(uWS::App& app) {
  registerQuiesceRoute(app);
  registerFeedbackRoute(app);
  registerWithdrawRoute(app);
  registerSessionRoutes(app);
  // Register the exact probe route before the session-code wildcard.
  registerProbeSocket(app);
  registerGameSocket(app, false);
  registerGameSocket(app, true);
}

void Server::registerQuiesceRoute(uWS::App& app) {
  app.post("/internal/quiesce", [this](auto* response, auto*) {
    if (!isLoopback(response->getRemoteAddress())) {
      jsonReply(response, "403 Forbidden", Messages::errorResponse("forbidden"));
      return;
    }
    if (!freezeAndSave()) {
      jsonReply(response, "503 Service Unavailable",
                Messages::errorResponse("snapshot_unavailable"));
      return;
    }
    jsonReply(response, "200 OK", R"({"status":"saved"})");
  });
}

// Anyone may write without an account, so every limit is checked before anything is kept.
// No address or device id goes with the message.
void Server::registerFeedbackRoute(uWS::App& app) {
  app.post("/api/feedback", [this](auto* response, auto* request) {
    // The request is gone once the body arrives; which limit applies depends on the body.
    auto body = std::make_shared<RequestBody>();
    response->onAborted([body]() { body->content.clear(); });
    response->onData([this, response, body, client = clientAddress(response, request)](
                         std::string_view chunk, bool final) {
      // 4000 characters of up to four bytes each, plus context, card, browser and JSON.
      constexpr std::size_t kMaxBytes = 40 * 1024;
      if (!body->tooLarge) {
        if (chunk.size() > kMaxBytes - body->content.size())
          body->tooLarge = true;
        else
          body->content.append(chunk);
      }
      if (!final) return;
      if (body->tooLarge) {
        jsonReply(response, "413 Payload Too Large", Messages::errorResponse("body_too_large"));
        return;
      }
      auto feedback = Messages::readFeedback(body->content);
      if (!feedback) {
        jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_feedback"));
        return;
      }
      // Card reports and +1 come in bursts during a game, so they have their own, wider limit.
      const bool quick = feedback->message.kind == "card" || feedback->message.kind == "vote";
      if (!allowedFor(quick ? cardReportLimit_ : feedbackLimit_, client, response)) return;
      // A report goes public, so it may only quote cards that are public anyway.
      if (feedback->message.kind == "card" && !packs_.isPublicCard(feedback->message.card)) {
        jsonReply(response, "422 Unprocessable Entity", Messages::errorResponse("card_not_public"));
        return;
      }
      try {
        feedback->message.ticket = Codes::playerId();
      } catch (const std::exception&) {
        jsonReply(response, "503 Service Unavailable",
                  Messages::errorResponse("feedback_unavailable"));
        return;
      }
      // A bot that filled the hidden field gets the same answer, so it learns nothing.
      if (feedback->honeypotFilled) {
        jsonReply(response, "201 Created", Messages::feedbackAccepted(feedback->message.ticket));
        return;
      }
      if (!feedbackTotal_.allow("all", millisNow())) {
        ++metrics_.rateLimited;
        jsonReply(response, "429 Too Many Requests", Messages::errorResponse("rate_limited"));
        return;
      }
      const std::string ticket = feedback->message.ticket;
      // Thank only for what will reach Postgres: while it is down, say so instead.
      if (!persist_.pushFeedback(std::move(feedback->message))) {
        jsonReply(response, "503 Service Unavailable",
                  Messages::errorResponse("feedback_unavailable"));
        return;
      }
      jsonReply(response, "201 Created", Messages::feedbackAccepted(ticket));
    });
  });
}

// Taking a report back needs only its ticket: whoever has the status link sent it. The answer
// is the same whether the ticket exists or not, so nobody can probe for tickets.
void Server::registerWithdrawRoute(uWS::App& app) {
  app.post("/api/feedback/withdraw", [this](auto* response, auto* request) {
    if (!admitted(createLimit_, response, request)) return;
    auto body = std::make_shared<RequestBody>();
    response->onAborted([body]() { body->content.clear(); });
    response->onData([this, response, body](std::string_view chunk, bool final) {
      if (body->content.size() + chunk.size() > 256) body->tooLarge = true;
      if (!body->tooLarge) body->content.append(chunk);
      if (!final) return;
      const auto ticket = body->tooLarge ? std::nullopt : Messages::readTicket(body->content);
      if (!ticket) {
        jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_ticket"));
        return;
      }
      Feedback withdrawal;
      withdrawal.kind = "withdraw";
      withdrawal.ticket = *ticket;
      if (!persist_.pushFeedback(std::move(withdrawal))) {
        jsonReply(response, "503 Service Unavailable",
                  Messages::errorResponse("feedback_unavailable"));
        return;
      }
      jsonReply(response, "202 Accepted", R"({"ok":true})");
    });
  });
}

bool Server::freezeAndSave() {
  frozen_ = true;
  frozenUntil_ = std::chrono::steady_clock::now() + freezeTimeout_;
  // Runs on the game thread, so no action can slip in between these lines.
  for (const auto& room : sessions_.all()) persist(room.first);
  dirtyOrder_.clear();
  dirty_.clear();
  if (persist_.flush(kFlushTimeout)) {
    log::info("Rooms frozen and saved; waiting for the restart");
    return true;
  }
  frozen_ = false;
  log::error("Redis did not confirm the room snapshots; play continues");
  return false;
}

void Server::registerProbeSocket(uWS::App& app) {
  uWS::App::WebSocketBehavior<SocketData> behavior;
  behavior.idleTimeout = 10;
  behavior.maxPayloadLength = 256;
  behavior.upgrade = [this](auto* response, auto* request, auto* context) {
    if (!admitted(roomLimit_, response, request)) return;
    const auto key = request->getHeader("sec-websocket-key");
    const auto protocol = request->getHeader("sec-websocket-protocol");
    const auto extensions = request->getHeader("sec-websocket-extensions");
    response->template upgrade<SocketData>(SocketData{}, key, protocol, extensions, context);
  };
  behavior.open = [](Socket* socket) {
    socket->send(R"({"type":"probe","ok":true})", uWS::OpCode::TEXT);
  };
  behavior.message = [](Socket* socket, std::string_view, uWS::OpCode) {
    socket->end(1000, "probe_read_only");
  };
  behavior.close = [](Socket*, int, std::string_view) {};
  app.ws<SocketData>("/ws/probe", std::move(behavior));
}

void Server::registerSessionRoutes(uWS::App& app) {
  app.get("/api/fame", [this](auto* response, auto*) {
    const std::string fame = fame_.get();
    jsonReply(response, "200 OK", fame.empty() ? Messages::fame({}, {}) : fame);
  });
  // Leaving the Wall of Fame: the device id is the only proof there is, and it is never
  // shown to anyone else. Running matches stop counting it at once.
  app.post("/api/fame/forget", [this](auto* response, auto* request) {
    if (!admitted(createLimit_, response, request)) return;
    auto body = std::make_shared<RequestBody>();
    response->onAborted([body]() { body->content.clear(); });
    response->onData([this, response, body](std::string_view chunk, bool final) {
      if (body->content.size() + chunk.size() > 256) body->tooLarge = true;
      if (!body->tooLarge) body->content.append(chunk);
      if (!final) return;
      const auto player = body->tooLarge ? std::nullopt : Messages::readPlayerId(body->content);
      if (!player) {
        jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_player"));
        return;
      }
      for (auto& [code, session] : sessions_.all())
        if (session->forgetFame(*player)) deliver(code, *session);
      HistoryEvent forget;
      forget.kind = HistoryEvent::Kind::Forget;
      forget.playerId = *player;
      persist_.pushHistory({forget});
      jsonReply(response, "202 Accepted", R"({"ok":true})");
    });
  });
  app.get("/api/packs", [this](auto* response, auto*) {
    jsonReply(response, "200 OK", Messages::packCatalog(packs_.packs()));
  });
  // Card text is private to a room. Never place the host token in a URL.
  app.get("/api/sessions/:code/cards", [this](auto* response, auto* request) {
    if (!admitted(roomLimit_, response, request)) return;
    const std::string code(request->getParameter(0));
    const std::string_view authorization = request->getHeader("authorization");
    if (!authorization.starts_with("Bearer ") ||
        !sessions_.authenticatedHost(code, authorization.substr(7))) {
      jsonReply(response, "403 Forbidden", Messages::errorResponse("not_host"));
      return;
    }
    jsonReply(response, "200 OK", Messages::customCards(sessions_.customCards(code)));
  });
  app.put("/api/sessions/:code/cards", [this](auto* response, auto* request) {
    if (frozen_) return draining(response);
    if (!admitted(roomLimit_, response, request)) return;
    const std::string code(request->getParameter(0));
    const std::string_view authorization = request->getHeader("authorization");
    if (!authorization.starts_with("Bearer ") ||
        !sessions_.authenticatedHost(code, authorization.substr(7))) {
      jsonReply(response, "403 Forbidden", Messages::errorResponse("not_host"));
      return;
    }
    auto body = std::make_shared<RequestBody>();
    response->onAborted([body]() { body->content.clear(); });
    response->onData([this, response, body, code](std::string_view chunk, bool final) {
      constexpr std::size_t kMaxBytes = 128 * 1024;
      if (!body->tooLarge) {
        if (chunk.size() > kMaxBytes - body->content.size())
          body->tooLarge = true;
        else
          body->content.append(chunk);
      }
      if (!final) return;
      if (frozen_) return draining(response);
      if (body->tooLarge) {
        jsonReply(response, "413 Payload Too Large", Messages::errorResponse("body_too_large"));
        return;
      }
      auto pack = Messages::readCustomCards(body->content);
      if (!pack) {
        jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_cards"));
        return;
      }
      if (!sessions_.updateCustomCards(code, std::move(*pack))) {
        jsonReply(response, "409 Conflict", Messages::errorResponse("cards_unavailable"));
        return;
      }
      Session* session = sessions_.find(code);
      if (session != nullptr) deliver(code, *session);
      // An editor save is rare: persist its complete card document immediately.
      persist(code);
      jsonReply(response, "200 OK", Messages::customCards(sessions_.customCards(code)));
    });
  });
  // A seated player can propose one private card; the host alone can review it.
  app.post("/api/sessions/:code/proposals", [this](auto* response, auto* request) {
    // Frozen rooms are already confirmed in Redis; a change now would be lost on restart.
    if (frozen_) return draining(response);
    if (!admitted(roomLimit_, response, request)) return;
    const std::string code(request->getParameter(0));
    const std::string_view authorization = request->getHeader("authorization");
    Session* session = sessions_.find(code);
    if (!authorization.starts_with("Bearer ") || session == nullptr ||
        !session->playerForTicket(authorization.substr(7))) {
      jsonReply(response, "403 Forbidden", Messages::errorResponse("not_player"));
      return;
    }
    auto body = std::make_shared<RequestBody>();
    response->onAborted([body]() { body->content.clear(); });
    response->onData([this, response, body, code, ticket = std::string(authorization.substr(7))](
                         std::string_view chunk, bool final) {
      constexpr std::size_t kMaxBytes = 1024;
      if (!body->tooLarge) {
        if (chunk.size() > kMaxBytes - body->content.size())
          body->tooLarge = true;
        else
          body->content.append(chunk);
      }
      if (!final) return;
      if (frozen_) return draining(response);
      if (body->tooLarge) {
        jsonReply(response, "413 Payload Too Large", Messages::errorResponse("body_too_large"));
        return;
      }
      auto proposal = Messages::readProposal(body->content);
      if (!proposal) {
        jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_cards"));
        return;
      }
      if (!sessions_.submitProposal(code, ticket, std::move(*proposal))) {
        jsonReply(response, "409 Conflict", Messages::errorResponse("proposal_unavailable"));
        return;
      }
      persist(code);
      jsonReply(response, "201 Created", R"({"ok":true})");
    });
  });
  app.get("/api/sessions/:code/proposals", [this](auto* response, auto* request) {
    if (!admitted(roomLimit_, response, request)) return;
    const std::string code(request->getParameter(0));
    const std::string_view authorization = request->getHeader("authorization");
    if (!authorization.starts_with("Bearer ") ||
        !sessions_.authenticatedHost(code, authorization.substr(7))) {
      jsonReply(response, "403 Forbidden", Messages::errorResponse("not_host"));
      return;
    }
    jsonReply(response, "200 OK", Messages::proposalQueue(sessions_.proposals(code)));
  });
  app.post("/api/sessions/:code/proposals/review", [this](auto* response, auto* request) {
    if (frozen_) return draining(response);
    if (!admitted(roomLimit_, response, request)) return;
    const std::string code(request->getParameter(0));
    const std::string_view authorization = request->getHeader("authorization");
    if (!authorization.starts_with("Bearer ") ||
        !sessions_.authenticatedHost(code, authorization.substr(7))) {
      jsonReply(response, "403 Forbidden", Messages::errorResponse("not_host"));
      return;
    }
    auto body = std::make_shared<RequestBody>();
    response->onAborted([body]() { body->content.clear(); });
    response->onData([this, response, body, code](std::string_view chunk, bool final) {
      constexpr std::size_t kMaxBytes = 1024;
      if (!body->tooLarge) {
        if (chunk.size() > kMaxBytes - body->content.size())
          body->tooLarge = true;
        else
          body->content.append(chunk);
      }
      if (!final) return;
      if (frozen_) return draining(response);
      if (body->tooLarge) {
        jsonReply(response, "413 Payload Too Large", Messages::errorResponse("body_too_large"));
        return;
      }
      auto decision = Messages::readProposalDecision(body->content);
      if (!decision) {
        jsonReply(response, "400 Bad Request", Messages::errorResponse("invalid_request"));
        return;
      }
      if (!sessions_.reviewProposal(code, decision->id, decision->approve)) {
        jsonReply(response, "409 Conflict", Messages::errorResponse("proposal_unavailable"));
        return;
      }
      if (Session* session = sessions_.find(code)) deliver(code, *session);
      persist(code);
      jsonReply(response, "200 OK", Messages::proposalQueue(sessions_.proposals(code)));
    });
  });
  auto createHandler = [this](auto* response, auto* request) {
    if (frozen_) return draining(response);
    if (admitted(createLimit_, response, request))
      createRoom(response, sessions_, persist_, frozen_);
  };
  app.post("/api/sessions", createHandler);
  app.get("/api/sessions/:code", [this](auto* response, auto* request) {
    if (!admitted(roomLimit_, response, request)) return;
    const std::string_view code = request->getParameter(0);
    const auto language = sessions_.language(code);
    if (!language) {
      jsonReply(response, "404 Not Found", Messages::errorResponse("room_not_found"));
      return;
    }
    jsonReply(response, "200 OK", Messages::publicRoom(code, *language));
  });
}

void Server::registerGameSocket(uWS::App& app, bool screen) {
  uWS::App::WebSocketBehavior<SocketData> behavior;
  behavior.maxPayloadLength = Protocol::kMaxMessageBytes;
  behavior.idleTimeout = 60;
  // Above this, uWebSockets drops frames for that socket; it is resynced on drain.
  behavior.maxBackpressure = 64 * 1024;
  behavior.upgrade = [this, screen](auto* response, auto* request, auto* context) {
    // A resume rotates the seat ticket; the client retries after the restart.
    if (frozen_) return draining(response);
    if (!admitted(roomLimit_, response, request)) return;
    const std::string code(request->getParameter(0));
    if (sessions_.find(code) == nullptr) {
      jsonReply(response, "404 Not Found", Messages::errorResponse("room_not_found"));
      return;
    }
    response->template upgrade<SocketData>(SocketData{code, nextId_++, false, screen},
                                           request->getHeader("sec-websocket-key"),
                                           request->getHeader("sec-websocket-protocol"),
                                           request->getHeader("sec-websocket-extensions"), context);
  };
  behavior.open = [this](Socket* socket) {
    SocketData& data = *socket->getUserData();
    sockets_[data.id] = socket;
    metrics_.sockets = sockets_.size();
    if (!data.screen) return;
    Session* session = sessions_.find(data.code);
    if (session == nullptr) return;
    session->addScreen(data.id, millisNow());
    deliver(data.code, *session);
  };
  behavior.message = [this](Socket* socket, std::string_view text, uWS::OpCode) {
    onMessage(socket, text);
  };
  behavior.drain = [this](Socket* socket) { onDrain(socket); };
  behavior.close = [this](Socket* socket, int, std::string_view) { onClose(socket); };
  app.ws<SocketData>(screen ? "/ws/:code/screen" : "/ws/:code", std::move(behavior));
}

void Server::onMessage(Socket* socket, std::string_view text) {
  if (frozen_) {
    socket->send(Protocol::error("server_draining"), uWS::OpCode::TEXT);
    return;
  }
  SocketData& data = *socket->getUserData();
  Session* session = sessions_.find(data.code);
  if (session == nullptr) {
    socket->end(1000, "room_closed");
    return;
  }
  if (data.screen) {
    socket->send(Protocol::error("screen_read_only"), uWS::OpCode::TEXT);
    return;
  }
  const auto command = Protocol::parse(text);
  if (!command) {
    socket->send(Protocol::error("invalid_message"), uWS::OpCode::TEXT);
    return;
  }
  const auto started = std::chrono::steady_clock::now();
  session->handle(data.id, *command, millisNow());
  deliver(data.code, *session);
  metrics_.observeAction(
      std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
}

void Server::onDrain(Socket* socket) {
  if (frozen_) return;
  SocketData& data = *socket->getUserData();
  if (!data.needsResync || socket->getBufferedAmount() > 0) return;
  Session* session = sessions_.find(data.code);
  if (session == nullptr) return;
  data.needsResync = false;
  session->resync(data.id, millisNow());
  deliver(data.code, *session);
}

void Server::onClose(Socket* socket) {
  const SocketData data = *socket->getUserData();
  sockets_.erase(data.id);
  metrics_.sockets = sockets_.size();
  // A disconnect runs the table clock; frozen rooms must stay as Redis holds them.
  if (frozen_) return;
  Session* session = sessions_.find(data.code);
  if (session == nullptr) return;
  session->connectionClosed(data.id, millisNow());
  deliver(data.code, *session);
}

void Server::deliver(const std::string& code, Session& session) {
  for (const Outgoing& frame : session.takeOutgoing()) {
    const auto found = sockets_.find(frame.connection);
    if (found == sockets_.end()) continue;
    Socket* socket = found->second;
    metrics_.observeFrame(frame.text.size());
    if (socket->send(frame.text, uWS::OpCode::TEXT) == Socket::SendStatus::DROPPED)
      socket->getUserData()->needsResync = true;
    if (frame.close) socket->end(1000, "closed");
  }
  if (session.takeChanged() && dirty_.insert(code).second) dirtyOrder_.push_back(code);
  persist_.pushHistory(session.takeHistory());
}

void Server::persistDirty(bool all) {
  const auto deadline = std::chrono::steady_clock::now() + kSnapshotBudget;
  while (!dirtyOrder_.empty() && (all || std::chrono::steady_clock::now() < deadline)) {
    const std::string code = std::move(dirtyOrder_.front());
    dirtyOrder_.pop_front();
    dirty_.erase(code);
    persist(code);
  }
}

void Server::persist(const std::string& code) {
  std::string snapshot = sessions_.snapshot(code);
  if (!snapshot.empty()) persist_.push(code, std::move(snapshot));
}

void Server::tickAll() {
  if (stop_) return shutdown();
  if (frozen_) {
    // No clock fires while frozen. Thawing in place would let the absolute
    // deadlines jump; a restart restores the saved remaining time instead.
    if (std::chrono::steady_clock::now() < frozenUntil_) return;
    log::warn("No restart after freezing the rooms; restarting to resume them");
    return shutdown();
  }
  const auto started = std::chrono::steady_clock::now();
  sessions_.expire();
  const std::uint32_t now = millisNow();
  for (const auto& [code, session] : sessions_.all()) {
    session->tick(now);
    deliver(code, *session);
  }
  persistDirty(false);
  metrics_.observeTick(
      std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
}

bool Server::start(uWS::App& app, int port) {
  app_ = &app;
  app.listen(port, [this](auto* socket) { listenSocket_ = socket; });
  if (listenSocket_ == nullptr) return false;
  auto* loop = reinterpret_cast<struct us_loop_t*>(uWS::Loop::get());
  timer_ = us_create_timer(loop, 0, sizeof(Server*));
  *static_cast<Server**>(us_timer_ext(timer_)) = this;
  us_timer_set(timer_, &Server::onTimer, kTickMs, kTickMs);
  return true;
}

void Server::shutdown() {
  log::info("Shutting down: closing sockets, saving rooms");
  persistDirty(true);
  us_timer_close(timer_);
  us_listen_socket_close(0, listenSocket_);
  // Phones reconnect with their tickets once the server is back.
  app_->close();
}

void Server::onTimer(struct us_timer_t* timer) {
  (*static_cast<Server**>(us_timer_ext(timer)))->tickAll();
}

}  // namespace caw
