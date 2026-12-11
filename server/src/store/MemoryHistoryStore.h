// Without Postgres there are no statistics: rounds and matches are dropped, as they are while
// Postgres is down. Feedback is refused, so the page says it could not be sent.
#pragma once

#include <vector>

#include "store/HistoryStore.h"

namespace caw {

class MemoryHistoryStore final : public HistoryStore {
 public:
  bool record(const std::vector<HistoryEvent>&) override { return true; }
  bool saveFeedback(const std::vector<Feedback>&) override { return false; }
};

}  // namespace caw
