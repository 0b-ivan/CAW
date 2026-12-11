// Environment-only process configuration.
#pragma once
#include <string>

namespace caw {
struct Config {
  int port = 8080;
  unsigned sessionTtlHours = 24;
  std::string publicUrl;
  std::string databaseUrl;
  std::string redisUrl;
  std::string logLevel = "info";
  std::string packsDir = "/app/packs";  // one folder per source, each with a packs.json
  unsigned rateLimitPerMinute = 60;     // room lookups and sockets per client; creating: a tenth
  // Without a release restart this long after a freeze, the server restarts itself.
  unsigned freezeTimeoutSeconds = 60;
  // CAW_BUILD: the deployed image tag (sha-<commit> or v1.2.0), public via /api/version.
  std::string build = "dev";
};
Config readConfig();
// Only the build with Redis and Postgres needs their URLs; throws if one is missing or invalid.
void requireDatabaseUrls(const Config& config);
}  // namespace caw
