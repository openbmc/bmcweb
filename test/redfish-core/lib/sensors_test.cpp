// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "app.hpp"
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "http_body.hpp"
#include "http_request.hpp"
#include "http_response.hpp"
#include "sensors.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

const std::string powerSupplyPath =
    "/xyz/openbmc_project/inventory/powersupply0";
const std::string itemIface = "xyz.openbmc_project.Inventory.Item";
const std::string powerSupplyIface =
    "xyz.openbmc_project.Inventory.Item.PowerSupply";
const std::string assetIface = "xyz.openbmc_project.Inventory.Decorator.Asset";
const std::string statusIface =
    "xyz.openbmc_project.State.Decorator.OperationalStatus";
const std::string stateEnabled =
    "xyz.openbmc_project.State.Decorator.OperationalStatus.StateType.Enabled";

void expectUnmodified(const InventoryItem& item)
{
    EXPECT_EQ(item.objectPath, powerSupplyPath);
    EXPECT_EQ(item.name, "powersupply0");
    EXPECT_TRUE(item.isPresent);
    EXPECT_TRUE(item.isFunctional);
    EXPECT_FALSE(item.isPowerSupply);
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, -1);
    EXPECT_TRUE(item.manufacturer.empty());
    EXPECT_TRUE(item.model.empty());
    EXPECT_TRUE(item.partNumber.empty());
    EXPECT_TRUE(item.serialNumber.empty());
    EXPECT_TRUE(item.sensors.empty());
}

TEST(StoreInventoryItemData, EmptyInterfacesMapWritesNothing)
{
    InventoryItem item(powerSupplyPath);
    dbus::utility::DBusInterfacesMap interfaces;

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, UnknownInterfacesWriteNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("FieldReplaceable", true);

    dbus::utility::DBusPropertiesMap lowercaseProps;
    lowercaseProps.emplace_back("Present", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(
        "xyz.openbmc_project.Inventory.Decorator.Replaceable",
        std::move(props));
    interfaces.emplace_back("xyz.openbmc_project.inventory.item",
                            std::move(lowercaseProps));

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, ItemPresentFalseClearsIsPresent)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Present", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_FALSE(item.isPresent);
    EXPECT_TRUE(item.isFunctional);
    EXPECT_FALSE(item.isPowerSupply);
    EXPECT_TRUE(item.manufacturer.empty());
    EXPECT_TRUE(item.model.empty());
    EXPECT_TRUE(item.partNumber.empty());
    EXPECT_TRUE(item.serialNumber.empty());
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, -1);
}

TEST(StoreInventoryItemData, ItemPresentTrueRestoresIsPresent)
{
    InventoryItem item(powerSupplyPath);
    item.isPresent = false;

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Present", true);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_TRUE(item.isPresent);
}

TEST(StoreInventoryItemData, ItemUnknownPropertyWritesNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("PrettyName", "Power Supply 0");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, ItemWithoutPropertiesWritesNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, dbus::utility::DBusPropertiesMap{});

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, PowerSupplyInterfaceWithoutPropertiesSetsFlag)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(powerSupplyIface,
                            dbus::utility::DBusPropertiesMap{});

    storeInventoryItemData(item, interfaces);

    EXPECT_TRUE(item.isPowerSupply);
    EXPECT_TRUE(item.isPresent);
    EXPECT_TRUE(item.isFunctional);
    EXPECT_TRUE(item.manufacturer.empty());
    EXPECT_TRUE(item.model.empty());
    EXPECT_TRUE(item.partNumber.empty());
    EXPECT_TRUE(item.serialNumber.empty());
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, -1);
}

TEST(StoreInventoryItemData, PowerSupplyInterfaceDoesNotMatchItemInterface)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Present", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(powerSupplyIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_TRUE(item.isPowerSupply);
    EXPECT_TRUE(item.isPresent);
}

TEST(StoreInventoryItemData, AssetPropertiesAreStored)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Manufacturer", "Acme");
    props.emplace_back("Model", "PS-1000");
    props.emplace_back("SerialNumber", "SN123");
    props.emplace_back("PartNumber", "PN456");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(assetIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_EQ(item.manufacturer, "Acme");
    EXPECT_EQ(item.model, "PS-1000");
    EXPECT_EQ(item.serialNumber, "SN123");
    EXPECT_EQ(item.partNumber, "PN456");
    EXPECT_TRUE(item.isPresent);
    EXPECT_TRUE(item.isFunctional);
    EXPECT_FALSE(item.isPowerSupply);
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, -1);
    EXPECT_TRUE(item.sensors.empty());
}

