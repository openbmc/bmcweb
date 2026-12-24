// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "http_response.hpp"
#include "storage.hpp"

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

void expectStorageNotFound(const crow::Response& res)
{
    EXPECT_EQ(res.result(), boost::beast::http::status::not_found);
    const nlohmann::json& info =
        res.jsonValue["error"]["@Message.ExtendedInfo"][0];
    EXPECT_EQ(info["MessageId"], "Base.1.19.ResourceNotFound");
    EXPECT_EQ(info["MessageArgs"], nlohmann::json::array({"Storage", "bogus"}));
}

TEST(AfterSystemsStorageGetSubtree, DBusErrorReportsStorageType)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterSystemsStorageGetSubtree(
        asyncResp, "bogus",
        boost::system::errc::make_error_code(boost::system::errc::io_error),
        {});
    expectStorageNotFound(asyncResp->res);
}

TEST(AfterSystemsStorageGetSubtree, UnknownIdReportsStorageType)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/xyz/openbmc_project/inventory/storage/1", {}}};
    afterSystemsStorageGetSubtree(asyncResp, "bogus", {}, subtree);
    expectStorageNotFound(asyncResp->res);
}

TEST(AfterStorageGetSubtree, DBusErrorReportsStorageType)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterSubtree(
        asyncResp, "bogus",
        boost::system::errc::make_error_code(boost::system::errc::io_error),
        {});
    expectStorageNotFound(asyncResp->res);
}

TEST(AfterStorageGetSubtree, UnknownIdReportsStorageType)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/xyz/openbmc_project/inventory/storage/1", {}}};
    afterSubtree(asyncResp, "bogus", {}, subtree);
    expectStorageNotFound(asyncResp->res);
}

} // namespace
} // namespace redfish
