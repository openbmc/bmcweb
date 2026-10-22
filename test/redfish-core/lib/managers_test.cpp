// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "http_response.hpp"
#include "managers.hpp"

#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

const boost::system::error_code ioError =
    boost::system::errc::make_error_code(boost::system::errc::io_error);

void expectNoChassisLinks(const crow::Response& res)
{
    EXPECT_FALSE(res.jsonValue.contains("Links"));
}

void expectLinked(const crow::Response& res, const std::string& chassisId)
{
    const std::string chassis = "/redfish/v1/Chassis/" + chassisId;
    EXPECT_EQ(res.jsonValue["Links"]["ManagerForChassis@odata.count"], 1);
    EXPECT_EQ(res.jsonValue["Links"]["ManagerForChassis"][0]["@odata.id"],
              chassis);
    EXPECT_EQ(res.jsonValue["Links"]["ManagerInChassis"]["@odata.id"], chassis);
}

TEST(ManagersBmcChassis, BmcLookupErrorLinksNothing)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetManagerPath(asyncResp, ioError, "", {});
    expectNoChassisLinks(asyncResp->res);
}

TEST(ManagersBmcChassis, OneContainerIsLinked)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetBmcContainer(
        asyncResp,
        sdbusplus::object_path(
            "/xyz/openbmc_project/inventory/system/board/SanMiguel_SCM/BMC"),
        {}, {"/xyz/openbmc_project/inventory/system/board/SanMiguel_SCM"});
    expectLinked(asyncResp->res, "SanMiguel_SCM");
}

TEST(ManagersBmcChassis, SeveralContainersLinkNothing)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetBmcContainer(
        asyncResp,
        sdbusplus::object_path(
            "/xyz/openbmc_project/inventory/system/board/A/BMC"),
        {},
        {"/xyz/openbmc_project/inventory/system/board/A",
         "/xyz/openbmc_project/inventory/system/chassis/B"});
    expectNoChassisLinks(asyncResp->res);
}

TEST(ManagersBmcChassis, ContainerLookupErrorLinksNothing)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetBmcContainer(
        asyncResp,
        sdbusplus::object_path(
            "/xyz/openbmc_project/inventory/system/board/A/BMC"),
        ioError, {});
    expectNoChassisLinks(asyncResp->res);
}

TEST(ManagersBmcChassis, ParentLookupErrorLinksNothing)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetBmcParent(asyncResp, "A", ioError, {});
    expectNoChassisLinks(asyncResp->res);
}

TEST(ManagersBmcChassis, ParentChassisIsLinked)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    dbus::utility::MapperGetObject object{
        {"xyz.openbmc_project.EntityManager",
         {"xyz.openbmc_project.Inventory.Item.Board"}}};
    afterGetBmcParent(asyncResp, "SanMiguel_SCM", {}, object);
    expectLinked(asyncResp->res, "SanMiguel_SCM");
}

} // namespace
} // namespace redfish
