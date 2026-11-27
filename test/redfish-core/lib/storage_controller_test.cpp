// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "http_response.hpp"
#include "storage_controller.hpp"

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

const dbus::utility::MapperGetSubTreeResponse controllerSubtree = {
    {"/xyz/openbmc_project/inventory/storage/controller0",
     {{"xyz.openbmc_project.Inventory.Manager",
       {"xyz.openbmc_project.Inventory.Item.StorageController"}}}}};

TEST(GetStorageControllerHandler, UnknownControllerReturnsNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    getStorageControllerHandler(asyncResp, "controller1", ec,
                                controllerSubtree);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue.size(), 1);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("StorageController", "controller1"));
}

TEST(GetStorageControllerHandler, EmptyFilenameIsSkipped)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/",
         {{"xyz.openbmc_project.Inventory.Manager",
           {"xyz.openbmc_project.Inventory.Item.StorageController"}}}},
        controllerSubtree.front()};

    getStorageControllerHandler(asyncResp, "controller1", ec, subtree);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["@Message.ExtendedInfo"][0],
              messages::resourceNotFound("StorageController", "controller1"));
}

TEST(GetStorageControllerHandler, NoControllerReturnsNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    getStorageControllerHandler(asyncResp, "controller0", ec, {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
}

TEST(GetStorageControllerHandler, IoErrorReturnsNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);

    getStorageControllerHandler(asyncResp, "controller0", ec, {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
}

TEST(GetStorageControllerHandler, ErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec = boost::asio::error::invalid_argument;

    getStorageControllerHandler(asyncResp, "controller0", ec, {});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

} // namespace
} // namespace redfish
