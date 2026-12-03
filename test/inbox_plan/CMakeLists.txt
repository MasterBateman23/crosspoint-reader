add_executable(InboxPlanTest
  InboxPlanTest.cpp
  ${REPO_ROOT}/src/sync/InboxPlan.cpp
)

target_include_directories(InboxPlanTest PRIVATE
  ${REPO_ROOT}/src/sync
)

target_link_libraries(InboxPlanTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(InboxPlanTest)
