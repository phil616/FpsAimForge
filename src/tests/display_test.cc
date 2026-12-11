#include <array>

#include "aim/core/displays.h"
#include "gtest/gtest.h"

namespace aim {
namespace {

const std::array<DisplayInfo, 2> kDisplays = {{
    {.name = "Secondary", .display_id = 1, .refresh_rate = 240},
    {.name = "Primary", .display_id = 2, .refresh_rate = 60, .is_primary = true},
}};

TEST(DisplayTest, DefaultsToPrimaryEvenWhenSecondaryHasHigherRefreshRate) {
  auto selected = SelectDisplay(kDisplays, "");
  ASSERT_TRUE(selected);
  EXPECT_EQ(selected->display_id, 2);
}

TEST(DisplayTest, HonorsExplicitSelection) {
  auto selected = SelectDisplay(kDisplays, "Secondary");
  ASSERT_TRUE(selected);
  EXPECT_EQ(selected->display_id, 1);
}

TEST(DisplayTest, FallsBackToPrimaryWhenExplicitDisplayIsMissing) {
  auto selected = SelectDisplay(kDisplays, "Disconnected");
  ASSERT_TRUE(selected);
  EXPECT_EQ(selected->display_id, 2);
}

}  // namespace
}  // namespace aim
