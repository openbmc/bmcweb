// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages_test_utils.hpp"
#include "openbmc/openbmc_managers.hpp"

#include <boost/asio/error.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

// PID and fan controllers share an interface, so the class selects the target.
TEST(FindFanObject, DistinguishesControllerClassAcrossBoards)
{
    dbus::utility::ManagedObjectType managed;
    dbus::utility::DBusInterfacesMap pid = {
        {pidConfigurationIface, {{"Class", std::string("temp")}}}};
    dbus::utility::DBusInterfacesMap fan = {
        {pidConfigurationIface, {{"Class", std::string("fan")}}}};
    managed.emplace_back(sdbusplus::object_path("/xyz/board/A/All_Fan"), pid);

    const dbus::utility::ManagedObjectType::value_type* entry = nullptr;
    EXPECT_FALSE(findFanObject(managed, "FanControllers", "All_Fan", entry));
    EXPECT_TRUE(findFanObject(managed, "FanControllers", "New", entry));
    EXPECT_EQ(entry, nullptr);

    managed.emplace_back(sdbusplus::object_path("/xyz/board/B/All_Fan"), fan);
    EXPECT_TRUE(findFanObject(managed, "FanControllers", "All_Fan", entry));
    EXPECT_EQ(entry, &managed[1]);
    EXPECT_TRUE(findFanObject(managed, "PidControllers", "All_Fan", entry));
    EXPECT_EQ(entry, managed.data());
    std::swap(managed[0], managed[1]);
    EXPECT_TRUE(findFanObject(managed, "FanControllers", "All_Fan", entry));
    EXPECT_EQ(entry, managed.data());
    EXPECT_TRUE(findFanObject(managed, "PidControllers", "All_Fan", entry));
    EXPECT_EQ(entry, &managed[1]);

    managed.emplace_back(sdbusplus::object_path("/xyz/board/C/All_Fan"), fan);
    EXPECT_FALSE(findFanObject(managed, "FanControllers", "All_Fan", entry));
    managed.back().second.front().second.clear();
    EXPECT_FALSE(findFanObject(managed, "FanControllers", "All_Fan", entry));
    managed.back().second.front().second.emplace_back("Class", true);
    EXPECT_FALSE(findFanObject(managed, "FanControllers", "All_Fan", entry));
}

// Check the target before the profile to avoid a partial update on a bad match.
TEST(SetPIDValues, RejectsWrongClassBeforeProfileChange)
{
    for (const nlohmann::json& value :
         {nlohmann::json(nullptr), nlohmann::json{{"PCoefficient", 2}}})
    {
        auto response = std::make_shared<bmcweb::AsyncResp>();
        {
            std::optional<std::string> profile = "Performance";
            SetPIDValues request(response, {}, profile);
            request.configuration.emplace_back(
                "FanControllers", nlohmann::json::object_t{{"All_Fan", value}});
            dbus::utility::DBusInterfacesMap pid = {
                {pidConfigurationIface, {{"Class", std::string("temp")}}}};
            request.managedObj.emplace_back(
                sdbusplus::object_path("/xyz/board/A/All_Fan"), std::move(pid));
        }
        EXPECT_EQ(response->res.result(),
                  boost::beast::http::status::bad_request);
        const nlohmann::json& body = response->res.jsonValue;
        const nlohmann::json::json_pointer info("/error/@Message.ExtendedInfo");
        ASSERT_TRUE(body.contains(info));
        const nlohmann::json& errors = body.at(info);
        ASSERT_TRUE(errors.is_array());
        ASSERT_EQ(errors.size(), 1U);
        const nlohmann::json& message = errors.front();
        ASSERT_TRUE(message.contains("MessageId"));
        const auto* id = message.at("MessageId").get_ptr<const std::string*>();
        ASSERT_NE(id, nullptr);
        EXPECT_TRUE(id->ends_with(".PropertyValueNotInList")) << *id;
        ASSERT_TRUE(message.contains("MessageArgs"));
        EXPECT_EQ(message.at("MessageArgs"),
                  nlohmann::json::array({R"("All_Fan")", "FanControllers"}));
    }
}

