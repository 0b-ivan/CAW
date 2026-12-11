// Everything in memory, for a server on a phone: rooms end with the process, no statistics.
#include "store/MemoryHistoryStore.h"
#include "store/MemorySnapshotStore.h"
#include "store/Storage.h"

namespace caw {
Storage openStorage(const Config&, FameCache&) {
  return {std::make_unique<MemorySnapshotStore>(), std::make_unique<MemoryHistoryStore>()};
}
bool storageHealthy(const Config&) { return true; }
}  // namespace caw
