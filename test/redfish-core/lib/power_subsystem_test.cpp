// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages_test_utils.hpp"
#include "http_response.hpp"
#include "power_subsystem.hpp"

#include <asm-generic/errno.h>

#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

constexpr const char* chassisId = "ChassisId";
constexpr const char* validChassisPath = "ChassisPath";

void assertPowerSubsystemCollectionGet(crow::Response& res)
{
    nlohmann::json& json = res.jsonValue;
    EXPECT_EQ(json["@odata.type"], "#PowerSubsystem.v1_1_0.PowerSubsystem");
    EXPECT_EQ(json["Name"], "Power Subsystem");
    EXPECT_EQ(json["Id"], "PowerSubsystem");
    EXPECT_EQ(json["@odata.id"],
              "/redfish/v1/Chassis/ChassisId/PowerSubsystem");
    EXPECT_EQ(json["Status"]["State"], "Enabled");
    EXPECT_EQ(json["Status"]["Health"], "OK");
}

TEST(PowerSubsystemCollectionTest,
     PowerSubsystemCollectionStaticAttributesAreExpected)
{
    auto shareAsyncResp = std::make_shared<bmcweb::AsyncResp>();
    shareAsyncResp->res.setCompleteRequestHandler(
        assertPowerSubsystemCollectionGet);
    doPowerSubsystemCollection(
        shareAsyncResp, chassisId,
        std::make_optional<std::string>(validChassisPath));
}

constexpr uint32_t unknownWatts = std::numeric_limits<uint32_t>::max();

dbus::utility::DBusPropertiesMap powerCapProperties(
    std::optional<uint32_t> maxPowerCapValue, std::optional<uint32_t> powerCap,
    std::optional<bool> powerCapEnable)
{
    dbus::utility::DBusPropertiesMap properties;
    if (maxPowerCapValue)
    {
        properties.emplace_back("MaxPowerCapValue", *maxPowerCapValue);
    }
    if (powerCap)
    {
        properties.emplace_back("PowerCap", *powerCap);
    }
    if (powerCapEnable)
    {
        properties.emplace_back("PowerCapEnable", *powerCapEnable);
    }
    return properties;
}

TEST(PowerSubsystemAllocationTest, CapDisabledUsesMaxForBoth)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(asyncResp, {},
                                         powerCapProperties(2880, 1500, false));

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(asyncResp->res.jsonValue["Allocation"]["RequestedWatts"], 2880);
    EXPECT_EQ(asyncResp->res.jsonValue["Allocation"]["AllocatedWatts"], 2880);
}

TEST(PowerSubsystemAllocationTest, CapEnabledAllocatesPowerCap)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(asyncResp, {},
                                         powerCapProperties(2880, 1500, true));

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(asyncResp->res.jsonValue["Allocation"]["RequestedWatts"], 2880);
    EXPECT_EQ(asyncResp->res.jsonValue["Allocation"]["AllocatedWatts"], 1500);
}

TEST(PowerSubsystemAllocationTest, UnknownMaxOmitsRequestedAndAllocated)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(
        asyncResp, {}, powerCapProperties(unknownWatts, 1500, false));

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Allocation"));
}

TEST(PowerSubsystemAllocationTest, UnknownMaxStillAllocatesEnabledPowerCap)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(
        asyncResp, {}, powerCapProperties(unknownWatts, 1500, true));

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(
        asyncResp->res.jsonValue["Allocation"].contains("RequestedWatts"));
    EXPECT_EQ(asyncResp->res.jsonValue["Allocation"]["AllocatedWatts"], 1500);
}

TEST(PowerSubsystemAllocationTest, UnknownPowerCapOmitsAllocatedWhenEnabled)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(
        asyncResp, {}, powerCapProperties(2880, unknownWatts, true));

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(asyncResp->res.jsonValue["Allocation"]["RequestedWatts"], 2880);
    EXPECT_FALSE(
        asyncResp->res.jsonValue["Allocation"].contains("AllocatedWatts"));
}

TEST(PowerSubsystemAllocationTest, MissingPropertiesOmitAllocation)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(
        asyncResp, {},
        powerCapProperties(std::nullopt, std::nullopt, std::nullopt));

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Allocation"));
}

TEST(PowerSubsystemAllocationTest, WrongPropertyTypeIsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    const dbus::utility::DBusPropertiesMap properties = {
        {"MaxPowerCapValue", std::string("not a number")}};
    afterGetAllocationPowerCapProperties(asyncResp, {}, properties);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

TEST(PowerSubsystemAllocationTest, NoPowerCapPropertiesObjectIsNotAnError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(
        asyncResp,
        boost::system::error_code(EBADR, boost::system::generic_category()),
        {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Allocation"));
}

TEST(PowerSubsystemAllocationTest, PropertiesDbusErrorIsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapProperties(
        asyncResp,
        boost::system::errc::make_error_code(boost::system::errc::io_error),
        {});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

TEST(PowerSubsystemAllocationTest, NoPowerCapObjectIsNotAnError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapObject(asyncResp, {}, "", "");

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Allocation"));
}

TEST(PowerSubsystemAllocationTest, NoAssociationIsNotAnError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapObject(
        asyncResp,
        boost::system::error_code(EBADR, boost::system::generic_category()), "",
        "");

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Allocation"));
}

TEST(PowerSubsystemAllocationTest, ObjectLookupDbusErrorIsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterGetAllocationPowerCapObject(
        asyncResp,
        boost::system::errc::make_error_code(boost::system::errc::io_error), "",
        "");

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

} // namespace
} // namespace redfish
