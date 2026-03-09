// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "generated/enums/pcie_device.hpp"
#include "generated/enums/pcie_function.hpp"
#include "generated/enums/pcie_slots.hpp"
#include "utils/pcie_util.hpp"

#include <optional>

#include <gtest/gtest.h>

namespace redfish::pcie_util
{
namespace
{

TEST(DbusSlotTypeToRf, MapsEveryKnownSlotType)
{
    EXPECT_EQ(
        dbusSlotTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.FullLength"),
        pcie_slots::SlotTypes::FullLength);
    EXPECT_EQ(
        dbusSlotTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.HalfLength"),
        pcie_slots::SlotTypes::HalfLength);
    EXPECT_EQ(
        dbusSlotTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.LowProfile"),
        pcie_slots::SlotTypes::LowProfile);
    EXPECT_EQ(dbusSlotTypeToRf(
                  "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.Mini"),
              pcie_slots::SlotTypes::Mini);
    EXPECT_EQ(dbusSlotTypeToRf(
                  "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.M_2"),
              pcie_slots::SlotTypes::M2);
    EXPECT_EQ(dbusSlotTypeToRf(
                  "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.OEM"),
              pcie_slots::SlotTypes::OEM);
    EXPECT_EQ(
        dbusSlotTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.OCP3Small"),
        pcie_slots::SlotTypes::OCP3Small);
    EXPECT_EQ(
        dbusSlotTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.OCP3Large"),
        pcie_slots::SlotTypes::OCP3Large);
    EXPECT_EQ(dbusSlotTypeToRf(
                  "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.U_2"),
              pcie_slots::SlotTypes::U2);
}

TEST(DbusSlotTypeToRf, UnknownIsNullopt)
{
    EXPECT_EQ(
        dbusSlotTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.SlotTypes.Unknown"),
        std::nullopt);
}

TEST(DbusSlotTypeToRf, UnrecognizedIsInvalid)
{
    EXPECT_EQ(dbusSlotTypeToRf("NotASlotType"), pcie_slots::SlotTypes::Invalid);
    EXPECT_EQ(dbusSlotTypeToRf(""), pcie_slots::SlotTypes::Invalid);
}

TEST(RedfishPcieGenerationFromDbus, MapsEveryKnownGeneration)
{
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Gen1"),
        pcie_device::PCIeTypes::Gen1);
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Gen2"),
        pcie_device::PCIeTypes::Gen2);
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Gen3"),
        pcie_device::PCIeTypes::Gen3);
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Gen4"),
        pcie_device::PCIeTypes::Gen4);
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Gen5"),
        pcie_device::PCIeTypes::Gen5);
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Gen6"),
        pcie_device::PCIeTypes::Gen6);
}

TEST(RedfishPcieGenerationFromDbus, EmptyAndUnknownAreNullopt)
{
    EXPECT_EQ(redfishPcieGenerationFromDbus(""), std::nullopt);
    EXPECT_EQ(
        redfishPcieGenerationFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeSlot.Generations.Unknown"),
        std::nullopt);
}

TEST(RedfishPcieGenerationFromDbus, UnrecognizedIsInvalid)
{
    EXPECT_EQ(redfishPcieGenerationFromDbus("Gen99"),
              pcie_device::PCIeTypes::Invalid);
}

TEST(RedfishPcieDeviceTypeFromDbus, MapsEveryKnownDeviceType)
{
    EXPECT_EQ(
        redfishPcieDeviceTypeFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeDevice.DeviceTypes.SingleFunction"),
        pcie_device::DeviceType::SingleFunction);
    EXPECT_EQ(
        redfishPcieDeviceTypeFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeDevice.DeviceTypes.MultiFunction"),
        pcie_device::DeviceType::MultiFunction);
    EXPECT_EQ(
        redfishPcieDeviceTypeFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeDevice.DeviceTypes.Simulated"),
        pcie_device::DeviceType::Simulated);
    EXPECT_EQ(
        redfishPcieDeviceTypeFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeDevice.DeviceTypes.Retimer"),
        pcie_device::DeviceType::Retimer);
}

