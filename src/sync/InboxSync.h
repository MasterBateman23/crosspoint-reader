#pragma once

struct OpdsServer;

// Auto-inbox: keeps /Inbox in step with one saved OPDS feed. Runs on the way
// into sleep, over a WiFi connection the caller has already joined.
//
// Each book entry's acquisition href is compared with the one last downloaded
// for its <id> (kept in /.crosspoint/inbox.json); a new or changed href is
// downloaded to /Inbox/<last href path segment>, replacing the old copy and
// keeping its reading position. A feed that versions its hrefs (e.g. "?v=")
// thereby delivers updates in place. A book deleted from the device is not
// fetched again until its href changes.
//
// Any failure keeps the old file and the old state, so the book is retried at
// the next sleep. No new download starts after a 60 s budget.
namespace inboxSync {
void run(const OpdsServer& server);
}
