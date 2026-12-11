// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "error_messages_test_utils.hpp"
#include "fan.hpp"
#include "http_response.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/linux_error.hpp>
#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

constexpr const char* fanSensorPath =
    "/xyz/openbmc_project/sensors/fan_pwm/fan0_pwm";

nlohmann::json resourceNotFoundJson(const std::string& type,
                                    const std::string& name)
{
    crow::Response res;
    messages::resourceNotFound(res, type, name);
    return res.jsonValue;
}

boost::system::error_code ioError()
{
    return boost::system::errc::make_error_code(boost::system::errc::io_error);
}

boost::system::error_code timedOut()
{
    return boost::system::errc::make_error_code(boost::system::errc::timed_out);
}

boost::system::error_code badRequestDescriptor()
{
    return boost::system::linux_error::bad_request_descriptor;
}

dbus::utility::DBusPropertiesMap fanSensorProperties(
    std::optional<uint64_t> priority)
{
    dbus::utility::DBusPropertiesMap properties = {{"Value", 50.0}};
    if (priority)
    {
        properties.emplace_back("Priority", *priority);
    }
    return properties;
}

TEST(CheckFanId, MatchingFilenameReturnsTrue)
{
    EXPECT_TRUE(
        checkFanId("/xyz/openbmc_project/inventory/system/fan0", "fan0"));
}

TEST(CheckFanId, MismatchedOrEmptyFilenameReturnsFalse)
{
    EXPECT_FALSE(
        checkFanId("/xyz/openbmc_project/inventory/system/fan0", "fan1"));
    EXPECT_FALSE(
        checkFanId("/xyz/openbmc_project/inventory/system/fan0", "FAN0"));
    EXPECT_FALSE(checkFanId("/xyz/openbmc_project/inventory/system/", ""));
    EXPECT_FALSE(checkFanId("", ""));
}

TEST(UpdateFanList, AddsMembersAndSkipsEmptyNames)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    asyncResp->res.jsonValue["Members"] = nlohmann::json::array();

    updateFanList(asyncResp, "chassis",
                  {"/xyz/openbmc_project/inventory/system/fan0",
                   "/xyz/openbmc_project/inventory/system/",
                   "/xyz/openbmc_project/inventory/system/fan1"});

    EXPECT_EQ(asyncResp->res.jsonValue, R"({
        "Members": [
            {"@odata.id": "/redfish/v1/Chassis/chassis/ThermalSubsystem/Fans/fan0"},
            {"@odata.id": "/redfish/v1/Chassis/chassis/ThermalSubsystem/Fans/fan1"}
        ],
        "Members@odata.count": 2
    })"_json);
}

TEST(DoFanCollection, MissingChassisSetsResourceNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    doFanCollection(asyncResp, "chassis", std::nullopt);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue,
              resourceNotFoundJson("Chassis", "chassis"));
}

TEST(HandleFanPath, NoMatchingFanSetsResourceNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;

    handleFanPath(
        "fan2", asyncResp,
        {"/xyz/openbmc_project/inventory/system/fan0",
         "/xyz/openbmc_project/inventory/system/fan1"},
        [&called](const std::string&, const std::string&) { called = true; });

    EXPECT_FALSE(called);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue, resourceNotFoundJson("Fan", "fan2"));
}

TEST(AddFanCommonProperties, SetsIdentityAndLinkHeader)
{
    crow::Response res;

    addFanCommonProperties(res, "chassis", "fan0");

    EXPECT_EQ(res.jsonValue, R"({
        "@odata.type": "#Fan.v1_6_0.Fan",
        "@odata.id": "/redfish/v1/Chassis/chassis/ThermalSubsystem/Fans/fan0",
        "Id": "fan0"
    })"_json);
    EXPECT_EQ(res.getHeaderValue(boost::beast::http::field::link),
              "</redfish/v1/JsonSchemas/Fan/Fan.json>; rel=describedby");
}

TEST(DoFanGet, MissingChassisSetsResourceNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    doFanGet(asyncResp, "chassis", "fan0", std::nullopt);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue,
              resourceNotFoundJson("Chassis", "chassis"));
}

TEST(HandleGetFanSensorsProperties, IgnoredErrorsLeaveResponseUntouched)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 1,
                                  ioError(), {});
    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 1,
                                  badRequestDescriptor(), {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_TRUE(asyncResp->res.jsonValue.is_null());
}

TEST(HandleGetFanSensorsProperties, OtherErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 1,
                                  timedOut(), {});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

TEST(HandleGetFanSensorsProperties, SingleSensorWithoutPrioritySetsSpeed)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 1, ec,
                                  fanSensorProperties(std::nullopt));

    EXPECT_EQ(asyncResp->res.jsonValue, R"({
        "SpeedPercent": {
            "DataSourceUri": "/redfish/v1/Chassis/chassis/Sensors/fanpwm_fan0_pwm",
            "Reading": 50.0
        }
    })"_json);
}

TEST(HandleGetFanSensorsProperties, MultipleSensorsWithoutPriorityAreSkipped)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 2, ec,
                                  fanSensorProperties(std::nullopt));

    EXPECT_TRUE(asyncResp->res.jsonValue.is_null());
}

TEST(HandleGetFanSensorsProperties, PrioritySelectsSpeedProperty)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 2, ec,
                                  fanSensorProperties(0));
    handleGetFanSensorsProperties(
        asyncResp, "chassis", "/xyz/openbmc_project/sensors/fan_pwm/fan1_pwm",
        2, ec, fanSensorProperties(1));

    EXPECT_EQ(asyncResp->res.jsonValue, R"({
        "SpeedPercent": {
            "DataSourceUri": "/redfish/v1/Chassis/chassis/Sensors/fanpwm_fan0_pwm",
            "Reading": 50.0
        },
        "SecondarySpeedPercent": {
            "DataSourceUri": "/redfish/v1/Chassis/chassis/Sensors/fanpwm_fan1_pwm",
            "Reading": 50.0
        }
    })"_json);
}

TEST(HandleGetFanSensorsProperties, InvalidPriorityIsSkipped)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 1, ec,
                                  fanSensorProperties(2));

    EXPECT_TRUE(asyncResp->res.jsonValue.is_null());
}

TEST(HandleGetFanSensorsProperties, DuplicatePriorityKeepsFirstSensor)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleGetFanSensorsProperties(asyncResp, "chassis", fanSensorPath, 2, ec,
                                  fanSensorProperties(0));
    handleGetFanSensorsProperties(
        asyncResp, "chassis", "/xyz/openbmc_project/sensors/fan_pwm/fan1_pwm",
        2, ec, fanSensorProperties(0));

    EXPECT_EQ(asyncResp->res.jsonValue["SpeedPercent"]["DataSourceUri"],
              "/redfish/v1/Chassis/chassis/Sensors/fanpwm_fan0_pwm");
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("SecondarySpeedPercent"));
}

TEST(HandleSetFanPathById, IoErrorSetsChassisNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    handleSetFanPathById(asyncResp, "chassis", "fan0", true, ioError(), {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue,
              resourceNotFoundJson("Chassis", "chassis"));
}

TEST(HandleSetFanPathById, OtherErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    handleSetFanPathById(asyncResp, "chassis", "fan0", true, timedOut(), {});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

TEST(HandleSetFanPathById, NoMatchingFanSetsFanNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    handleSetFanPathById(asyncResp, "chassis", "fan2", true, ec,
                         {"/xyz/openbmc_project/inventory/system/fan0"});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue, resourceNotFoundJson("Fan", "fan2"));
}

} // namespace
} // namespace redfish