TEST(StoreInventoryItemData, AssetUnknownPropertiesWriteNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("BuildDate", "2020-01-01");
    props.emplace_back("SparePartNumber", "SP1");
    props.emplace_back("SubModel", "SM1");

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(assetIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, AssetWithoutPropertiesWritesNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(assetIface, dbus::utility::DBusPropertiesMap{});

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, OperationalStatusFunctionalFalseClearsIsFunctional)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Functional", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(statusIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_FALSE(item.isFunctional);
    EXPECT_TRUE(item.isPresent);
    EXPECT_FALSE(item.isPowerSupply);
    EXPECT_TRUE(item.manufacturer.empty());
    EXPECT_TRUE(item.model.empty());
    EXPECT_TRUE(item.partNumber.empty());
    EXPECT_TRUE(item.serialNumber.empty());
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, -1);
}

TEST(StoreInventoryItemData,
     OperationalStatusFunctionalTrueRestoresIsFunctional)
{
    InventoryItem item(powerSupplyPath);
    item.isFunctional = false;

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Functional", true);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(statusIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_TRUE(item.isFunctional);
}

TEST(StoreInventoryItemData, OperationalStatusUnknownPropertyWritesNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("State", stateEnabled);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(statusIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, FullPayloadSetsEveryWritableField)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap itemProps;
    itemProps.emplace_back("Present", false);

    dbus::utility::DBusPropertiesMap assetProps;
    assetProps.emplace_back("Manufacturer", "Acme");
    assetProps.emplace_back("Model", "PS-1000");
    assetProps.emplace_back("SerialNumber", "SN123");
    assetProps.emplace_back("PartNumber", "PN456");

    dbus::utility::DBusPropertiesMap statusProps;
    statusProps.emplace_back("Functional", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, std::move(itemProps));
    interfaces.emplace_back(powerSupplyIface,
                            dbus::utility::DBusPropertiesMap{});
    interfaces.emplace_back(assetIface, std::move(assetProps));
    interfaces.emplace_back(statusIface, std::move(statusProps));

    storeInventoryItemData(item, interfaces);

    EXPECT_EQ(item.objectPath, powerSupplyPath);
    EXPECT_EQ(item.name, "powersupply0");
    EXPECT_FALSE(item.isPresent);
    EXPECT_FALSE(item.isFunctional);
    EXPECT_TRUE(item.isPowerSupply);
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, -1);
    EXPECT_EQ(item.manufacturer, "Acme");
    EXPECT_EQ(item.model, "PS-1000");
    EXPECT_EQ(item.partNumber, "PN456");
    EXPECT_EQ(item.serialNumber, "SN123");
    EXPECT_TRUE(item.sensors.empty());
}

TEST(StoreInventoryItemData, WrongTypesWriteNothing)
{
    InventoryItem item(powerSupplyPath);

    dbus::utility::DBusPropertiesMap itemProps;
    itemProps.emplace_back("Present", std::string("wrong type"));

    dbus::utility::DBusPropertiesMap assetProps;
    assetProps.emplace_back("Manufacturer", true);
    assetProps.emplace_back("Model", uint64_t{1});
    assetProps.emplace_back("SerialNumber", false);
    assetProps.emplace_back("PartNumber", uint32_t{1});

    dbus::utility::DBusPropertiesMap statusProps;
    statusProps.emplace_back("Functional", std::string("wrong type"));

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, std::move(itemProps));
    interfaces.emplace_back(assetIface, std::move(assetProps));
    interfaces.emplace_back(statusIface, std::move(statusProps));

    storeInventoryItemData(item, interfaces);

    expectUnmodified(item);
}

TEST(StoreInventoryItemData, AbsentInterfacesLeavePreviousValues)
{
    InventoryItem item(powerSupplyPath);
    item.isPowerSupply = true;
    item.isPresent = false;
    item.manufacturer = "Acme";
    item.model = "PS-1000";
    item.serialNumber = "SN123";
    item.partNumber = "PN456";

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Functional", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(statusIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_FALSE(item.isFunctional);
    EXPECT_TRUE(item.isPowerSupply);
    EXPECT_FALSE(item.isPresent);
    EXPECT_EQ(item.manufacturer, "Acme");
    EXPECT_EQ(item.model, "PS-1000");
    EXPECT_EQ(item.serialNumber, "SN123");
    EXPECT_EQ(item.partNumber, "PN456");
}

TEST(StoreInventoryItemData, SensorsAndEfficiencyAreNeverWritten)
{
    InventoryItem item(powerSupplyPath);
    item.sensors.emplace("/xyz/openbmc_project/sensors/voltage/ps0_vout");
    item.powerSupplyEfficiencyPercent = 90;

    dbus::utility::DBusPropertiesMap props;
    props.emplace_back("Present", false);

    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(itemIface, std::move(props));

    storeInventoryItemData(item, interfaces);

    EXPECT_FALSE(item.isPresent);
    EXPECT_EQ(item.powerSupplyEfficiencyPercent, 90);
    EXPECT_EQ(item.sensors.size(), 1U);
    EXPECT_TRUE(
        item.sensors.contains("/xyz/openbmc_project/sensors/voltage/ps0_vout"));
    EXPECT_EQ(item.objectPath, powerSupplyPath);
    EXPECT_EQ(item.name, "powersupply0");
}

} // namespace

