#pragma once

#include <cstdint>
#include <string>

#include "CrossPointPosition.h"

enum class ProgressComparison : uint8_t { LocalAhead, Synchronized, RemoteAhead, Unknown };

enum class RemoteRecordChoice : uint8_t { Primary, Alternate };

ProgressComparison compareProgress(const CrossPointPosition& local, float localPercentage,
                                   const CrossPointPosition& remote, float remotePercentage);

RemoteRecordChoice selectRemoteRecord(const CrossPointPosition& primary, float primaryPercentage,
                                      const CrossPointPosition& alternate, float alternatePercentage);

// Progress fetch on wake: offer the server's position only when it is further ahead and was
// written by another device (its device name or id differs from this device's).
bool offerRemoteProgressOnWake(ProgressComparison comparison, const std::string& remoteDevice,
                               const std::string& remoteDeviceId, const std::string& ownDevice,
                               const std::string& ownDeviceId);