TEST(FindZoneChassis, AControllerCannotStandInForAZone)
{
    dbus::utility::ManagedObjectType managed;
    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(pidConfigurationIface,
                            dbus::utility::DBusPropertiesMap{});
    managed.emplace_back(sdbusplus::object_path("/xyz/board/Chassis0/CPU"),
                         std::move(interfaces));

    std::string chassis;
    EXPECT_FALSE(findZoneChassis(managed, "CPU", chassis));
    EXPECT_TRUE(chassis.empty());
}

TEST(FindZoneChassis, ControllerUsesBoardExposingTheZone)
{
    dbus::utility::ManagedObjectType managed;
    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(pidZoneConfigurationIface,
                            dbus::utility::DBusPropertiesMap{});
    managed.emplace_back(sdbusplus::object_path("/xyz/board/Chassis0/Zone_0"),
                         std::move(interfaces));

    std::string chassis;
    ASSERT_TRUE(findZoneChassis(managed, "Zone 0", chassis));
    EXPECT_EQ(chassis, "/xyz/board/Chassis0");

    dbus::utility::DBusInterfacesMap duplicate;
    duplicate.emplace_back(pidZoneConfigurationIface,
                           dbus::utility::DBusPropertiesMap{});
    managed.emplace_back(sdbusplus::object_path("/xyz/board/Chassis1/Zone_0"),
                         std::move(duplicate));
    EXPECT_FALSE(findZoneChassis(managed, "Zone 0", chassis));
}

