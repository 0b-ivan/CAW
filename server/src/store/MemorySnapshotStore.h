// Room snapshots kept only in memory: they survive nothing but are always accepted, so a
// release freeze and the persistence queue work as with Redis.
#pragma once

#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "store/SnapshotStore.h"

namespace caw {

class MemorySnapshotStore final : public SnapshotStore {
 public:
  bool save(const std::string& code, const std::string& snapshot) override {
    std::lock_guard<std::mutex> lock(mutex_);
    snapshots_[code] = snapshot;
    return true;
  }
  std::vector<std::pair<std::string, std::string>> loadAll() override {
    std::lock_guard<std::mutex> lock(mutex_);
    return {snapshots_.begin(), snapshots_.end()};
  }

 private:
  std::mutex mutex_;
  std::map<std::string, std::string> snapshots_;  // code → newest snapshot
};

}  // namespace caw
