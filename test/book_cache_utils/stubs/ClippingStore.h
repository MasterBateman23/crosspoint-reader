#pragma once

#include <string>

class ClippingStore {
 public:
  static bool deleteForFilePath(const std::string&, const std::string&) { return true; }
};
