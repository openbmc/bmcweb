// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "error_messages_test_utils.hpp"
#include "http_response.hpp"
#include "power_supply.hpp"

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

constexpr const char* containingChassisId = "pdb";
constexpr const char* containingChassisPath =
    "/xyz/openbmc_project/inventory/system/chassis/pdb";
constexpr const char* poweredChassisPath =
    "/xyz/openbmc_project/inventory/system/chassis/compute";

TEST(AfterGetPowerSupplyPowering, ListsOtherChassis)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    afterGetPowerSupplyPowering(response, containingChassisId, {},
                                {poweredChassisPath});
    nlohmann::json& links = response->res.jsonValue["Links"];
    ASSERT_EQ(links["PoweringChassis"].size(), 1);
    EXPECT_EQ(links["PoweringChassis"][0]["@odata.id"],
              "/redfish/v1/Chassis/compute");
    EXPECT_EQ(links["PoweringChassis@odata.count"], 1);
}

TEST(AfterGetPowerSupplyPowering, ListsContainingChassisWithOthers)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    afterGetPowerSupplyPowering(response, containingChassisId, {},
                                {containingChassisPath, poweredChassisPath});
    nlohmann::json& links = response->res.jsonValue["Links"];
    ASSERT_EQ(links["PoweringChassis"].size(), 2);
    EXPECT_EQ(links["PoweringChassis"][0]["@odata.id"],
              "/redfish/v1/Chassis/pdb");
    EXPECT_EQ(links["PoweringChassis"][1]["@odata.id"],
              "/redfish/v1/Chassis/compute");
    EXPECT_EQ(links["PoweringChassis@odata.count"], 2);
}

TEST(AfterGetPowerSupplyPowering, OmittedWhenPoweringOnlyContainingChassis)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    afterGetPowerSupplyPowering(response, containingChassisId, {},
                                {containingChassisPath});
    EXPECT_FALSE(response->res.jsonValue.contains("Links"));
}

TEST(AfterGetPowerSupplyPowering, OmittedWhenOnlyContainingChassisHasId)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    afterGetPowerSupplyPowering(response, containingChassisId, {},
                                {containingChassisPath, "/"});
    EXPECT_FALSE(response->res.jsonValue.contains("Links"));
}

TEST(AfterGetPowerSupplyPowering, DBusErrorSetsInternalError)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);
    afterGetPowerSupplyPowering(response, containingChassisId, ec, {});
    EXPECT_EQ(response->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(response->res.jsonValue, internalErrorJson());
}

} // namespace
} // namespace redfish
