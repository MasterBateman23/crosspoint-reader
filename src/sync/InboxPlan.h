#pragma once

#include <string>
#include <vector>

// The rules of the OPDS auto-inbox (see InboxSync.h), free of device code so
// they run in host tests.
namespace inbox {

struct Item {
  std::string id;    // the feed entry's <id>
  std::string href;  // its acquisition href, as written in the feed
};

// File name for an acquisition href: its last path segment, with the query and
// fragment removed. Empty when the name doesn't end in ".epub" or contains
// '/', '\' or "..".
std::string fileNameForHref(const std::string& href);

// Feed entries whose href differs from the one stored for their id, in feed
// order. Entries without an id, and repeats of an id, are skipped.
std::vector<Item> pendingDownloads(const std::vector<Item>& feed, const std::vector<Item>& state);

// Drops state entries whose id is no longer in the feed. True when any was dropped.
bool pruneState(std::vector<Item>& state, const std::vector<Item>& feed);

// Stores href as the one downloaded for id.
void setHref(std::vector<Item>& state, const std::string& id, const std::string& href);

}  // namespace inbox