namespace sensors
{
namespace
{

constexpr const char* chassisId = "ChassisId";
constexpr const char* sensorId = "voltage_Sensor0";
constexpr const char* sensorPath =
    "/xyz/openbmc_project/sensors/voltage/Sensor0";

crow::Request makePatch(std::string_view body)
{
    boost::beast::http::request<bmcweb::HttpBody> request{
        boost::beast::http::verb::patch,
        "/redfish/v1/Chassis/ChassisId/Sensors/voltage_Sensor0", 11};
    request.set(boost::beast::http::field::content_type, "application/json");
    request.body().str() = body;
    std::error_code ec;
    return {std::move(request), ec};
}

std::string errorMessage(const std::shared_ptr<bmcweb::AsyncResp>& response)
{
    return response->res.jsonValue["error"]["message"].get<std::string>();
}

TEST(HandleSensorPatch, APropertyOtherThanReadingIsUnknown)
{
    crow::App app;
    auto response = std::make_shared<bmcweb::AsyncResp>();
    crow::Request request = makePatch(
        R"({"Thresholds":{"LowerCaution":{"Activation":"Increasing","Reading":1.0}}})");

    handleSensorPatch(app, request, response, chassisId, sensorId);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(
        errorMessage(response),
        "The property Activation is not in the list of valid properties for the resource.");
}

TEST(HandleSensorPatch, AThresholdWithoutReadingIsRefused)
{
    crow::App app;
    auto response = std::make_shared<bmcweb::AsyncResp>();
    crow::Request request = makePatch(R"({"Thresholds":{"LowerCaution":{}}})");

    handleSensorPatch(app, request, response, chassisId, sensorId);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(
        errorMessage(response),
        "The property Reading is a required property and must be included in the request.");
}

TEST(HandleSensorPatch, AnUnknownThresholdIsRefused)
{
    crow::App app;
    auto response = std::make_shared<bmcweb::AsyncResp>();
    crow::Request request =
        makePatch(R"({"Thresholds":{"Bogus":{"Reading":1.0}}})");

    handleSensorPatch(app, request, response, chassisId, sensorId);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(
        errorMessage(response),
        "The property Thresholds/Bogus is not in the list of valid properties for the resource.");
}

TEST(HandleSensorPatch, TheFatalThresholdsResolve)
{
    crow::App app;
    auto response = std::make_shared<bmcweb::AsyncResp>();
    crow::Request request = makePatch(
        R"({"Thresholds":{"UpperFatal":{"Reading":1.0},"ZBogus":{"Reading":1.0}}})");

    handleSensorPatch(app, request, response, chassisId, sensorId);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(
        errorMessage(response),
        "The property Thresholds/ZBogus is not in the list of valid properties for the resource.");
}

TEST(HandleSensorPatch, AMalformedSensorIdIsNotFound)
{
    crow::App app;
    auto response = std::make_shared<bmcweb::AsyncResp>();
    crow::Request request =
        makePatch(R"({"Thresholds":{"LowerCaution":{"Reading":1.0}}})");

    handleSensorPatch(app, request, response, chassisId, "novoltage");

    EXPECT_EQ(response->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(
        errorMessage(response),
        "The requested resource of type Sensor named 'novoltage' was not found.");
}

TEST(SetSensorThresholds, AnUnreachableSensorIsNotFound)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    std::vector<ThresholdWrite> thresholds;

    setSensorThresholds(response, sensorId, sdbusplus::object_path(sensorPath),
                        thresholds, ec, {});

    EXPECT_EQ(response->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(
        errorMessage(response),
        "The requested resource of type Sensor named 'voltage_Sensor0' was not found.");
}

TEST(SetSensorThresholds, ADbusErrorIsInternalFailure)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::timed_out);
    std::vector<ThresholdWrite> thresholds;

    setSensorThresholds(response, sensorId, sdbusplus::object_path(sensorPath),
                        thresholds, ec, {});

    EXPECT_EQ(response->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(SetSensorThresholds, AMissingThresholdInterfaceWritesNothing)
{
    auto response = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    std::vector<ThresholdWrite> thresholds{
        {"LowerCaution", "xyz.openbmc_project.Sensor.Threshold.Warning",
         "WarningLow", 1.0},
        {"UpperFatal", "xyz.openbmc_project.Sensor.Threshold.HardShutdown",
         "HardShutdownHigh", 2.0}};
    ::dbus::utility::MapperGetObject object{
        {"xyz.openbmc_project.Sensors",
         {"xyz.openbmc_project.Sensor.Value",
          "xyz.openbmc_project.Sensor.Threshold.Warning"}}};

    setSensorThresholds(response, sensorId, sdbusplus::object_path(sensorPath),
                        thresholds, ec, object);

    EXPECT_EQ(response->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(
        errorMessage(response),
        "The property Thresholds/UpperFatal is not in the list of valid properties for the resource.");
}

} // namespace
} // namespace sensors
} // namespace redfish
