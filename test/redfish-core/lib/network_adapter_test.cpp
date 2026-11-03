// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "generated/enums/port.hpp"
#include "generated/enums/protocol.hpp"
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

TEST(ConvertSfpType, MapsKnownTypes)
{
    EXPECT_EQ(
        convertSfpType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.TransceiverType.QSFP28"),
        port::SFPType::QSFP28);
    EXPECT_EQ(
        convertSfpType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.TransceiverType.cSFP"),
        port::SFPType::cSFP);
}

TEST(ConvertSfpType, NoRedfishTypeReturnsNullopt)
{
    EXPECT_EQ(
        convertSfpType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.TransceiverType.QSFP112"),
        std::nullopt);
    EXPECT_EQ(
        convertSfpType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.TransceiverType.Unknown"),
        std::nullopt);
}

TEST(ConvertSfpType, UnrecognizedReturnsInvalid)
{
    EXPECT_EQ(convertSfpType("QSFP28"), port::SFPType::Invalid);
}

TEST(ConvertMediumType, MapsValues)
{
    EXPECT_EQ(
        convertMediumType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.MediumType.FiberOptic"),
        port::MediumType::FiberOptic);
    EXPECT_EQ(
        convertMediumType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.MediumType.Unknown"),
        std::nullopt);
    EXPECT_EQ(convertMediumType(""), port::MediumType::Invalid);
}

TEST(ConvertManagementInterfaceType, MapsValues)
{
    EXPECT_EQ(
        convertManagementInterfaceType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.ManagementInterfaceType.CMIS"),
        port::TransceiverManagementInterfaceType::CMIS);
    EXPECT_EQ(
        convertManagementInterfaceType(
            "xyz.openbmc_project.Inventory.Item.Transceiver.ManagementInterfaceType.Unknown"),
        std::nullopt);
    EXPECT_EQ(convertManagementInterfaceType(""),
              port::TransceiverManagementInterfaceType::Invalid);
}

TEST(ConvertPortProtocol, MapsValues)
{
    EXPECT_EQ(
        convertPortProtocol(
            "xyz.openbmc_project.Inventory.Connector.Port.PortProtocol.PCIe"),
        protocol::Protocol::PCIe);
    EXPECT_EQ(
        convertPortProtocol(
            "xyz.openbmc_project.Inventory.Connector.Port.PortProtocol.Unknown"),
        std::nullopt);
    EXPECT_EQ(convertPortProtocol(""), protocol::Protocol::Invalid);
}

TEST(ConvertPortType, MapsValues)
{
    EXPECT_EQ(
        convertPortType(
            "xyz.openbmc_project.Inventory.Connector.Port.PortType.Bidirectional"),
        port::PortType::BidirectionalPort);
    EXPECT_EQ(
        convertPortType(
            "xyz.openbmc_project.Inventory.Connector.Port.PortType.Unknown"),
        std::nullopt);
    EXPECT_EQ(convertPortType(""), port::PortType::Invalid);
}

TEST(ConvertLinkState, MapsValues)
{
    EXPECT_EQ(
        convertLinkState(
            "xyz.openbmc_project.Inventory.Connector.Port.LinkState.Disabled"),
        port::LinkState::Disabled);
    EXPECT_EQ(
        convertLinkState(
            "xyz.openbmc_project.Inventory.Connector.Port.LinkState.Unknown"),
        std::nullopt);
    EXPECT_EQ(convertLinkState(""), port::LinkState::Invalid);
}

TEST(ConvertLinkStatus, MapsValues)
{
    EXPECT_EQ(
        convertLinkStatus(
            "xyz.openbmc_project.Inventory.Connector.Port.LinkStatus.Training"),
        port::LinkStatus::Training);
    EXPECT_EQ(
        convertLinkStatus(
            "xyz.openbmc_project.Inventory.Connector.Port.LinkStatus.Unknown"),
        std::nullopt);
    EXPECT_EQ(convertLinkStatus(""), port::LinkStatus::Invalid);
}

} // namespace
} // namespace redfish
