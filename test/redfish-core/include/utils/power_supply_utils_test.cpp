// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "error_messages_test_utils.hpp"
#include "http_response.hpp"
#include "utils/power_supply_utils.hpp"

#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/url.hpp>
#include <nlohmann/json.hpp>

#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace redfish::power_supply_utils
{
namespace
{

constexpr const char* containingChassisPath =
    "/xyz/openbmc_project/inventory/system/chassis/pdb";
constexpr const char* otherChassisPath =
    "/xyz/openbmc_project/inventory/system/chassis/compute";
constexpr const char* powerSupplyPath =
    "/xyz/openbmc_project/inventory/system/powersupply/psu0";

TEST(AfterGetPowerSupplyContainedBy, UriUnderContainingChassis)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    std::string uri;
    afterGetPowerSupplyContainedBy(
        response, powerSupplyPath,
        [&uri](const boost::urls::url& powerSupplyUri) {
            uri = powerSupplyUri.buffer();
        },
        {}, {containingChassisPath});
    EXPECT_EQ(uri, "/redfish/v1/Chassis/pdb/PowerSubsystem/PowerSupplies/psu0");
}

TEST(AfterGetPowerSupplyContainedBy, NoUriWithoutOneContainingChassis)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    int calls = 0;
    auto callback = [&calls](const boost::urls::url& /*powerSupplyUri*/) {
        calls++;
    };
    afterGetPowerSupplyContainedBy(response, powerSupplyPath, callback, {}, {});
    afterGetPowerSupplyContainedBy(response, powerSupplyPath, callback, {},
                                   {containingChassisPath, otherChassisPath});
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(response->res.result(), boost::beast::http::status::ok);
}

TEST(AfterGetPowerSupplyContainedBy, DBusErrorSetsInternalError)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    int calls = 0;
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);
    afterGetPowerSupplyContainedBy(
        response, powerSupplyPath,
        [&calls](const boost::urls::url& /*powerSupplyUri*/) { calls++; }, ec,
        {});
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(response->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(response->res.jsonValue, internalErrorJson());
}

} // namespace
} // namespace redfish::power_supply_utils
