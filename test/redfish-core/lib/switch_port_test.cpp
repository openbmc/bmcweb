// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "switch_port.hpp"

#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <limits>
#include <memory>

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

} // namespace
} // namespace redfish
