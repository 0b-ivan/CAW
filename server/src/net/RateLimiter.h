// A token bucket per client address: `burst` requests at once, refilled at `perMinute`.
// Owned by the event loop; no locking. An address is forgotten once its bucket is full
// again (checked at most once a minute), so no address stays in memory longer than it
// takes to refill plus a minute. The privacy page promises that.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace caw {

class RateLimiter final {
 public:
  RateLimiter(double perMinute, double burst);

  // True if this key may make one more request now (milliseconds, monotonic).
  bool allow(const std::string& key, std::uint32_t now);
  // How many addresses are in memory right now.
  std::size_t remembered() const { return buckets_.size(); }

 private:
  struct Bucket {
    double tokens = 0;
    std::uint32_t at = 0;
  };
  // Full buckets carry no information; dropping them keeps the map small.
  void forgetFullBuckets(std::uint32_t now);

  double perMillisecond_;
  std::uint32_t lastSweep_ = 0;
  double burst_;
  std::unordered_map<std::string, Bucket> buckets_;
};

}  // namespace caw
