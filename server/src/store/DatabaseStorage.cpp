// Room snapshots in Redis, statistics and feedback in Postgres.
#include <chrono>

#include "log.h"
#include "store/Health.h"
#include "store/PostgresStore.h"
#include "store/RedisStore.h"
#include "store/Storage.h"

namespace caw {
Storage openStorage(const Config& config, FameCache& fame) {
  requireDatabaseUrls(config);
  auto postgres = std::make_unique<PostgresStore>(config.databaseUrl, fame);
  if (!postgres->prepare())
    log::warn("Starting without statistics; they are kept once Postgres is back");
  return {std::make_unique<RedisStore>(config.redisUrl, std::chrono::hours(config.sessionTtlHours)),
          std::move(postgres)};
}
bool storageHealthy(const Config& config) { return healthy(config); }
}  // namespace caw
