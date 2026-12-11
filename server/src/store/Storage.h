// The stores the server saves to, chosen when building: Redis and Postgres
// (DatabaseStorage.cpp) or memory only, for a phone without databases (MemoryStorage.cpp).
#pragma once

#include <memory>

#include "config.h"
#include "store/FameCache.h"
#include "store/HistoryStore.h"
#include "store/SnapshotStore.h"

namespace caw {

struct Storage {
  std::unique_ptr<SnapshotStore> snapshots;
  std::unique_ptr<HistoryStore> history;
};

// Throws if the configuration does not fit this build. An unreachable database is no error:
// the game starts anyway.
Storage openStorage(const Config& config, FameCache& fame);
// For GET /healthz: true if every store answers.
bool storageHealthy(const Config& config);

}  // namespace caw
