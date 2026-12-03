#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "InboxPlan.h"

namespace {

using inbox::Item;

TEST(InboxFileName, TakesLastSegmentWithoutQuery) {
  EXPECT_EQ(inbox::fileNameForHref("/books/rr-1-v1.epub?v=1733200000"), "rr-1-v1.epub");
  EXPECT_EQ(inbox::fileNameForHref("https://example.com/books/pat-12-34.epub"), "pat-12-34.epub");
  EXPECT_EQ(inbox::fileNameForHref("rr-1-v1.epub#x"), "rr-1-v1.epub");
}

TEST(InboxFileName, QueryCannotSupplyTheName) {
  EXPECT_EQ(inbox::fileNameForHref("/books/get?file=a.epub"), "");
  EXPECT_EQ(inbox::fileNameForHref("/books/a.epub/?v=1"), "");
}

TEST(InboxFileName, RejectsUnsafeOrNonEpubNames) {
  EXPECT_EQ(inbox::fileNameForHref("/books/a.pdf?v=1"), "");
  EXPECT_EQ(inbox::fileNameForHref("/books/..epub"), "");
  EXPECT_EQ(inbox::fileNameForHref("/books/a..b.epub"), "");
  EXPECT_EQ(inbox::fileNameForHref("/books/a\\b.epub"), "");
  EXPECT_EQ(inbox::fileNameForHref("/books/.epub"), "");
  EXPECT_EQ(inbox::fileNameForHref("/books/A.EPUB"), "");
  EXPECT_EQ(inbox::fileNameForHref(""), "");
}

TEST(InboxPlan, DownloadsNewAndChangedHrefsInFeedOrder) {
  const std::vector<Item> feed = {{"urn:c", "/c.epub?v=3"}, {"urn:b", "/b.epub?v=2"}, {"urn:a", "/a.epub?v=1"}};
  const std::vector<Item> state = {{"urn:a", "/a.epub?v=1"}, {"urn:b", "/b.epub?v=1"}};
  const auto pending = inbox::pendingDownloads(feed, state);
  ASSERT_EQ(pending.size(), 2u);
  EXPECT_EQ(pending[0].id, "urn:c");
  EXPECT_EQ(pending[1].id, "urn:b");
  EXPECT_EQ(pending[1].href, "/b.epub?v=2");
}

TEST(InboxPlan, SkipsEntriesWithoutIdAndRepeatedIds) {
  const std::vector<Item> feed = {{"", "/x.epub"}, {"urn:a", "/a.epub?v=2"}, {"urn:a", "/a.epub?v=1"}};
  const auto pending = inbox::pendingDownloads(feed, {});
  ASSERT_EQ(pending.size(), 1u);
  EXPECT_EQ(pending[0].href, "/a.epub?v=2");
}

TEST(InboxPlan, UnchangedFeedDownloadsNothing) {
  const std::vector<Item> feed = {{"urn:a", "/a.epub?v=1"}};
  EXPECT_TRUE(inbox::pendingDownloads(feed, feed).empty());
}

TEST(InboxPlan, PruneDropsIdsMissingFromFeed) {
  std::vector<Item> state = {{"urn:a", "/a.epub?v=1"}, {"urn:gone", "/gone.epub?v=1"}};
  const std::vector<Item> feed = {{"urn:a", "/a.epub?v=2"}};
  EXPECT_TRUE(inbox::pruneState(state, feed));
  ASSERT_EQ(state.size(), 1u);
  EXPECT_EQ(state[0].id, "urn:a");
  EXPECT_FALSE(inbox::pruneState(state, feed));
}

TEST(InboxPlan, SetHrefReplacesOrAdds) {
  std::vector<Item> state = {{"urn:a", "/a.epub?v=1"}};
  inbox::setHref(state, "urn:a", "/a.epub?v=2");
  inbox::setHref(state, "urn:b", "/b.epub?v=1");
  ASSERT_EQ(state.size(), 2u);
  EXPECT_EQ(state[0].href, "/a.epub?v=2");
  EXPECT_EQ(state[1].id, "urn:b");
}

}  // namespace
