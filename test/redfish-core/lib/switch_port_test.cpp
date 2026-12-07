// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "switch_port.hpp"

#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

constexpr double twoTo63 = 9223372036854775808.0;

TEST(MetricToJson, InRangeValueIsInteger)
{
    EXPECT_EQ(metricToJson(0.0), 0);
    EXPECT_EQ(metricToJson(42.0), 42);
    // Largest double below 2^63.
    EXPECT_EQ(metricToJson(twoTo63 - 1024.0),
              static_cast<int64_t>(twoTo63 - 1024.0));
}

TEST(MetricToJson, OutOfRangeValueIsNull)
{
    EXPECT_TRUE(metricToJson(twoTo63).is_null());
    EXPECT_TRUE(metricToJson(1e300).is_null());
    EXPECT_TRUE(metricToJson(-1.0).is_null());
    EXPECT_TRUE(
        metricToJson(std::numeric_limits<double>::quiet_NaN()).is_null());
    EXPECT_TRUE(
        metricToJson(std::numeric_limits<double>::infinity()).is_null());
}

TEST(PopulateMetricsProperty, OutOfRangeValueIsNull)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    const nlohmann::json::json_pointer ptr("/PCIeMetrics/OutboundReadTLPBytes");

    populateMetricsProperty(asyncResp, ptr, {}, twoTo63);

    ASSERT_TRUE(asyncResp->res.jsonValue.contains(ptr));
    EXPECT_TRUE(asyncResp->res.jsonValue[ptr].is_null());
}

TEST(PopulateMetricsProperty, InRangeValueIsInteger)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    const nlohmann::json::json_pointer ptr("/PCIeMetrics/OutboundReadTLPBytes");

    populateMetricsProperty(asyncResp, ptr, {}, 4096.0);

    EXPECT_EQ(asyncResp->res.jsonValue[ptr], 4096);
}

TEST(PopulateMetricsProperty, DbusErrorLeavesResponseUntouched)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    const nlohmann::json::json_pointer ptr("/PCIeMetrics/OutboundReadTLPBytes");

    populateMetricsProperty(
        asyncResp, ptr,
        boost::system::errc::make_error_code(boost::system::errc::io_error),
        1.0);

    EXPECT_FALSE(asyncResp->res.jsonValue.contains("PCIeMetrics"));
}

TEST(ParsePcieLaneIndex, AcceptsLaneNames)
{
    EXPECT_EQ(parsePcieLaneIndex("lane_0"), std::optional<size_t>(0));
    EXPECT_EQ(parsePcieLaneIndex("lane_15"), std::optional<size_t>(15));
}

TEST(ParsePcieLaneIndex, RejectsOtherNames)
{
    EXPECT_EQ(parsePcieLaneIndex("lane_"), std::nullopt);
    EXPECT_EQ(parsePcieLaneIndex("lane_1a"), std::nullopt);
    EXPECT_EQ(parsePcieLaneIndex("lane_-1"), std::nullopt);
    EXPECT_EQ(parsePcieLaneIndex("lane_32"), std::nullopt);
    EXPECT_EQ(parsePcieLaneIndex("replay_count"), std::nullopt);
}

TEST(PopulateCdrLaneError, FillsMissingLanesWithNull)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    populateCdrLaneError(asyncResp, 2, {}, 7.0);
    populateCdrLaneError(asyncResp, 0, {}, 3.0);

    const nlohmann::json& lanes =
        asyncResp->res.jsonValue["PCIeErrors"]["CDRErrorsPerLane"];
    ASSERT_TRUE(lanes.is_array());
    ASSERT_EQ(lanes.size(), 3U);
    EXPECT_EQ(lanes[0], 3);
    EXPECT_TRUE(lanes[1].is_null());
    EXPECT_EQ(lanes[2], 7);
}

TEST(PopulateCdrLaneError, NonFiniteValueIsNull)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    populateCdrLaneError(asyncResp, 0, {},
                         std::numeric_limits<double>::quiet_NaN());

    const nlohmann::json& lanes =
        asyncResp->res.jsonValue["PCIeErrors"]["CDRErrorsPerLane"];
    ASSERT_EQ(lanes.size(), 1U);
    EXPECT_TRUE(lanes[0].is_null());
}

TEST(PopulateCdrLaneError, DbusErrorLeavesResponseUntouched)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    populateCdrLaneError(
        asyncResp, 0,
        boost::system::errc::make_error_code(boost::system::errc::io_error),
        1.0);

    EXPECT_FALSE(asyncResp->res.jsonValue.contains("PCIeErrors"));
}

} // namespace
} // namespace redfish
