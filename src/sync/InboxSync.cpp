#include "InboxSync.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FetchOrigin.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <Logging.h>
#include <OpdsClient.h>
#include <OpdsFeedParser.h>
#include <PersistableStore.h>

#include <string>
#include <utility>
#include <vector>

#include "InboxPlan.h"
#include "OpdsServerStore.h"
#include "network/HttpDownloader.h"
#include "network/OpdsHttpTransport.h"
#include "util/BookCacheUtils.h"
#include "util/UrlUtils.h"

namespace {
constexpr char INBOX_DIR[] = "/Inbox";
constexpr char STATE_FILE[] = "/.crosspoint/inbox.json";
constexpr unsigned long BUDGET_MS = 60000;

// {"books": {"<entry id>": "<href last downloaded>", ...}}
std::vector<inbox::Item> loadState() {
  std::vector<inbox::Item> state;
  JsonDocument doc;
  if (!PersistableStoreBase::readDocFromFile(STATE_FILE, doc)) return state;
  for (JsonPairConst kv : doc["books"].as<JsonObjectConst>()) {
    state.push_back({kv.key().c_str(), kv.value() | ""});
  }
  return state;
}

void saveState(const std::vector<inbox::Item>& state) {
  JsonDocument doc;
  JsonObject books = doc["books"].to<JsonObject>();
  for (const auto& item : state) books[item.id.c_str()] = item.href.c_str();
  if (!PersistableStoreBase::writeDocToFile(STATE_FILE, doc)) LOG_ERR("INBOX", "Failed to save %s", STATE_FILE);
}

bool startsWithZipMagic(const std::string& path) {
  uint8_t magic[4] = {0};
  HalFile file;
  if (Storage.openFileForRead("INBOX", path, file)) file.read(magic, sizeof(magic));
  return magic[0] == 'P' && magic[1] == 'K' && magic[2] == 3 && magic[3] == 4;
}

// Downloads one entry over the old copy. False leaves the old copy in place.
bool downloadBook(const freeink::opds::OpdsClient& client, const std::string& feedUrl, const inbox::Item& item) {
  const std::string name = inbox::fileNameForHref(item.href);
  if (name.empty()) {
    LOG_ERR("INBOX", "Skipping %s: no safe .epub file name in %s", item.id.c_str(), item.href.c_str());
    return false;
  }
  const std::string url = UrlUtils::buildUrl(feedUrl, item.href);
  // The feed's login is only sent to its own origin; the inbox takes books from there only.
  if (freeink::fetchOrigin(url) != freeink::fetchOrigin(feedUrl)) {
    LOG_ERR("INBOX", "Skipping %s: %s is not on the feed's origin", item.id.c_str(), item.href.c_str());
    return false;
  }
  if (ESP.getFreeHeap() < HttpDownloader::MIN_TLS_FREE_HEAP ||
      ESP.getMaxAllocHeap() < HttpDownloader::MIN_TLS_MAX_ALLOC) {
    LOG_ERR("INBOX", "Low heap for download (%u free, %u max block)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return false;
  }

  const std::string dest = std::string(INBOX_DIR) + '/' + name;
  const std::string staged = dest + ".new";
  const freeink::opds::HttpAuth auth = client.downloadAuth(url);
  std::vector<HttpDownloader::Header> headers = auth.headers;
  if (!auth.bearer.empty()) headers.push_back({"Authorization", "Bearer " + auth.bearer});
  const auto result =
      HttpDownloader::downloadToFile(url, staged, nullptr, nullptr, auth.username, auth.password, headers);
  if (result != HttpDownloader::OK) {
    LOG_ERR("INBOX", "Download of %s failed (%d, HTTP %d)", item.href.c_str(), static_cast<int>(result),
            HttpDownloader::lastStatus());
    return false;
  }
  if (!startsWithZipMagic(staged)) {
    LOG_ERR("INBOX", "%s is not an EPUB", item.href.c_str());
    Storage.remove(staged.c_str());
    return false;
  }
  if (!Storage.replaceFile(staged.c_str(), dest.c_str())) {
    LOG_ERR("INBOX", "Failed to move %s into place", dest.c_str());
    Storage.remove(staged.c_str());
    return false;
  }
  clearBookCacheKeepProgress(dest);
  library::markLibraryIndexDirty();
  LOG_INF("INBOX", "Saved %s", dest.c_str());
  return true;
}
}  // namespace

void inboxSync::run(const OpdsServer& server) {
  const unsigned long start = millis();
  if (server.url.empty()) return;
  const std::string feedUrl = UrlUtils::buildUrl(server.url, "");

  OpdsHttpTransport transport;
  freeink::opds::OpdsClient client(transport);
  client.setServer(UrlUtils::ensureProtocol(server.url), server.username, server.password,
                   server.activeCustomHeaders());

  // Keep only id and href, so the parsed feed is freed before the downloads need the heap.
  std::vector<inbox::Item> feed;
  bool truncated = false;
  {
    OpdsFeedParser parser;
    const auto status = client.fetchFeed(feedUrl, parser);
    if (status != freeink::opds::OpdsClient::FetchStatus::Ok) {
      LOG_ERR("INBOX", "Feed fetch failed (%d, HTTP %d)", static_cast<int>(status), HttpDownloader::lastStatus());
      return;
    }
    truncated = parser.truncated();
    for (OpdsEntry& entry : parser.takeEntries()) {
      // Only plain downloads: not catalogs, purchases, loans to resolve or LCP licenses.
      if (entry.type != OpdsEntryType::BOOK || entry.purchase || entry.indirect || entry.lcpLicense) continue;
      feed.push_back({std::move(entry.id), std::move(entry.href)});
    }
  }

  std::vector<inbox::Item> state = loadState();
  // A cut-off feed hides its oldest ids; forgetting them would fetch them again later.
  if (!truncated && inbox::pruneState(state, feed)) saveState(state);

  const std::vector<inbox::Item> pending = inbox::pendingDownloads(feed, state);
  if (pending.empty()) return;
  if (!Storage.exists(INBOX_DIR) && !Storage.mkdir(INBOX_DIR)) {
    LOG_ERR("INBOX", "Failed to create %s", INBOX_DIR);
    return;
  }
  for (const inbox::Item& item : pending) {
    if (millis() - start >= BUDGET_MS) {
      LOG_INF("INBOX", "Time budget used; the rest waits for the next sleep");
      break;
    }
    if (!downloadBook(client, feedUrl, item)) continue;
    inbox::setHref(state, item.id, item.href);
    saveState(state);
  }
}
