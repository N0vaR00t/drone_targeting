#include <gtest/gtest.h>

#include "adapter.h"

namespace {

History history_with(std::initializer_list<long> ids) {

    History history;
    for (long id : ids) history.add({id, {}});
    return history;
}

}  

TEST(MakeRecord, CalculatesScenarioAndFormatsRecordLines) {

    const std::string frame = "SCENARIO 3 hover\n" "120.0\n" "5.0 0.0\n" "1\n" "300.0 400.0 20 LOGISTICS\n";
    std::string error;
    const auto record = make_record(frame, error);
    ASSERT_TRUE(record) << error;
    EXPECT_EQ(record->id, 3);
    ASSERT_EQ(record->lines.size(), 10U);
    EXPECT_EQ(record->lines.front(), "hover");
    EXPECT_EQ(record->lines[5], "300.00 400.00");
    EXPECT_EQ(record->lines.back(), "35.00");
}

TEST(MakeRecord, RejectsMalformedScenario) {

    std::string error;
    const auto record = make_record("SCENARIO 3 hover\nnot a scenario\n", error);
    EXPECT_FALSE(record);
    EXPECT_FALSE(error.empty());
}

TEST(HandleRequest, ExpiredAndUnknownIds) {

    const History h = history_with({4, 5});
    EXPECT_EQ(handle_request("GET 3 -1", h), std::vector<std::string>{"ERR 3 EXPIRED"});
    EXPECT_EQ(handle_request("GET 9 -1", h), std::vector<std::string>{"ERR 9 UNKNOWN"});
}

TEST(History, EvictsOldestWhenCapacityIsExceeded) {

    History history = history_with({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    history.add({17, {}});
    EXPECT_EQ(history.oldest(), 2);
    EXPECT_EQ(history.newest(), 17);
    EXPECT_EQ(history.find(1), nullptr);
    ASSERT_NE(history.find(2), nullptr);
    EXPECT_NE(history.find(17), nullptr);
}

TEST(HandleRequest, EmptyHistoryReturnsEmptyState) {

    const History history;
    EXPECT_EQ(handle_request("STATUS", history), (std::vector<std::string>{"STATE 0 0"}));
}

TEST(HandleRequest, ReturnsOnePartOrAllParts) {

    History history;
    history.add({4, {"alpha", "two words"}});
    EXPECT_EQ(handle_request("GET 4 1", history), (std::vector<std::string>{"DATA 4 1 2 two words"}));
    EXPECT_EQ(handle_request("GET 4 -1", history), (std::vector<std::string>{"DATA 4 0 2 alpha", "DATA 4 1 2 two words"}));
}

TEST(HandleRequest, MalformedRequestsAreIgnored) {

    const History h = history_with({4});
    for (const char* bad : {"", "HELLO", "GET", "GET 4", "GET x -1", "GET 4 3", "GET 4 -2", "GET 4 1 extra", "STATUS now"}) {EXPECT_TRUE(handle_request(bad, h).empty()) << '"' << bad << '"';}
}