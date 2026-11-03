// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "http_response.hpp"
#include "network_adapter.hpp"

#include <boost/asio/error.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/linux_error.hpp>
#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

constexpr std::string_view adapterPath =
    "/xyz/openbmc_project/inventory/system/chassis0/adapter0";

TEST(AfterGetNetworkAdapterLocation, EbadrOmitsLocation)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::linux_error::bad_request_descriptor;

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec, {});

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_TRUE(response->res.jsonValue.empty());
}

TEST(AfterGetNetworkAdapterLocation, IoErrorOmitsLocation)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec, {});

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_TRUE(response->res.jsonValue.empty());
}

TEST(AfterGetNetworkAdapterLocation, ErrorSetsInternalError)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec = boost::asio::error::invalid_argument;

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec, {});

    EXPECT_EQ(response->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterGetNetworkAdapterLocation, EmptyObjectOmitsLocation)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec, {});

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_TRUE(response->res.jsonValue.empty());
}

TEST(AfterGetNetworkAdapterLocation, EmbeddedSetsLocationType)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    dbus::utility::MapperGetObject object = {
        {"xyz.openbmc_project.Service0",
         {"xyz.openbmc_project.Inventory.Connector.Embedded"}}};

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec,
                                   object);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(
        response->res.jsonValue["Location"]["PartLocation"]["LocationType"],
        "Embedded");
}

TEST(AfterGetNetworkAdapterLocation, SlotSetsLocationType)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    dbus::utility::MapperGetObject object = {
        {"xyz.openbmc_project.Service0",
         {"xyz.openbmc_project.Inventory.Connector.Slot"}}};

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec,
                                   object);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(
        response->res.jsonValue["Location"]["PartLocation"]["LocationType"],
        "Slot");
}

TEST(AfterGetNetworkAdapterLocation, UnknownInterfaceOmitsLocation)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    dbus::utility::MapperGetObject object = {
        {"xyz.openbmc_project.Service0",
         {"xyz.openbmc_project.Inventory.Item"}}};

    afterGetNetworkAdapterLocation(response, std::string(adapterPath), ec,
                                   object);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_TRUE(response->res.jsonValue.empty());
}

TEST(GetLaneFromMetricName, ReturnsLaneNumber)
{
    EXPECT_EQ(getLaneFromMetricName("tx_bias_current_lane_0",
                                    "tx_bias_current_lane_"),
              0U);
    EXPECT_EQ(
        getLaneFromMetricName("rx_input_power_lane_7", "rx_input_power_lane_"),
        7U);
    EXPECT_EQ(getLaneFromMetricName("tx_output_power_lane_12",
                                    "tx_output_power_lane_"),
              12U);
}

TEST(GetLaneFromMetricName, OtherPrefixReturnsNullopt)
{
    EXPECT_FALSE(
        getLaneFromMetricName("rx_input_power_lane_1", "tx_output_power_lane_")
            .has_value());
    EXPECT_FALSE(
        getLaneFromMetricName("supply_voltage", "tx_bias_current_lane_")
            .has_value());
}

TEST(GetLaneFromMetricName, MissingLaneReturnsNullopt)
{
    EXPECT_FALSE(
        getLaneFromMetricName("tx_bias_current_lane_", "tx_bias_current_lane_")
            .has_value());
}

TEST(GetLaneFromMetricName, NonNumericLaneReturnsNullopt)
{
    EXPECT_FALSE(getLaneFromMetricName("tx_bias_current_lane_1a",
                                       "tx_bias_current_lane_")
                     .has_value());
    EXPECT_FALSE(getLaneFromMetricName("tx_bias_current_lane_-1",
                                       "tx_bias_current_lane_")
                     .has_value());
    EXPECT_FALSE(
        getLaneFromMetricName("tx_bias_current_lane_x", "tx_bias_current_lane_")
            .has_value());
}

TEST(GetLaneFromMetricName, OutOfRangeLaneReturnsNullopt)
{
    EXPECT_FALSE(getLaneFromMetricName("tx_bias_current_lane_"
                                       "99999999999999999999999",
                                       "tx_bias_current_lane_")
                     .has_value());
}

} // namespace
} // namespace redfish