TEST(RedfishPcieDeviceTypeFromDbus, EmptyAndUnknownAreNullopt)
{
    EXPECT_EQ(redfishPcieDeviceTypeFromDbus(""), std::nullopt);
    EXPECT_EQ(
        redfishPcieDeviceTypeFromDbus(
            "xyz.openbmc_project.Inventory.Item.PCIeDevice.DeviceTypes.Unknown"),
        std::nullopt);
}

TEST(RedfishPcieDeviceTypeFromDbus, UnrecognizedIsInvalid)
{
    EXPECT_EQ(redfishPcieDeviceTypeFromDbus("NotADeviceType"),
              pcie_device::DeviceType::Invalid);
}

TEST(PcieUtil, DeviceClassFromDbus)
{
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".Bridge"),
        pcie_function::DeviceClass::Bridge);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".CommunicationController"),
        pcie_function::DeviceClass::CommunicationController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".Coprocessor"),
        pcie_function::DeviceClass::Coprocessor);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".DisplayController"),
        pcie_function::DeviceClass::DisplayController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".DockingStation"),
        pcie_function::DeviceClass::DockingStation);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".EncryptionController"),
        pcie_function::DeviceClass::EncryptionController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".GenericSystemPeripheral"),
        pcie_function::DeviceClass::GenericSystemPeripheral);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".InputDeviceController"),
        pcie_function::DeviceClass::InputDeviceController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".IntelligentController"),
        pcie_function::DeviceClass::IntelligentController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".MassStorageController"),
        pcie_function::DeviceClass::MassStorageController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".MemoryController"),
        pcie_function::DeviceClass::MemoryController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".MultimediaController"),
        pcie_function::DeviceClass::MultimediaController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".NetworkController"),
        pcie_function::DeviceClass::NetworkController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".NonEssentialInstrumentation"),
        pcie_function::DeviceClass::NonEssentialInstrumentation);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".Other"),
        pcie_function::DeviceClass::Other);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".ProcessingAccelerators"),
        pcie_function::DeviceClass::ProcessingAccelerators);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".Processor"),
        pcie_function::DeviceClass::Processor);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".SatelliteCommunicationsController"),
        pcie_function::DeviceClass::SatelliteCommunicationsController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".SerialBusController"),
        pcie_function::DeviceClass::SerialBusController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".SignalProcessingController"),
        pcie_function::DeviceClass::SignalProcessingController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".UnassignedClass"),
        pcie_function::DeviceClass::UnassignedClass);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".UnclassifiedDevice"),
        pcie_function::DeviceClass::UnclassifiedDevice);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".WirelessController"),
        pcie_function::DeviceClass::WirelessController);
    EXPECT_EQ(
        dbusDeviceClassToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.DeviceClasses"
            ".Unknown"),
        std::nullopt);
    EXPECT_EQ(dbusDeviceClassToRf("garbage"),
              pcie_function::DeviceClass::Invalid);
}

TEST(PcieUtil, FunctionTypeFromDbus)
{
    EXPECT_EQ(
        dbusFunctionTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.FunctionTypes"
            ".Physical"),
        pcie_function::FunctionType::Physical);
    EXPECT_EQ(
        dbusFunctionTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.FunctionTypes"
            ".Virtual"),
        pcie_function::FunctionType::Virtual);
    EXPECT_EQ(
        dbusFunctionTypeToRf(
            "xyz.openbmc_project.Inventory.Item.PCIeFunction.FunctionTypes"
            ".Unknown"),
        std::nullopt);
    EXPECT_EQ(dbusFunctionTypeToRf("garbage"),
              pcie_function::FunctionType::Invalid);
}

} // namespace
} // namespace redfish::pcie_util