TEST(AfterAsyncPopulatePid, ErrorCodeReturnsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec = boost::asio::error::host_unreachable;

    afterAsyncPopulatePid(asyncResp, "", {}, ec, {});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

TEST(AfterAsyncPopulatePid, EmptyManagedObjectsPopulatesStaticFields)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    afterAsyncPopulatePid(asyncResp, "", {"ProfileA", "ProfileB"}, {}, {});

    const nlohmann::json& fan = asyncResp->res.jsonValue["Fan"];
    EXPECT_EQ(fan["@odata.type"], "#OpenBMCManager.v1_1_0.Manager.Fan");
    EXPECT_EQ(fan["@odata.id"], "/redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan");
    EXPECT_EQ(fan["FanControllers"]["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.FanControllers");
    EXPECT_EQ(fan["PidControllers"]["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.PidControllers");
    EXPECT_EQ(fan["StepwiseControllers"]["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.StepwiseControllers");
    EXPECT_EQ(fan["FanZones"]["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.FanZones");

    std::vector<std::string> profiles =
        fan["Profile@Redfish.AllowableValues"].get<std::vector<std::string>>();
    EXPECT_EQ(profiles, (std::vector<std::string>{"ProfileA", "ProfileB"}));

    // No "Profile" key when currentProfile is empty.
    EXPECT_FALSE(fan.contains("Profile"));
}

TEST(AfterAsyncPopulatePid, CurrentProfileSetsProfileField)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    afterAsyncPopulatePid(asyncResp, "ProfileA", {"ProfileA"}, {}, {});

    EXPECT_EQ(asyncResp->res.jsonValue["Fan"]["Profile"], "ProfileA");
}

TEST(AfterAsyncPopulatePid, FanControllerEntryIsPopulated)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyFan");
    props.emplace_back("Class", "fan");
    props.emplace_back("PCoefficient", 1.5);
    props.emplace_back("OutLimitMax", 100.0);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/fan0"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& fans =
        asyncResp->res.jsonValue["Fan"]["FanControllers"];
    ASSERT_TRUE(fans.contains("MyFan"));
    EXPECT_EQ(fans["MyFan"]["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.FanController");
    EXPECT_EQ(fans["MyFan"]["@odata.id"],
              "/redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan/FanControllers/MyFan");
    EXPECT_DOUBLE_EQ(fans["MyFan"]["PCoefficient"].get<double>(), 1.5);
    EXPECT_DOUBLE_EQ(fans["MyFan"]["OutLimitMax"].get<double>(), 100.0);
    EXPECT_FALSE(
        asyncResp->res.jsonValue["Fan"]["PidControllers"].contains("MyFan"));
}

TEST(AfterAsyncPopulatePid, PidControllerEntryIsPopulated)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyPid");
    props.emplace_back("Class", "temperature");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/pid0"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& pids =
        asyncResp->res.jsonValue["Fan"]["PidControllers"];
    ASSERT_TRUE(pids.contains("MyPid"));
    EXPECT_EQ(pids["MyPid"]["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.PidController");
    EXPECT_EQ(pids["MyPid"]["@odata.id"],
              "/redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan/PidControllers/MyPid");
}

TEST(AfterAsyncPopulatePid, StepwiseControllerStepsAssembled)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyStep");
    props.emplace_back("Class", "Ceiling");
    props.emplace_back("Reading", std::vector<double>{20.0, 30.0, 40.0});
    props.emplace_back("Output", std::vector<double>{10.0, 50.0, 80.0});
    props.emplace_back("PositiveHysteresis", 1.0);
    props.emplace_back("NegativeHysteresis", 2.0);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Stepwise",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/step0"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& step =
        asyncResp->res.jsonValue["Fan"]["StepwiseControllers"]["MyStep"];
    EXPECT_EQ(step["@odata.type"],
              "#OpenBMCManager.v1_1_0.Manager.StepwiseController");
    EXPECT_EQ(step["Direction"], "Ceiling");
    EXPECT_DOUBLE_EQ(step["PositiveHysteresis"].get<double>(), 1.0);
    EXPECT_DOUBLE_EQ(step["NegativeHysteresis"].get<double>(), 2.0);

    const nlohmann::json& steps = step["Steps"];
    ASSERT_TRUE(steps.is_array());
    ASSERT_EQ(steps.size(), 3U);
    EXPECT_DOUBLE_EQ(steps[0]["Target"].get<double>(), 20.0);
    EXPECT_DOUBLE_EQ(steps[0]["Output"].get<double>(), 10.0);
    EXPECT_DOUBLE_EQ(steps[2]["Target"].get<double>(), 40.0);
    EXPECT_DOUBLE_EQ(steps[2]["Output"].get<double>(), 80.0);
}

TEST(AfterAsyncPopulatePid, FanZoneIsPopulatedWithDoubles)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "Zone0");
    props.emplace_back("MinThermalOutput", 25.0);
    props.emplace_back("FailSafePercent", 75.0);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid.Zone",
                            std::move(props));

    dbus::utility::DBusInterfacesMap chassisIfaces;
    chassisIfaces.emplace_back("xyz.openbmc_project.Inventory.Item.Chassis",
                               dbus::utility::DBusPropertiesMap{});

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/chassis/MyChassis"),
                         std::move(chassisIfaces));
    managed.emplace_back(sdbusplus::object_path("/xyz/chassis/MyChassis/Zone0"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& zone =
        asyncResp->res.jsonValue["Fan"]["FanZones"]["Zone0"];
    EXPECT_EQ(zone["@odata.type"], "#OpenBMCManager.v1_1_0.Manager.FanZone");
    EXPECT_EQ(zone["Chassis"]["@odata.id"], "/redfish/v1/Chassis/MyChassis");
    EXPECT_EQ(zone["@odata.id"],
              "/redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan/FanZones/Zone0");
    EXPECT_DOUBLE_EQ(zone["MinThermalOutput"].get<double>(), 25.0);
    EXPECT_DOUBLE_EQ(zone["FailSafePercent"].get<double>(), 75.0);
}

TEST(AfterAsyncPopulatePid, FanZoneWithNoChassisMatchHasNoChassis)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "Zone0");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid.Zone",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    // No chassis interface in managed objects -> Chassis key is not populated.
    managed.emplace_back(sdbusplus::object_path("/xyz/zone0"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& zone =
        asyncResp->res.jsonValue["Fan"]["FanZones"]["Zone0"];
    EXPECT_FALSE(zone.contains("Chassis"));
}

TEST(AfterAsyncPopulatePid, UnknownInterfacesAreIgnored)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "Other");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.SomethingElse",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/x"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(
        asyncResp->res.jsonValue["Fan"]["PidControllers"].contains("Other"));
    EXPECT_FALSE(
        asyncResp->res.jsonValue["Fan"]["FanControllers"].contains("Other"));
}

