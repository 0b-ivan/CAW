// Where finished rounds and matches, and feedback messages, go. An interface only so
// tests can replace Postgres.
#pragma once

#include <vector>

#include "store/Feedback.h"
#include "store/HistoryEvent.h"

namespace caw {

class HistoryStore {
 public:
  virtual ~HistoryStore() = default;
  // Records the events in one go. False if the store is unavailable; they are then lost.
  virtual bool record(const std::vector<HistoryEvent>& events) = 0;
  // Stores the messages in one go. False if the store is unavailable; they are then lost.
  virtual bool saveFeedback(const std::vector<Feedback>& messages) = 0;
};

}  // namespace caw
