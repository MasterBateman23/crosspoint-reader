#include "InboxPlan.h"

#include <algorithm>

namespace {
const inbox::Item* findId(const std::vector<inbox::Item>& items, const std::string& id) {
  const auto it = std::find_if(items.begin(), items.end(), [&](const inbox::Item& item) { return item.id == id; });
  return it == items.end() ? nullptr : &*it;
}
}  // namespace

std::string inbox::fileNameForHref(const std::string& href) {
  const std::string path = href.substr(0, href.find_first_of("?#"));
  std::string name = path.substr(path.rfind('/') + 1);  // npos + 1 == 0: no slash keeps it all
  static constexpr char EXT[] = ".epub";
  constexpr size_t extLen = sizeof(EXT) - 1;
  if (name.size() <= extLen || name.compare(name.size() - extLen, extLen, EXT) != 0) return {};
  if (name.find_first_of("/\\") != std::string::npos || name.find("..") != std::string::npos) return {};
  return name;
}

std::vector<inbox::Item> inbox::pendingDownloads(const std::vector<Item>& feed, const std::vector<Item>& state) {
  std::vector<Item> pending;
  for (size_t i = 0; i < feed.size(); i++) {
    const Item& entry = feed[i];
    if (entry.id.empty()) continue;
    // The feed is newest first, so the first entry of a repeated id wins.
    if (std::any_of(feed.begin(), feed.begin() + static_cast<std::ptrdiff_t>(i),
                    [&](const Item& earlier) { return earlier.id == entry.id; })) {
      continue;
    }
    const Item* stored = findId(state, entry.id);
    if (!stored || stored->href != entry.href) pending.push_back(entry);
  }
  return pending;
}

bool inbox::pruneState(std::vector<Item>& state, const std::vector<Item>& feed) {
  const size_t before = state.size();
  state.erase(std::remove_if(state.begin(), state.end(), [&](const Item& item) { return !findId(feed, item.id); }),
              state.end());
  return state.size() != before;
}

void inbox::setHref(std::vector<Item>& state, const std::string& id, const std::string& href) {
  const auto it = std::find_if(state.begin(), state.end(), [&](const Item& item) { return item.id == id; });
  if (it != state.end()) {
    it->href = href;
  } else {
    state.push_back({id, href});
  }
}