TEST(AfterAsyncPopulatePid, BadNameTypeReturnsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", 42);
    props.emplace_back("Class", "fan");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterAsyncPopulatePid, BadProfilesTypeReturnsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyPid");
    props.emplace_back("Profiles", "not-a-list");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "ProfileA", {"ProfileA"}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterAsyncPopulatePid, MissingClassOnPidReturnsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyPid");
    // No "Class" property at all.

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterAsyncPopulatePid, MissingClassOnStepwiseReturnsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyStep");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Stepwise",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/s"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterAsyncPopulatePid, SetPointOffsetTranslatesKnownValues)
{
    struct Translation
    {
        std::string dbus;
        std::string redfish;
    };

    const auto translations = std::to_array<Translation>(
        {{"WarningHigh", "UpperThresholdNonCritical"},
         {"WarningLow", "LowerThresholdNonCritical"},
         {"CriticalHigh", "UpperThresholdCritical"},
         {"CriticalLow", "LowerThresholdCritical"}});

    for (const auto& t : translations)
    {
        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

        dbus::utility::DBusPropertiesMap props;
        props.emplace_back("Name", "MyPid");
        props.emplace_back("Class", "temperature");
        props.emplace_back("SetPointOffset", t.dbus);

        dbus::utility::DBusInterfacesMap interfaces;
        interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                                std::move(props));

        dbus::utility::ManagedObjectType managed;
        managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                             std::move(interfaces));

        afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

        EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok)
            << "dbus value: " << t.dbus;
        EXPECT_EQ(asyncResp->res.jsonValue["Fan"]["PidControllers"]["MyPid"]
                                          ["SetPointOffset"],
                  t.redfish);
    }
}

TEST(AfterAsyncPopulatePid, SetPointOffsetUnknownValueReturnsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyPid");
    props.emplace_back("Class", "temperature");
    props.emplace_back("SetPointOffset", "NotARealValue");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterAsyncPopulatePid, StepwiseReadingOutputSizeMismatchReturnsError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyStep");
    props.emplace_back("Class", "Ceiling");
    props.emplace_back("Reading", std::vector<double>{1.0, 2.0});
    props.emplace_back("Output", std::vector<double>{10.0, 20.0, 30.0});

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Stepwise",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/s"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(AfterAsyncPopulatePid, PidZonesReferenceUsesFanZonesUrl)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyPid");
    props.emplace_back("Class", "temperature");
    props.emplace_back("Zones", std::vector<std::string>{"Zone0", "Zone1"});

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& zones =
        asyncResp->res.jsonValue["Fan"]["PidControllers"]["MyPid"]["Zones"];
    ASSERT_TRUE(zones.is_array());
    ASSERT_EQ(zones.size(), 2U);
    EXPECT_EQ(zones[0]["@odata.id"],
              "/redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan/FanZones/Zone0");
    EXPECT_EQ(zones[1]["@odata.id"],
              "/redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan/FanZones/Zone1");
}

TEST(AfterAsyncPopulatePid, InputsAndOutputsArePassedThrough)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Name", "MyPid");
    props.emplace_back("Class", "temperature");
    props.emplace_back("Inputs",
                       std::vector<std::string>{"Sensor1", "Sensor2"});
    props.emplace_back("Outputs", std::vector<std::string>{"FanOut1"});

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back("xyz.openbmc_project.Configuration.Pid",
                            std::move(props));

    dbus::utility::ManagedObjectType managed;
    managed.emplace_back(sdbusplus::object_path("/xyz/p"),
                         std::move(interfaces));

    afterAsyncPopulatePid(asyncResp, "", {}, {}, managed);

    const nlohmann::json& pid =
        asyncResp->res.jsonValue["Fan"]["PidControllers"]["MyPid"];
    EXPECT_EQ(pid["Inputs"], (std::vector<std::string>{"Sensor1", "Sensor2"}));
    EXPECT_EQ(pid["Outputs"], (std::vector<std::string>{"FanOut1"}));
}

} // namespace
} // namespace redfish
