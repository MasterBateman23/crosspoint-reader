#pragma once

#include <KOReaderSyncClient.h>

#include <optional>
#include <string>

// Progress fetch on wake. After a wake reopens a book, a background task joins Wi-Fi, fetches the
// server's progress for the book and turns Wi-Fi off again, while the page stays readable. The
// reader then decides whether to offer the position.
namespace wakeProgress {

// Starts the fetch. The caller has checked the Sync settings and the battery and loaded the saved
// networks; join() brings Wi-Fi up on one of them and runs on the task.
void start(const std::string& bookPath, bool (*join)());

// True while the task runs: it owns the radio until it ends.
bool busy();

// Blocks until the task has ended and Wi-Fi is off.
void wait();

// The server's record for bookPath, handed out once after a successful fetch.
std::optional<KOReaderProgress> take(const std::string& bookPath);

}  // namespace wakeProgress
