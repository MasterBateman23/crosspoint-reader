#include <gtest/gtest.h>

#include <string>

#include "Epub.h"
#include "HalStorage.h"
#include "util/BookCacheUtils.h"

namespace {

constexpr char BOOK[] = "/Books/book.epub";

class BookCacheUtilsTest : public ::testing::Test {
 protected:
  const std::string cache = Epub(BOOK, "/.crosspoint").getCachePath();
  // Spine 2, page 3, 9 pages, text offset 0x2010.
  const std::string progress = std::string("\x02\x00\x03\x00\x09\x00\x10\x20\x00\x00", 10);

  void SetUp() override {
    fake::reset();
    fake::add(BOOK);
    fake::add(cache + "/book.bin", "metadata");
  }

  bool exists(const std::string& path) { return Storage.exists(path.c_str()); }
};

}  // namespace

TEST_F(BookCacheUtilsTest, KeepProgressClearsTheCacheButNotTheProgress) {
  fake::add(cache + "/progress.bin", progress);

  clearBookCacheKeepProgress(BOOK);

  EXPECT_FALSE(exists(cache + "/book.bin"));
  ASSERT_TRUE(exists(cache + "/progress.bin"));
  const auto& bytes = fake::files[cache + "/progress.bin"]->bytes;
  EXPECT_EQ(std::string(bytes.begin(), bytes.end()), progress);
}

TEST_F(BookCacheUtilsTest, KeepProgressWithNoProgressLeavesNoCache) {
  clearBookCacheKeepProgress(BOOK);

  EXPECT_FALSE(exists(cache));
}

TEST_F(BookCacheUtilsTest, ClearBookCacheStillDropsTheProgress) {
  fake::add(cache + "/progress.bin", progress);

  clearBookCache(BOOK);

  EXPECT_FALSE(exists(cache));
}
