// One message from the feedback page. No IP address, no device id: only what the
// visitor typed, plus the version and browser the page adds and shows beforehand.
#pragma once

#include <string>

namespace caw {

struct Feedback {
  std::string kind;     // "bug" or "idea"
  std::string text;     // what the visitor wrote
  std::string version;  // web version and build, as the page shows it
  std::string browser;  // the browser's user agent
};

}  // namespace caw
