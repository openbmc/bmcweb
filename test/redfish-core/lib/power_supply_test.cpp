// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "power_supply.hpp"

#include <boost/beast/http/status.hpp>
#include <nlohmann/json.hpp>

#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

TEST(AfterGetValidPowerSupplyPath, UnknownIdReportsPowerSupplyType)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/xyz/openbmc_project/inventory/system/chassis/powersupply0", {}}};
    bool called = false;
    afterGetValidPowerSupplyPath(
        asyncResp, "bogus", {}, subtree,
        [&called](const std::string&, const std::string&) { called = true; });

    EXPECT_FALSE(called);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    const nlohmann::json& info =
        asyncResp->res.jsonValue["error"]["@Message.ExtendedInfo"][0];
    EXPECT_EQ(info["MessageId"], "Base.1.19.ResourceNotFound");
    EXPECT_EQ(info["MessageArgs"],
              nlohmann::json::array({"PowerSupply", "bogus"}));
}

} // namespace
} // namespace redfish
