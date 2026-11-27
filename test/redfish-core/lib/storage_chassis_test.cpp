// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "http_response.hpp"
#include "storage_chassis.hpp"

#include <boost/asio/error.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <memory>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

TEST(AfterChassisDriveCollectionSubtreeGet, UnknownChassisReturnsNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/xyz/openbmc_project/inventory/system/chassis0",
         {{"xyz.openbmc_project.Inventory.Manager",
           {"xyz.openbmc_project.Inventory.Item.Chassis"}}}}};

    afterChassisDriveCollectionSubtreeGet(asyncResp, "chassis1", ec, subtree);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue.size(), 1);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("Chassis", "chassis1"));
}

TEST(AfterChassisDriveCollectionSubtreeGet, HostUnreachableReturnsNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec = boost::system::errc::make_error_code(
        boost::system::errc::host_unreachable);

    afterChassisDriveCollectionSubtreeGet(asyncResp, "chassis1", ec, {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("Chassis", "chassis1"));
}

TEST(AfterChassisDriveCollectionSubtreeGet, IoErrorReturnsNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);

    afterChassisDriveCollectionSubtreeGet(asyncResp, "chassis1", ec, {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("Chassis", "chassis1"));
}

TEST(AfterChassisDriveCollectionSubtreeGet, ErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec = boost::asio::error::invalid_argument;

    afterChassisDriveCollectionSubtreeGet(asyncResp, "chassis1", ec, {});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

} // namespace
} // namespace redfish
