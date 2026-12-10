// Hands room snapshots and statistics from the game thread to one background thread
// that saves them: Redis for the snapshots, Postgres for the statistics and feedback.
#pragma once

#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "store/HistoryStore.h"
#include "store/SnapshotStore.h"

namespace caw {

class PersistQueue final {
 public:
  PersistQueue(SnapshotStore& store, HistoryStore& history);
  ~PersistQueue();
  PersistQueue(const PersistQueue&) = delete;
  PersistQueue& operator=(const PersistQueue&) = delete;

  // Never blocks on the store. A newer snapshot of the same room replaces a waiting one.
  void push(const std::string& code, std::string snapshot);
  // Statistics are never replaced, only appended.
  void pushHistory(std::vector<HistoryEvent> events);
  // Feedback from the website. Unlike statistics, a failed write is retried. False, and
  // nothing queued, while an earlier message waits for Postgres to come back or too many
  // wait already: the page then says it could not be sent instead of thanking.
  bool pushFeedback(Feedback message);
  static constexpr std::size_t kMaxWaitingFeedback = 100;
  // True once Redis has accepted every room snapshot pushed so far, including a write
  // still in flight. The caller must stop changing rooms first. False on timeout, and
  // for good once shutdown has given up on a write.
  bool flush(std::chrono::milliseconds timeout);
  // Saves everything still waiting, then ends the thread. Safe to call twice.
  void stop();

 private:
  void run();

  SnapshotStore& store_;
  HistoryStore& history_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::condition_variable saved_;               // a batch finished, successfully or not
  std::map<std::string, std::string> waiting_;  // code → newest snapshot
  std::vector<HistoryEvent> events_;
  std::vector<Feedback> feedback_;
  bool feedbackFailing_ = false;  // the last feedback write failed; it is being retried
  bool stopping_ = false;
  bool saving_ = false;   // a batch is being written; waiting_ may already be empty
  bool dropped_ = false;  // shutdown gave up on snapshots Redis never accepted
  std::thread thread_;
};

}  // namespace caw
