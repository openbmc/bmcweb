// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "dbus_utility.hpp"
#include "generated/enums/resource.hpp"
#include "sensors.hpp"
#include "utils/sensor_utils.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <utility>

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

// A dbus-sensors object as GetManagedObjects returns it: interfaces in
// D-Bus name order, so OperationalStatus comes after Availability.
dbus::utility::DBusInterfacesMap dbusSensorsObject(double value, bool available)
{
    dbus::utility::DBusInterfacesMap interfaces;
    interfaces.emplace_back(
        "xyz.openbmc_project.Sensor.Value",
        dbus::utility::DBusPropertiesMap{
            {"Value", value}, {"MaxValue", 255.0}, {"MinValue", -128.0}});
    interfaces.emplace_back(
        "xyz.openbmc_project.State.Decorator.Availability",
        dbus::utility::DBusPropertiesMap{{"Available", available}});
    interfaces.emplace_back(
        "xyz.openbmc_project.State.Decorator.OperationalStatus",
        dbus::utility::DBusPropertiesMap{{"Functional", true}});
    return interfaces;
}

TEST(ObjectInterfacesToJson, UnavailableSensorIsUnavailableOffline)
{
    nlohmann::json sensorJson;
    objectInterfacesToJson(
        "DIMM_A2_TEMP_C", "temperature",
        sensor_utils::ChassisSubNode::sensorsNode,
        dbusSensorsObject(std::numeric_limits<double>::quiet_NaN(), false),
        sensorJson, nullptr);

    EXPECT_EQ(sensorJson["Status"]["State"],
              resource::State::UnavailableOffline);
    EXPECT_TRUE(sensorJson["Reading"].is_null());
}

TEST(ObjectInterfacesToJson, AvailableSensorIsEnabledWithReading)
{
    nlohmann::json sensorJson;
    objectInterfacesToJson("DIMM_A0_TEMP_C", "temperature",
                           sensor_utils::ChassisSubNode::sensorsNode,
                           dbusSensorsObject(28.25, true), sensorJson, nullptr);

    EXPECT_EQ(sensorJson["Status"]["State"], resource::State::Enabled);
    EXPECT_EQ(sensorJson["Reading"], 28.25);
}

TEST(ObjectInterfacesToJson, UnavailableSensorWithValueKeepsReading)
{
    nlohmann::json sensorJson;
    objectInterfacesToJson("DIMM_A2_TEMP_C", "temperature",
                           sensor_utils::ChassisSubNode::sensorsNode,
                           dbusSensorsObject(31.5, false), sensorJson, nullptr);

    EXPECT_EQ(sensorJson["Status"]["State"],
              resource::State::UnavailableOffline);
    EXPECT_EQ(sensorJson["Reading"], 31.5);
}

TEST(ObjectInterfacesToJson, UnavailableSensorWithPresentInventoryItem)
{
    InventoryItem item(powerSupplyPath);
    item.isPresent = true;

    nlohmann::json sensorJson;
    objectInterfacesToJson(
        "PSU0_TEMP_C", "temperature", sensor_utils::ChassisSubNode::sensorsNode,
        dbusSensorsObject(std::numeric_limits<double>::quiet_NaN(), false),
        sensorJson, &item);

    EXPECT_EQ(sensorJson["Status"]["State"],
              resource::State::UnavailableOffline);
}

TEST(ObjectInterfacesToJson, AbsentInventoryItemWinsOverAvailability)
{
    InventoryItem item(powerSupplyPath);
    item.isPresent = false;

    nlohmann::json sensorJson;
    objectInterfacesToJson(
        "PSU0_TEMP_C", "temperature", sensor_utils::ChassisSubNode::sensorsNode,
        dbusSensorsObject(std::numeric_limits<double>::quiet_NaN(), false),
        sensorJson, &item);

    EXPECT_EQ(sensorJson["Status"]["State"], resource::State::Absent);
}

TEST(ObjectInterfacesToJson, ThermalNodeUnavailableSensor)
{
    nlohmann::json sensorJson;
    objectInterfacesToJson(
        "DIMM_A2_TEMP_C", "temperature",
        sensor_utils::ChassisSubNode::thermalNode,
        dbusSensorsObject(std::numeric_limits<double>::quiet_NaN(), false),
        sensorJson, nullptr);

    EXPECT_EQ(sensorJson["@odata.type"], "#Thermal.v1_3_0.Temperature");
    EXPECT_EQ(sensorJson["Name"], "DIMM A2 TEMP C");
    EXPECT_EQ(sensorJson["Status"]["State"],
              resource::State::UnavailableOffline);
    EXPECT_TRUE(sensorJson["ReadingCelsius"].is_null());
}

TEST(ObjectInterfacesToJson, ThermalNodeAvailableSensor)
{
    nlohmann::json sensorJson;
    objectInterfacesToJson("DIMM_A0_TEMP_C", "temperature",
                           sensor_utils::ChassisSubNode::thermalNode,
                           dbusSensorsObject(28.25, true), sensorJson, nullptr);

    EXPECT_EQ(sensorJson["Status"]["State"], resource::State::Enabled);
    EXPECT_EQ(sensorJson["ReadingCelsius"], 28.25);
}

} // namespace
} // namespace redfish
