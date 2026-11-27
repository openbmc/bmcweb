// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "http_response.hpp"
#include "network_adapter.hpp"

#include <boost/asio/error.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/linux_error.hpp>
#include <nlohmann/json.hpp>

#include <memory>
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

TEST(HandleNetworkAdapterPaths, IoErrorReturnsChassisNotFound)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);

    handleNetworkAdapterPaths(
        response, "chassis0", "adapter0",
        [&called](const std::string& /*path*/) { called = true; }, ec, {});

    EXPECT_FALSE(called);
    EXPECT_EQ(response->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(response->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("Chassis", "chassis0"));
}

TEST(HandleNetworkAdapterPaths, ErrorSetsInternalError)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;
    boost::system::error_code ec = boost::asio::error::invalid_argument;

    handleNetworkAdapterPaths(
        response, "chassis0", "adapter0",
        [&called](const std::string& /*path*/) { called = true; }, ec, {});

    EXPECT_FALSE(called);
    EXPECT_EQ(response->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(HandleNetworkAdapterPaths, UnknownAdapterReturnsNotFound)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;
    boost::system::error_code ec;

    handleNetworkAdapterPaths(
        response, "chassis0", "adapter1",
        [&called](const std::string& /*path*/) { called = true; }, ec,
        {std::string(adapterPath)});

    EXPECT_FALSE(called);
    EXPECT_EQ(response->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(response->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("NetworkAdapter", "adapter1"));
}

TEST(HandleNetworkAdapterPaths, MatchingAdapterCallsCallback)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    std::string found;
    boost::system::error_code ec;

    handleNetworkAdapterPaths(
        response, "chassis0", "adapter0",
        [&found](const std::string& path) { found = path; }, ec,
        {std::string(adapterPath)});

    EXPECT_EQ(found, adapterPath);
    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
}

TEST(HandleNetworkAdapterPathsNetworkAdapterCollection,
     IoErrorReturnsChassisNotFound)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);

    handleNetworkAdapterPathsNetworkAdapterCollection(response, "chassis0", ec,
                                                      {});

    EXPECT_EQ(response->res.result(), boost::beast::http::status::not_found);
    EXPECT_FALSE(response->res.jsonValue.contains("Members"));
    EXPECT_EQ(response->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("Chassis", "chassis0"));
}

TEST(HandleNetworkAdapterPathsNetworkAdapterCollection, ErrorSetsInternalError)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec = boost::asio::error::invalid_argument;

    handleNetworkAdapterPathsNetworkAdapterCollection(response, "chassis0", ec,
                                                      {});

    EXPECT_EQ(response->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(HandleNetworkAdapterPathsNetworkAdapterCollection, NoPathsReturnsEmpty)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleNetworkAdapterPathsNetworkAdapterCollection(response, "chassis0", ec,
                                                      {});

    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(response->res.jsonValue["Members"], nlohmann::json::array());
    EXPECT_EQ(response->res.jsonValue["Members@odata.count"], 0);
}

} // namespace
} // namespace redfish
