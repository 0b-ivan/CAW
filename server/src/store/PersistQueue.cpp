// The state shared between threads is `waiting_`, `events_`, `feedback_`, `feedbackFailing_`
// and `saving_`, always under `mutex_`.
#include "PersistQueue.h"

#include <chrono>
#include <iterator>
#include <utility>

#include "log.h"

namespace caw {

PersistQueue::PersistQueue(SnapshotStore& store, HistoryStore& history)
    : store_(store), history_(history) {
  // Started last, after every member it uses exists.
  thread_ = std::thread([this] { run(); });
}

PersistQueue::~PersistQueue() { stop(); }

void PersistQueue::push(const std::string& code, std::string snapshot) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    waiting_[code] = std::move(snapshot);
  }
  wake_.notify_one();
}

void PersistQueue::pushHistory(std::vector<HistoryEvent> events) {
  if (events.empty()) return;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    for (HistoryEvent& event : events) events_.push_back(std::move(event));
  }
  wake_.notify_one();
}

bool PersistQueue::pushFeedback(Feedback message) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (feedbackFailing_ || feedback_.size() >= kMaxWaitingFeedback) return false;
    feedback_.push_back(std::move(message));
  }
  wake_.notify_one();
  return true;
}

bool PersistQueue::flush(std::chrono::milliseconds timeout) {
  std::unique_lock<std::mutex> lock(mutex_);
  const bool done = saved_.wait_for(lock, timeout, [this] { return waiting_.empty() && !saving_; });
  return done && !dropped_;
}

void PersistQueue::stop() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stopping_ = true;
  }
  wake_.notify_one();
  if (thread_.joinable()) thread_.join();
}

void PersistQueue::run() {
  unsigned shutdownFailures = 0;
  while (true) {
    std::map<std::string, std::string> batch;
    std::vector<HistoryEvent> events;
    std::vector<Feedback> feedback;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      wake_.wait(lock, [this] {
        return stopping_ || !waiting_.empty() || !events_.empty() || !feedback_.empty();
      });
      // Stopping, and nothing left to save.
      if (waiting_.empty() && events_.empty() && feedback_.empty()) return;
      batch.swap(waiting_);
      events.swap(events_);
      feedback.swap(feedback_);
      saving_ = true;
    }
    // Saved outside the lock, so the game thread can keep pushing meanwhile.
    bool failed = false;
    for (const auto& [code, snapshot] : batch) {
      if (store_.save(code, snapshot)) continue;
      failed = true;
      std::lock_guard<std::mutex> lock(mutex_);
      // Never let a failed older write replace a newer game state.
      waiting_.try_emplace(code, snapshot);
    }
    if (!events.empty()) history_.record(events);
    const bool feedbackSaved = feedback.empty() || history_.saveFeedback(feedback);
    {
      std::lock_guard<std::mutex> lock(mutex_);
      saving_ = false;
      feedbackFailing_ = !feedbackSaved;
      // The page has already thanked for these: keep them, oldest first, until Postgres is back.
      if (!feedbackSaved) {
        failed = true;
        feedback_.insert(feedback_.begin(), std::make_move_iterator(feedback.begin()),
                         std::make_move_iterator(feedback.end()));
      }
    }
    saved_.notify_all();
    if (!failed) {
      shutdownFailures = 0;
      continue;
    }

    std::unique_lock<std::mutex> lock(mutex_);
    if (stopping_) {
      // A permanently down Redis must not hold shutdown forever.
      if (++shutdownFailures >= 5) {
        if (!waiting_.empty()) {
          log::error("Room snapshots remain unsaved after shutdown retries");
          dropped_ = true;
        }
        if (!feedback_.empty()) log::error("Feedback remains unsaved after shutdown retries");
        waiting_.clear();
        feedback_.clear();
      }
    } else {
      // Retry after an outage, but never spin at full speed while Redis or Postgres is down.
      wake_.wait_for(lock, std::chrono::seconds(1), [this] { return stopping_; });
    }
  }
}

}  // namespace caw
