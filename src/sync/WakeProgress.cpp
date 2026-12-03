#include "WakeProgress.h"

#include <Arduino.h>
#include <Logging.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <utility>

#include "SyncEngine.h"

namespace {
// Scan, join, TLS handshake and JSON parse. The loop task runs the same calls for Sync On Sleep.
constexpr uint32_t TASK_STACK_BYTES = 16 * 1024;

std::string book;
std::string documentHash;
bool (*joinWifi)() = nullptr;
// Written by the task before `running` clears; read by the main loop only after that.
std::optional<KOReaderProgress> fetched;
std::atomic<bool> running{false};

void fetchTask(void*) {
  {
    if (joinWifi()) {
      KOReaderProgress remote;
      const KOReaderSyncClient::Error result = KOReaderSyncClient::getProgress(documentHash, remote);
      LOG_INF("SYNC", "Wake fetch: result=%d http=%d", result, KOReaderSyncClient::lastHttpCode);
      if (result == KOReaderSyncClient::OK) fetched = std::move(remote);
    } else {
      LOG_INF("SYNC", "Wake fetch: no Wi-Fi");
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    LOG_DBG("SYNC", "Wake fetch: %u bytes of stack unused",
            static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  }
  running.store(false, std::memory_order_release);
  vTaskDelete(nullptr);
}
}  // namespace

void wakeProgress::start(const std::string& bookPath, bool (*join)()) {
  if (running.load(std::memory_order_acquire)) return;
  // Here on the main loop, not on the task: the Binary match method reads the book from the card.
  documentHash = syncEngine::documentId(bookPath);
  if (documentHash.empty()) return;
  book = bookPath;
  joinWifi = join;
  fetched.reset();
  running.store(true, std::memory_order_release);
  if (xTaskCreate(&fetchTask, "WakeFetch", TASK_STACK_BYTES, nullptr, 1, nullptr) != pdPASS) {
    LOG_ERR("SYNC", "Wake fetch: task not created");
    running.store(false, std::memory_order_release);
  }
}

bool wakeProgress::busy() { return running.load(std::memory_order_acquire); }

void wakeProgress::wait() {
  while (busy()) delay(20);
}

std::optional<KOReaderProgress> wakeProgress::take(const std::string& bookPath) {
  if (busy() || !fetched || bookPath != book) return std::nullopt;
  std::optional<KOReaderProgress> result = std::move(fetched);
  fetched.reset();
  return result;
}
