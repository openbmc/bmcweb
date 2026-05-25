// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
// SPDX-FileCopyrightText: Copyright 2018 Intel Corporation
#pragma once

#include "bmcweb_config.h"

#include "app.hpp"
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "generated/enums/processor.hpp"
#include "generated/enums/resource.hpp"
#include "http_request.hpp"
#include "led.hpp"
#include "logging.hpp"
#include "query.hpp"
#include "registries/privilege_registry.hpp"
#include "utils/chassis_utils.hpp"
#include "utils/collection.hpp"
#include "utils/control_utils.hpp"
#include "utils/dbus_utils.hpp"
#include "utils/json_utils.hpp"
#include "utils/processor_utils.hpp"
#include "utils/resource_utils.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>
#include <boost/url/format.hpp>
#include <boost/url/parse.hpp>
#include <boost/url/url.hpp>
#include <sdbusplus/message/native_types.hpp>
#include <sdbusplus/unpack_properties.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace redfish
{

constexpr uint64_t hzPerMhz = 1000000;

/**
 * @brief Fill out uuid info of a processor by
 * requesting data from the given D-Bus object.
 *
 * @param[in,out]   asyncResp       Async HTTP response.
 * @param[in]       service     D-Bus service to query.
 * @param[in]       objPath     D-Bus object to query.
 */
inline void getProcessorUUID(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& objPath)
{
    BMCWEB_LOG_DEBUG("Get Processor UUID");
    dbus::utility::getProperty<std::string>(
        service, objPath, "xyz.openbmc_project.Common.UUID", "UUID",
        [asyncResp](const boost::system::error_code& ec,
                    const std::string& property) {
            if (ec)
            {
                BMCWEB_LOG_DEBUG("DBUS response error");
                messages::internalError(asyncResp->res);
                return;
            }
            asyncResp->res.jsonValue["UUID"] = property;
        });
}

inline void getCpuDataByInterface(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const dbus::utility::DBusInterfacesMap& cpuInterfacesProperties)
{
    BMCWEB_LOG_DEBUG("Get CPU resources by interface.");

    // Set the default value of state and health
    bool present = true;
    bool available = true;
    bool functional = true;

    for (const auto& interface : cpuInterfacesProperties)
    {
        for (const auto& property : interface.second)
        {
            if (property.first == "Present")
            {
                const bool* cpuPresent = std::get_if<bool>(&property.second);
                if (cpuPresent == nullptr)
                {
                    // Important property not in desired type
                    messages::internalError(asyncResp->res);
                    return;
                }
                present = *cpuPresent;
            }
            else if (property.first == "Available")
            {
                const bool* cpuAvailable = std::get_if<bool>(&property.second);
                if (cpuAvailable == nullptr)
                {
                    messages::internalError(asyncResp->res);
                    return;
                }
                available = *cpuAvailable;
            }
            else if (property.first == "Functional")
            {
                const bool* cpuFunctional = std::get_if<bool>(&property.second);
                if (cpuFunctional == nullptr)
                {
                    messages::internalError(asyncResp->res);
                    return;
                }
                functional = *cpuFunctional;
            }
            else if (property.first == "CoreCount")
            {
                const uint16_t* coresCount =
                    std::get_if<uint16_t>(&property.second);
                if (coresCount == nullptr)
                {
                    messages::internalError(asyncResp->res);
                    return;
                }
                asyncResp->res.jsonValue["TotalCores"] = *coresCount;
            }
            else if (property.first == "MaxSpeedInMhz")
            {
                const uint32_t* value = std::get_if<uint32_t>(&property.second);
                if (value != nullptr)
                {
                    asyncResp->res.jsonValue["MaxSpeedMHz"] = *value;
                }
            }
            else if (property.first == "Socket")
            {
                const std::string* value =
                    std::get_if<std::string>(&property.second);
                if (value != nullptr)
                {
                    asyncResp->res.jsonValue["Socket"] = *value;
                }
            }
            else if (property.first == "ThreadCount")
            {
                const uint16_t* value = std::get_if<uint16_t>(&property.second);
                if (value != nullptr)
                {
                    asyncResp->res.jsonValue["TotalThreads"] = *value;
                }
            }
            else if (property.first == "EffectiveFamily")
            {
                const uint16_t* value = std::get_if<uint16_t>(&property.second);
                if (value != nullptr && *value != 2)
                {
                    asyncResp->res.jsonValue["ProcessorId"]["EffectiveFamily"] =

                        std::format("{:#04x}", *value);
                }
            }
            else if (property.first == "EffectiveModel")
            {
                const uint16_t* value = std::get_if<uint16_t>(&property.second);
                if (value == nullptr)
                {
                    messages::internalError(asyncResp->res);
                    return;
                }
                if (*value != 0)
                {
                    asyncResp->res.jsonValue["ProcessorId"]["EffectiveModel"] =
                        std::format("{:#04x}", *value);
                }
            }
            else if (property.first == "Id")
            {
                const uint64_t* value = std::get_if<uint64_t>(&property.second);
                if (value != nullptr && *value != 0)
                {
                    asyncResp->res
                        .jsonValue["ProcessorId"]["IdentificationRegisters"] =
                        std::format("{:#016x}", *value);
                }
            }
            else if (property.first == "Microcode")
            {
                const uint32_t* value = std::get_if<uint32_t>(&property.second);
                if (value == nullptr)
                {
                    messages::internalError(asyncResp->res);
                    return;
                }
                if (*value != 0)
                {
                    asyncResp->res.jsonValue["ProcessorId"]["MicrocodeInfo"] =
                        std::format("{:#08x}", *value);
                }
            }
            else if (property.first == "Step")
            {
                const uint16_t* value = std::get_if<uint16_t>(&property.second);
                if (value == nullptr)
                {
                    messages::internalError(asyncResp->res);
                    return;
                }
                if (*value != std::numeric_limits<uint16_t>::max())
                {
                    asyncResp->res.jsonValue["ProcessorId"]["Step"] =
                        std::format("{:#04x}", *value);
                }
            }
            else if (property.first == "PrettyName")
            {
                const std::string* cpuName =
                    std::get_if<std::string>(&property.second);
                if (cpuName != nullptr && !cpuName->empty())
                {
                    asyncResp->res.jsonValue["Name"] = *cpuName;
                }
            }
        }
    }
    resource_utils::determineResourceState(asyncResp, present, available,
                                           ""_json_pointer);
    resource_utils::determineResourceHealth(asyncResp, ""_json_pointer,
                                            functional);
}

inline void afterGetCpuDataByService(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& cpuId, const std::string& objPath,
    const boost::system::error_code& ec,
    const dbus::utility::ManagedObjectType& dbusData)
{
    if (ec)
    {
        BMCWEB_LOG_DEBUG("DBUS response error");
        messages::internalError(asyncResp->res);
        return;
    }
    asyncResp->res.jsonValue["Id"] = cpuId;
    asyncResp->res.jsonValue["Name"] = "Processor";
    asyncResp->res.jsonValue["ProcessorType"] = processor::ProcessorType::CPU;

    for (const auto& object : dbusData)
    {
        if (object.first.str == objPath)
        {
            getCpuDataByInterface(asyncResp, object.second);
        }
    }
}

inline void getCpuDataByService(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& cpuId, const std::string& service,
    const std::string& objPath)
{
    BMCWEB_LOG_DEBUG("Get available system cpu resources by service.");

    sdbusplus::object_path path("/xyz/openbmc_project/inventory");
    dbus::utility::getManagedObjects(
        service, path,
        std::bind_front(afterGetCpuDataByService, asyncResp, cpuId, objPath));
}

/**
 * @brief Translates throttle cause DBUS property to redfish.
 *
 * @param[in] dbusSource    The throttle cause from DBUS
 *
 * @return Returns as a string, the throttle cause in Redfish terms. If
 * translation cannot be done, returns "Unknown" throttle reason.
 */
inline processor::ThrottleCause dbusToRfThrottleCause(
    const std::string& dbusSource)
{
    if (dbusSource ==
        "xyz.openbmc_project.Control.Power.Throttle.ThrottleReasons.ClockLimit")
    {
        return processor::ThrottleCause::ClockLimit;
    }
    if (dbusSource ==
        "xyz.openbmc_project.Control.Power.Throttle.ThrottleReasons.ManagementDetectedFault")
    {
        return processor::ThrottleCause::ManagementDetectedFault;
    }
    if (dbusSource ==
        "xyz.openbmc_project.Control.Power.Throttle.ThrottleReasons.PowerLimit")
    {
        return processor::ThrottleCause::PowerLimit;
    }
    if (dbusSource ==
        "xyz.openbmc_project.Control.Power.Throttle.ThrottleReasons.ThermalLimit")
    {
        return processor::ThrottleCause::ThermalLimit;
    }
    if (dbusSource ==
        "xyz.openbmc_project.Control.Power.Throttle.ThrottleReasons.Unknown")
    {
        return processor::ThrottleCause::Unknown;
    }
    return processor::ThrottleCause::Invalid;
}

inline void readThrottleProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("Processor Throttle getAllProperties error {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    const bool* status = nullptr;
    const std::vector<std::string>* causes = nullptr;

    if (!sdbusplus::unpackPropertiesNoThrow(dbus_utils::UnpackErrorPrinter(),
                                            properties, "Throttled", status,
                                            "ThrottleCauses", causes))
    {
        messages::internalError(asyncResp->res);
        return;
    }

    asyncResp->res.jsonValue["Throttled"] = *status;
    nlohmann::json::array_t rCauses;
    for (const std::string& cause : *causes)
    {
        processor::ThrottleCause rfCause = dbusToRfThrottleCause(cause);
        if (rfCause == processor::ThrottleCause::Invalid)
        {
            messages::internalError(asyncResp->res);
            return;
        }

        rCauses.emplace_back(rfCause);
    }
    asyncResp->res.jsonValue["ThrottleCauses"] = std::move(rCauses);
}

inline void getThrottleProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& objectPath)
{
    BMCWEB_LOG_DEBUG("Get processor throttle resources");

    dbus::utility::getAllProperties(
        service, objectPath, "xyz.openbmc_project.Control.Power.Throttle",
        [asyncResp](const boost::system::error_code& ec,
                    const dbus::utility::DBusPropertiesMap& properties) {
            readThrottleProperties(asyncResp, ec, properties);
        });
}

inline void afterGetCpuAssetData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_DEBUG("DBUS response error");
        messages::internalError(asyncResp->res);
        return;
    }

    const std::string* serialNumber = nullptr;
    const std::string* model = nullptr;
    const std::string* manufacturer = nullptr;
    const std::string* partNumber = nullptr;
    const std::string* sparePartNumber = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "SerialNumber",
        serialNumber, "Model", model, "Manufacturer", manufacturer,
        "PartNumber", partNumber, "SparePartNumber", sparePartNumber);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (serialNumber != nullptr && !serialNumber->empty())
    {
        asyncResp->res.jsonValue["SerialNumber"] = *serialNumber;
    }

    if ((model != nullptr) && !model->empty())
    {
        asyncResp->res.jsonValue["Model"] = *model;
    }

    if (manufacturer != nullptr)
    {
        asyncResp->res.jsonValue["Manufacturer"] = *manufacturer;

        // Otherwise would be unexpected.
        if (manufacturer->contains("Intel"))
        {
            asyncResp->res.jsonValue["ProcessorArchitecture"] =
                processor::ProcessorArchitecture::x86;
            asyncResp->res.jsonValue["InstructionSet"] =
                processor::InstructionSet::x8664;
        }
        else if (manufacturer->contains("IBM"))
        {
            asyncResp->res.jsonValue["ProcessorArchitecture"] =
                processor::ProcessorArchitecture::Power;
            asyncResp->res.jsonValue["InstructionSet"] =
                processor::InstructionSet::PowerISA;
        }
        else if (manufacturer->contains("Ampere"))
        {
            asyncResp->res.jsonValue["ProcessorArchitecture"] =
                processor::ProcessorArchitecture::ARM;
            asyncResp->res.jsonValue["InstructionSet"] =
                processor::InstructionSet::ARMA64;
        }
    }

    if (partNumber != nullptr)
    {
        asyncResp->res.jsonValue["PartNumber"] = *partNumber;
    }

    if (sparePartNumber != nullptr && !sparePartNumber->empty())
    {
        asyncResp->res.jsonValue["SparePartNumber"] = *sparePartNumber;
    }
}

inline void afterGetContainedByChassis(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& endpointName, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& chassisPaths)
{
    if (ec)
    {
        if (ec.value() == EBADR)
        {
            BMCWEB_LOG_DEBUG("No contained_by association for processor");
            return;
        }
        BMCWEB_LOG_ERROR("GetAssociatedSubTreePaths error for contained_by: {}",
                         ec);
        return;
    }

    if (chassisPaths.empty())
    {
        return;
    }

    sdbusplus::object_path chassisObjPath(chassisPaths.front());
    std::string chassisName = chassisObjPath.filename();
    if (chassisName.empty())
    {
        return;
    }

    std::optional<std::string_view> prefix =
        control_utils::getControlPrefixForInterface(
            "xyz.openbmc_project.Control.OperatingClockSpeed");
    if (!prefix)
    {
        return;
    }

    asyncResp->res.jsonValue["OperatingSpeedRangeMHz"]["DataSourceUri"] =
        boost::urls::format("/redfish/v1/Chassis/{}/Controls/{}_{}",
                            chassisName, *prefix, endpointName);
}

inline void getProcessorClockLimitDataSourceUri(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& objectPath)
{
    std::string endpointName = sdbusplus::object_path(objectPath).filename();
    if (endpointName.empty())
    {
        return;
    }
    dbus::utility::getAssociatedSubTreePaths(
        sdbusplus::object_path(objectPath) / "contained_by",
        sdbusplus::object_path("/xyz/openbmc_project/inventory"), 0,
        redfish::chassisInterfaces,
        std::bind_front(afterGetContainedByChassis, asyncResp, endpointName));
}

inline void afterGetControlProcessorProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR(
            "DBUS response error for Control.OperatingClockSpeed: {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    const uint64_t* presentSpeedLimitMaxHz = nullptr;
    const uint64_t* presentSpeedLimitMinHz = nullptr;
    const uint64_t* requestedSpeedLimitMaxHz = nullptr;
    const uint64_t* requestedSpeedLimitMinHz = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "PresentSpeedLimitMaxHz",
        presentSpeedLimitMaxHz, "PresentSpeedLimitMinHz",
        presentSpeedLimitMinHz, "RequestedSpeedLimitMaxHz",
        requestedSpeedLimitMaxHz, "RequestedSpeedLimitMinHz",
        requestedSpeedLimitMinHz);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (presentSpeedLimitMaxHz != nullptr)
    {
        asyncResp->res.jsonValue["SpeedLimitMHz"] =
            *presentSpeedLimitMaxHz / hzPerMhz;
    }
    if (presentSpeedLimitMaxHz != nullptr && presentSpeedLimitMinHz != nullptr)
    {
        asyncResp->res.jsonValue["SpeedLocked"] =
            *presentSpeedLimitMaxHz == *presentSpeedLimitMinHz;
    }
    if (requestedSpeedLimitMaxHz != nullptr)
    {
        asyncResp->res.jsonValue["OperatingSpeedRangeMHz"]["SettingMax"] =
            *requestedSpeedLimitMaxHz / hzPerMhz;
    }
    if (requestedSpeedLimitMinHz != nullptr)
    {
        asyncResp->res.jsonValue["OperatingSpeedRangeMHz"]["SettingMin"] =
            *requestedSpeedLimitMinHz / hzPerMhz;
    }
}

// Resolves a processor's Control.OperatingClockSpeed object by walking the
// controlled_by association. Shared by the GET and PATCH paths, so the
// outcome is delivered to the callback as a boost::system::error_code that
// each caller maps to its own Redfish error:
//   - (no error)          : found; service and controlPath are valid
//   - EBADR               : controlled_by association/object not present
//   - errc::io_error      : association resolved but no Control object found
//   - errc::protocol_error: more than one Control object found (ambiguous)
inline void afterGetProcessorControlSpeedObject(
    const std::function<void(const boost::system::error_code& ec,
                             const std::optional<std::string>& service,
                             const std::optional<std::string>& controlPath)>&
        callback,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        callback(ec, std::nullopt, std::nullopt);
        return;
    }
    if (subtree.empty() || subtree.front().second.empty())
    {
        callback(
            boost::system::errc::make_error_code(boost::system::errc::io_error),
            std::nullopt, std::nullopt);
        return;
    }
    if (subtree.size() > 1)
    {
        callback(boost::system::errc::make_error_code(
                     boost::system::errc::protocol_error),
                 std::nullopt, std::nullopt);
        return;
    }
    callback(ec, subtree.front().second.front().first, subtree.front().first);
}

inline void getProcessorControlSpeedObject(
    const std::string& objectPath,
    std::function<void(const boost::system::error_code& ec,
                       const std::optional<std::string>& service,
                       const std::optional<std::string>& controlPath)>
        callback)
{
    constexpr std::array<std::string_view, 1> controlClockSpeedIface = {
        "xyz.openbmc_project.Control.OperatingClockSpeed"};

    dbus::utility::getAssociatedSubTree(
        sdbusplus::object_path(objectPath) / "controlled_by",
        sdbusplus::object_path("/xyz/openbmc_project/control"), 0,
        controlClockSpeedIface,
        std::bind_front(afterGetProcessorControlSpeedObject,
                        std::move(callback)));
}

inline void getProcessorControlSpeedData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& objectPath, const boost::system::error_code& ec,
    const std::optional<std::string>& controlService,
    const std::optional<std::string>& controlPath)
{
    if (ec)
    {
        if (ec.value() == EBADR || ec == boost::system::errc::io_error)
        {
            BMCWEB_LOG_DEBUG(
                "No Control.OperatingClockSpeed object for processor");
            return;
        }
        if (ec == boost::system::errc::protocol_error)
        {
            BMCWEB_LOG_ERROR(
                "More than one Control.OperatingClockSpeed object in controlled_by association");
            messages::internalError(asyncResp->res);
            return;
        }
        BMCWEB_LOG_ERROR("GetAssociatedSubTree error for controlled_by: {}",
                         ec);
        return;
    }

    // Past the error check the lookup guarantees a valid service + path;
    // assert it so the optional dereferences below are checked.
    if (!controlService || !controlPath)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    dbus::utility::getAllProperties(
        *controlService, *controlPath,
        "xyz.openbmc_project.Control.OperatingClockSpeed",
        std::bind_front(afterGetControlProcessorProperties, asyncResp));

    getProcessorClockLimitDataSourceUri(asyncResp, objectPath);
}

inline void setOperatingClockSpeed(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    std::optional<uint64_t> requestedMinHz,
    std::optional<uint64_t> requestedMaxHz,
    const std::optional<std::string>& minRedfishPropertyName,
    const std::optional<std::string>& maxRedfishPropertyName,
    const boost::system::error_code& ec,
    const std::optional<std::string>& controlService,
    const std::optional<std::string>& controlPath)
{
    if (ec)
    {
        if (ec.value() == EBADR || ec == boost::system::errc::io_error)
        {
            // The processor exists but has no associated
            // Control.OperatingClockSpeed object, so the clock-speed
            // property the client tried to set is not supported here.
            BMCWEB_LOG_WARNING(
                "Processor has no associated Control.OperatingClockSpeed");
            messages::propertyUnknown(asyncResp->res,
                                      minRedfishPropertyName.value_or(
                                          maxRedfishPropertyName.value_or("")));
            return;
        }
        if (ec == boost::system::errc::protocol_error)
        {
            BMCWEB_LOG_ERROR(
                "More than one Control.OperatingClockSpeed object in controlled_by association");
        }
        else
        {
            BMCWEB_LOG_ERROR("GetAssociatedSubTree error for controlled_by: {}",
                             ec);
        }
        messages::internalError(asyncResp->res);
        return;
    }

    // Past the error check the lookup guarantees a valid service + path;
    // assert it so the optional dereferences below are checked.
    if (!controlService || !controlPath)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (requestedMinHz && minRedfishPropertyName)
    {
        setDbusProperty(asyncResp, *minRedfishPropertyName, *controlService,
                        sdbusplus::object_path(*controlPath),
                        "xyz.openbmc_project.Control.OperatingClockSpeed",
                        "RequestedSpeedLimitMinHz", *requestedMinHz);
    }
    if (requestedMaxHz && maxRedfishPropertyName)
    {
        setDbusProperty(asyncResp, *maxRedfishPropertyName, *controlService,
                        sdbusplus::object_path(*controlPath),
                        "xyz.openbmc_project.Control.OperatingClockSpeed",
                        "RequestedSpeedLimitMaxHz", *requestedMaxHz);
    }
}

inline void afterGetMetricValueProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBUS response error for Metric.Value: {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    const double* value = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "Value", value);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (value == nullptr)
    {
        return;
    }

    if (!std::isfinite(*value))
    {
        BMCWEB_LOG_DEBUG("Non-finite Metric.Value for OperatingSpeedMHz");
        asyncResp->res.jsonValue["OperatingSpeedMHz"] = nullptr;
        return;
    }

    asyncResp->res.jsonValue["OperatingSpeedMHz"] =
        static_cast<int64_t>(*value / hzPerMhz);
}

inline void afterGetMetricAssociation(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        if (ec.value() == EBADR)
        {
            BMCWEB_LOG_DEBUG("No measured_by association for processor");
            return;
        }
        BMCWEB_LOG_WARNING("GetAssociatedSubTree error for measured_by: {}",
                           ec);
        return;
    }

    for (const auto& [metricPath, serviceMap] : subtree)
    {
        if (sdbusplus::object_path(metricPath).filename() ==
                "operating_frequency" &&
            !serviceMap.empty())
        {
            if (serviceMap.size() > 1)
            {
                BMCWEB_LOG_ERROR(
                    "More than one service found for operating_frequency metric in measured_by association");
                messages::internalError(asyncResp->res);
                return;
            }
            const std::string& metricService = serviceMap.front().first;
            dbus::utility::getAllProperties(
                metricService, metricPath, "xyz.openbmc_project.Metric.Value",
                std::bind_front(afterGetMetricValueProperties, asyncResp));
            return;
        }
    }
}

inline void getOperatingFrequencyMetric(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& objectPath)
{
    constexpr std::array<std::string_view, 1> metricValueIface = {
        "xyz.openbmc_project.Metric.Value"};

    dbus::utility::getAssociatedSubTree(
        sdbusplus::object_path(objectPath) / "measured_by",
        sdbusplus::object_path("/xyz/openbmc_project/metric"), 0,
        metricValueIface,
        std::bind_front(afterGetMetricAssociation, asyncResp));
}

inline void getCpuAssetData(const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
                            const std::string& service,
                            const std::string& objPath)
{
    BMCWEB_LOG_DEBUG("Get Cpu Asset Data");
    dbus::utility::getAllProperties(
        service, objPath, "xyz.openbmc_project.Inventory.Decorator.Asset",
        std::bind_front(afterGetCpuAssetData, asyncResp));
}

inline void afterGetCpuRevisionData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_DEBUG("DBUS response error");
        messages::internalError(asyncResp->res);
        return;
    }

    const std::string* version = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "Version", version);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (version != nullptr)
    {
        asyncResp->res.jsonValue["Version"] = *version;
    }
}

inline void getCpuRevisionData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& objPath)
{
    BMCWEB_LOG_DEBUG("Get Cpu Revision Data");
    dbus::utility::getAllProperties(
        service, objPath, "xyz.openbmc_project.Inventory.Decorator.Revision",
        std::bind_front(afterGetCpuRevisionData, asyncResp));
}

inline void afterGetProcessorFirmwareVersion(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, const std::string& version)
{
    if (ec)
    {
        if (ec.value() == EBADR)
        {
            // Software.Version not present on this object
            BMCWEB_LOG_DEBUG("No Version property to report");
            return;
        }
        BMCWEB_LOG_ERROR("DBUS response error {}", ec.message());
        messages::internalError(asyncResp->res);
        return;
    }
    if (version.empty())
    {
        return;
    }
    asyncResp->res.jsonValue["FirmwareVersion"] = version;
}

inline void afterGetProcessorFirmwareVersionSubTree(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        if (ec.value() == EBADR)
        {
            // No "running" association — processor has no firmware to report
            BMCWEB_LOG_DEBUG("No firmware association for processor");
            return;
        }
        BMCWEB_LOG_ERROR("DBUS response error {}", ec.message());
        messages::internalError(asyncResp->res);
        return;
    }
    if (subtree.empty())
    {
        // Association resolves to no Software.Version object
        return;
    }
    if (subtree.size() > 1)
    {
        BMCWEB_LOG_ERROR("Processor maps to more than one firmware object");
        messages::internalError(asyncResp->res);
        return;
    }
    const auto& [softwarePath, serviceMap] = subtree.front();
    if (serviceMap.empty())
    {
        BMCWEB_LOG_ERROR("No service owns {}", softwarePath);
        messages::internalError(asyncResp->res);
        return;
    }
    const std::string& service = serviceMap.front().first;
    dbus::utility::getProperty<std::string>(
        service, softwarePath, "xyz.openbmc_project.Software.Version",
        "Version",
        std::bind_front(afterGetProcessorFirmwareVersion, asyncResp));
}

inline void getProcessorFirmwareVersion(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorPath)
{
    BMCWEB_LOG_DEBUG("Get Processor Firmware Version");
    constexpr std::array<std::string_view, 1> softwareIfaces = {
        "xyz.openbmc_project.Software.Version"};
    dbus::utility::getAssociatedSubTree(
        sdbusplus::object_path(processorPath) / "running",
        sdbusplus::object_path("/xyz/openbmc_project/software"), 0,
        softwareIfaces,
        std::bind_front(afterGetProcessorFirmwareVersionSubTree, asyncResp));
}

inline void afterGetAcceleratorSpeeds(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBUS response error for Accelerator: {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    const uint64_t* baseSpeedInHz = nullptr;
    const uint64_t* maxSpeedInHz = nullptr;
    const uint64_t* minSpeedInHz = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "BaseSpeedInHz",
        baseSpeedInHz, "MaxSpeedInHz", maxSpeedInHz, "MinSpeedInHz",
        minSpeedInHz);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    // Item.Accelerator defines the maximum uint64 value as "not supported",
    // so a speed carrying it has to be left out rather than converted.
    constexpr uint64_t unsupported = std::numeric_limits<uint64_t>::max();

    if (baseSpeedInHz != nullptr && *baseSpeedInHz != unsupported)
    {
        asyncResp->res.jsonValue["BaseSpeedMHz"] = *baseSpeedInHz / hzPerMhz;
    }
    if (maxSpeedInHz != nullptr && *maxSpeedInHz != unsupported)
    {
        uint64_t mhz = *maxSpeedInHz / hzPerMhz;
        asyncResp->res.jsonValue["MaxSpeedMHz"] = mhz;
        asyncResp->res.jsonValue["OperatingSpeedRangeMHz"]["AllowableMax"] =
            mhz;
    }
    if (minSpeedInHz != nullptr && *minSpeedInHz != unsupported)
    {
        uint64_t mhz = *minSpeedInHz / hzPerMhz;
        asyncResp->res.jsonValue["MinSpeedMHz"] = mhz;
        asyncResp->res.jsonValue["OperatingSpeedRangeMHz"]["AllowableMin"] =
            mhz;
    }
}

inline void getAcceleratorDataByService(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& acceleratorId, const std::string& service,
    const std::string& objPath)
{
    BMCWEB_LOG_DEBUG("Get available system Accelerator resources by service.");
    resource_utils::getResourceState(asyncResp, service, objPath,
                                     ""_json_pointer);
    resource_utils::getResourceHealth(asyncResp, service, objPath,
                                      ""_json_pointer);
    asyncResp->res.jsonValue["Id"] = acceleratorId;
    asyncResp->res.jsonValue["Name"] = "Processor";
    asyncResp->res.jsonValue["ProcessorType"] =
        processor::ProcessorType::Accelerator;

    dbus::utility::getAllProperties(
        service, objPath, "xyz.openbmc_project.Inventory.Item.Accelerator",
        std::bind_front(afterGetAcceleratorSpeeds, asyncResp));
}

// OperatingConfig D-Bus Types
using TurboProfileProperty = std::vector<std::tuple<uint32_t, size_t>>;
using BaseSpeedPrioritySettingsProperty =
    std::vector<std::tuple<uint32_t, std::vector<uint32_t>>>;
// uint32_t and size_t may or may not be the same type, requiring a dedup'd
// variant

/**
 * Fill out the HighSpeedCoreIDs in a Processor resource from the given
 * OperatingConfig D-Bus property.
 *
 * @param[in,out]   asyncResp           Async HTTP response.
 * @param[in]       baseSpeedSettings   Full list of base speed priority groups,
 *                                      to use to determine the list of high
 *                                      speed cores.
 */
inline void highSpeedCoreIdsHandler(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const BaseSpeedPrioritySettingsProperty& baseSpeedSettings)
{
    // The D-Bus property does not indicate which bucket is the "high
    // priority" group, so let's discern that by looking for the one with
    // highest base frequency.
    auto highPriorityGroup = baseSpeedSettings.cend();
    uint32_t highestBaseSpeed = 0;
    for (auto it = baseSpeedSettings.cbegin(); it != baseSpeedSettings.cend();
         ++it)
    {
        const uint32_t baseFreq = std::get<uint32_t>(*it);
        if (baseFreq > highestBaseSpeed)
        {
            highestBaseSpeed = baseFreq;
            highPriorityGroup = it;
        }
    }

    nlohmann::json& jsonCoreIds = asyncResp->res.jsonValue["HighSpeedCoreIDs"];
    jsonCoreIds = nlohmann::json::array();

    // There may not be any entries in the D-Bus property, so only populate
    // if there was actually something there.
    if (highPriorityGroup != baseSpeedSettings.cend())
    {
        jsonCoreIds = std::get<std::vector<uint32_t>>(*highPriorityGroup);
    }
}

inline void afterGetCpuConfigData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& cpuId, const std::string& service,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_WARNING("D-Bus error: {}, {}", ec, ec.message());
        messages::internalError(asyncResp->res);
        return;
    }

    nlohmann::json& json = asyncResp->res.jsonValue;

    const sdbusplus::object_path* appliedConfig = nullptr;
    const bool* baseSpeedPriorityEnabled = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "AppliedConfig",
        appliedConfig, "BaseSpeedPriorityEnabled", baseSpeedPriorityEnabled);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (appliedConfig != nullptr)
    {
        const std::string& dbusPath = appliedConfig->str;
        nlohmann::json::object_t operatingConfig;
        operatingConfig["@odata.id"] = boost::urls::format(
            "/redfish/v1/Systems/{}/Processors/{}/OperatingConfigs",
            BMCWEB_REDFISH_SYSTEM_URI_NAME, cpuId);
        json["OperatingConfigs"] = std::move(operatingConfig);

        // Reuse the D-Bus config object name for the Redfish
        // URI
        size_t baseNamePos = dbusPath.rfind('/');
        if (baseNamePos == std::string::npos ||
            baseNamePos == (dbusPath.size() - 1))
        {
            // If the AppliedConfig was somehow not a valid path,
            // skip adding any more properties, since everything
            // else is tied to this applied config.
            messages::internalError(asyncResp->res);
            return;
        }
        nlohmann::json::object_t appliedOperatingConfig;
        appliedOperatingConfig["@odata.id"] = boost::urls::format(
            "/redfish/v1/Systems/{}/Processors/{}/OperatingConfigs/{}",
            BMCWEB_REDFISH_SYSTEM_URI_NAME, cpuId,
            dbusPath.substr(baseNamePos + 1));
        json["AppliedOperatingConfig"] = std::move(appliedOperatingConfig);

        // Once we found the current applied config, queue another
        // request to read the base freq core ids out of that
        // config.
        dbus::utility::getProperty<BaseSpeedPrioritySettingsProperty>(
            service, dbusPath,
            "xyz.openbmc_project.Inventory.Item.Cpu."
            "OperatingConfig",
            "BaseSpeedPrioritySettings",
            // ast-grep-ignore: long-lambda
            [asyncResp](
                const boost::system::error_code& ec2,
                const BaseSpeedPrioritySettingsProperty& baseSpeedList) {
                if (ec2)
                {
                    BMCWEB_LOG_WARNING("D-Bus Property Get error: {}", ec2);
                    messages::internalError(asyncResp->res);
                    return;
                }

                highSpeedCoreIdsHandler(asyncResp, baseSpeedList);
            });
    }

    if (baseSpeedPriorityEnabled != nullptr)
    {
        json["BaseSpeedPriorityState"] =
            *baseSpeedPriorityEnabled ? "Enabled" : "Disabled";
    }
}

/**
 * Fill out OperatingConfig related items in a Processor resource by requesting
 * data from the given D-Bus object.
 *
 * @param[in,out]   asyncResp       Async HTTP response.
 * @param[in]       cpuId       CPU D-Bus name.
 * @param[in]       service     D-Bus service to query.
 * @param[in]       objPath     D-Bus object to query.
 */
inline void getCpuConfigData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& cpuId, const std::string& service,
    const std::string& objPath)
{
    BMCWEB_LOG_INFO("Getting CPU operating configs for {}", cpuId);

    // First, GetAll CurrentOperatingConfig properties on the object
    dbus::utility::getAllProperties(
        service, objPath,
        "xyz.openbmc_project.Control.Processor.CurrentOperatingConfig",
        std::bind_front(afterGetCpuConfigData, asyncResp, cpuId, service));
}

inline void afterGetProcessorLocationCode(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, const std::string& property)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBUS response error {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }
    asyncResp->res.jsonValue["Location"]["PartLocation"]["ServiceLabel"] =
        property;
}

/**
 * @brief Fill out location info of a processor by
 * requesting data from the given D-Bus object.
 *
 * @param[in,out]   asyncResp       Async HTTP response.
 * @param[in]       service     D-Bus service to query.
 * @param[in]       objPath     D-Bus object to query.
 */
inline void getProcessorLocationCode(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& objPath)
{
    BMCWEB_LOG_DEBUG("Get Processor Location Code");
    dbus::utility::getProperty<std::string>(
        service, objPath,
        "xyz.openbmc_project.Inventory.Decorator.LocationCode", "LocationCode",
        std::bind_front(afterGetProcessorLocationCode, asyncResp));
}

/**
 * Populate the unique identifier in a Processor resource by requesting data
 * from the given D-Bus object.
 *
 * @param[in,out]   asyncResp   Async HTTP response.
 * @param[in]       service     D-Bus service to query.
 * @param[in]       objPath     D-Bus object to query.
 */
inline void getCpuUniqueId(const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
                           const std::string& service,
                           const std::string& objectPath)
{
    BMCWEB_LOG_DEBUG("Get CPU UniqueIdentifier");
    dbus::utility::getProperty<std::string>(
        service, objectPath,
        "xyz.openbmc_project.Inventory.Decorator.UniqueIdentifier",
        "UniqueIdentifier",
        // ast-grep-ignore: long-lambda
        [asyncResp](const boost::system::error_code& ec,
                    const std::string& id) {
            if (ec)
            {
                BMCWEB_LOG_ERROR("Failed to read cpu unique id: {}", ec);
                messages::internalError(asyncResp->res);
                return;
            }
            asyncResp->res
                .jsonValue["ProcessorId"]["ProtectedIdentificationNumber"] = id;
        });
}

inline void afterGetAssociatedSubTreeForEnvMetricsLink(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorId, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        if (ec.value() == EBADR)
        {
            BMCWEB_LOG_DEBUG("No controlled_by association for processor");
            return;
        }
        BMCWEB_LOG_ERROR("DBUS response error for getAssociatedSubTree: {}",
                         ec);
        return;
    }

    if (subtree.empty())
    {
        BMCWEB_LOG_DEBUG("No Power.Cap control found for processor");
        return;
    }

    asyncResp->res.jsonValue["EnvironmentMetrics"]["@odata.id"] =
        boost::urls::format(
            "/redfish/v1/Systems/{}/Processors/{}/EnvironmentMetrics",
            BMCWEB_REDFISH_SYSTEM_URI_NAME, processorId);
}

inline void getEnvironmentMetricsLink(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorId, const std::string& objectPath)
{
    BMCWEB_LOG_DEBUG("getEnvironmentMetricsLink: {}", objectPath);

    sdbusplus::object_path associationPath(objectPath);
    associationPath /= "controlled_by";
    constexpr std::array<std::string_view, 1> powerCapInterface = {
        "xyz.openbmc_project.Control.Power.Cap"};

    dbus::utility::getAssociatedSubTree(
        associationPath, sdbusplus::object_path("/xyz/openbmc_project/control"),
        0, powerCapInterface,
        std::bind_front(afterGetAssociatedSubTreeForEnvMetricsLink, asyncResp,
                        processorId));
}

inline void handleProcessorSubtree(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorId,
    const std::function<
        void(const std::string& objectPath,
             const dbus::utility::MapperServiceMap& serviceMap)>& callback,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBUS response error: {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }
    for (const auto& [objectPath, serviceMap] : subtree)
    {
        // Ignore any objects which don't end with our desired cpu name
        sdbusplus::object_path path(objectPath);
        if (path.filename() == processorId)
        {
            // Filter out objects that don't have the CPU-specific
            // interfaces to make sure we can return 404 on non-CPUs
            // (e.g. /redfish/../Processors/dimm0)
            for (const auto& [serviceName, interfaceList] : serviceMap)
            {
                if (std::ranges::find_first_of(interfaceList,
                                               processorInterfaces) !=
                    interfaceList.end())
                {
                    // Process the first object which matches cpu name and
                    // required interfaces, and potentially ignore any other
                    // matching objects. Assume all interfaces we want to
                    // process must be on the same object path.

                    callback(objectPath, serviceMap);
                    return;
                }
            }
        }
    }
    messages::resourceNotFound(asyncResp->res, "Processor", processorId);
}

/**
 * Find the D-Bus object representing the requested Processor, and call the
 * handler with the results. If matching object is not found, add 404 error to
 * response and don't call the handler.
 *
 * @param[in,out]   asyncResp       Async HTTP response.
 * @param[in]       processorId     Redfish Processor Id.
 * @param[in]       callback        Callback to continue processing request upon
 *                                  successfully finding object.
 */
inline void getProcessorObject(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorId,
    std::function<void(const std::string& objectPath,
                       const dbus::utility::MapperServiceMap& serviceMap)>&&
        callback)
{
    BMCWEB_LOG_DEBUG("Get available system processor resources.");

    // GetSubTree on all interfaces which provide info about a Processor
    constexpr std::array<std::string_view, 9> interfaces = {
        "xyz.openbmc_project.Common.UUID",
        "xyz.openbmc_project.Inventory.Decorator.Asset",
        "xyz.openbmc_project.Inventory.Decorator.Revision",
        "xyz.openbmc_project.Inventory.Item.Cpu",
        "xyz.openbmc_project.Inventory.Decorator.LocationCode",
        "xyz.openbmc_project.Inventory.Item.Accelerator",
        "xyz.openbmc_project.Control.Processor.CurrentOperatingConfig",
        "xyz.openbmc_project.Inventory.Decorator.UniqueIdentifier",
        "xyz.openbmc_project.Control.Power.Throttle"};
    dbus::utility::getSubTree(
        "/xyz/openbmc_project/inventory", 0, interfaces,
        [asyncResp, processorId, callback{std::move(callback)}](
            const boost::system::error_code& ec,
            const dbus::utility::MapperGetSubTreeResponse& subtree) {
            handleProcessorSubtree(asyncResp, processorId, callback, ec,
                                   subtree);
        });
}

inline void getProcessorData(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorId, const std::string& objectPath,
    const dbus::utility::MapperServiceMap& serviceMap)
{
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/Processor/Processor.json>; rel=describedby");
    asyncResp->res.jsonValue["@odata.type"] = "#Processor.v1_18_0.Processor";
    asyncResp->res.jsonValue["@odata.id"] =
        boost::urls::format("/redfish/v1/Systems/{}/Processors/{}",
                            BMCWEB_REDFISH_SYSTEM_URI_NAME, processorId);
    asyncResp->res.jsonValue["SubProcessors"]["@odata.id"] =
        boost::urls::format(
            "/redfish/v1/Systems/{}/Processors/{}/SubProcessors",
            BMCWEB_REDFISH_SYSTEM_URI_NAME, processorId);

    for (const auto& [serviceName, interfaceList] : serviceMap)
    {
        for (const auto& interface : interfaceList)
        {
            if (interface == "xyz.openbmc_project.Inventory.Decorator.Asset")
            {
                getCpuAssetData(asyncResp, serviceName, objectPath);
            }
            else if (interface ==
                     "xyz.openbmc_project.Inventory.Decorator.Revision")
            {
                getCpuRevisionData(asyncResp, serviceName, objectPath);
            }
            else if (interface == "xyz.openbmc_project.Inventory.Item.Cpu")
            {
                getCpuDataByService(asyncResp, processorId, serviceName,
                                    objectPath);
            }
            else if (interface ==
                     "xyz.openbmc_project.Inventory.Item.Accelerator")
            {
                getAcceleratorDataByService(asyncResp, processorId, serviceName,
                                            objectPath);
                getProcessorControlSpeedObject(
                    objectPath, std::bind_front(getProcessorControlSpeedData,
                                                asyncResp, objectPath));
                getOperatingFrequencyMetric(asyncResp, objectPath);
            }
            else if (
                interface ==
                "xyz.openbmc_project.Control.Processor.CurrentOperatingConfig")
            {
                getCpuConfigData(asyncResp, processorId, serviceName,
                                 objectPath);
            }
            else if (interface ==
                     "xyz.openbmc_project.Inventory.Decorator.LocationCode")
            {
                getProcessorLocationCode(asyncResp, serviceName, objectPath);
            }
            else if (interface == "xyz.openbmc_project.Common.UUID")
            {
                getProcessorUUID(asyncResp, serviceName, objectPath);
            }
            else if (interface ==
                     "xyz.openbmc_project.Inventory.Decorator.UniqueIdentifier")
            {
                getCpuUniqueId(asyncResp, serviceName, objectPath);
            }
            else if (interface == "xyz.openbmc_project.Control.Power.Throttle")
            {
                getThrottleProperties(asyncResp, serviceName, objectPath);
            }
            else if (interface == "xyz.openbmc_project.Association.Definitions")
            {
                getLocationIndicatorActive(asyncResp, objectPath);
                getEnvironmentMetricsLink(asyncResp, processorId, objectPath);
                getProcessorFirmwareVersion(asyncResp, objectPath);
            }
        }
    }
}

/**
 * Handle the PATCH operation of the AppliedOperatingConfig property. Do basic
 * validation of the input data, and then set the D-Bus property.
 *
 * @param[in,out]   resp            Async HTTP response.
 * @param[in]       processorId     Processor's Id.
 * @param[in]       appliedConfigUri    New property value to apply.
 * @param[in]       cpuObjectPath   Path of CPU object to modify.
 * @param[in]       serviceMap      Service map for CPU object.
 */
inline void patchAppliedOperatingConfig(
    const std::shared_ptr<bmcweb::AsyncResp>& resp,
    const std::string& processorId, const boost::urls::url& appliedConfigUri,
    const std::string& cpuObjectPath,
    const dbus::utility::MapperServiceMap& serviceMap)
{
    // Check that the property even exists by checking for the interface
    const std::string* controlService = nullptr;
    for (const auto& [serviceName, interfaceList] : serviceMap)
    {
        if (std::ranges::find(interfaceList,
                              "xyz.openbmc_project.Control.Processor."
                              "CurrentOperatingConfig") != interfaceList.end())
        {
            controlService = &serviceName;
            break;
        }
    }

    if (controlService == nullptr)
    {
        messages::internalError(resp->res);
        return;
    }

    // Check that the config URI is a child of the cpu URI being patched.
    boost::urls::url expectedPrefix = boost::urls::format(
        "/redfish/v1/Systems/{}/Processors/{}/OperatingConfigs/",
        BMCWEB_REDFISH_SYSTEM_URI_NAME, processorId);
    if (!appliedConfigUri.buffer().starts_with(expectedPrefix.buffer()) ||
        expectedPrefix.size() == appliedConfigUri.size())
    {
        messages::propertyValueIncorrect(resp->res, "AppliedOperatingConfig",
                                         appliedConfigUri);
        return;
    }

    // Generate the D-Bus path of the OperatingConfig object, by assuming
    // it's a direct child of the CPU object. Strip the expectedPrefix from
    // the config URI to get the "filename", and append to the CPU's path.
    std::string configBaseName =
        appliedConfigUri.buffer().substr(expectedPrefix.buffer().size());
    sdbusplus::object_path configPath(cpuObjectPath);
    configPath /= configBaseName;

    BMCWEB_LOG_INFO("Setting config to {}", configPath.str);

    // Set the property, with handler to check error responses
    setDbusProperty(
        resp, "AppliedOperatingConfig", *controlService, cpuObjectPath,
        "xyz.openbmc_project.Control.Processor.CurrentOperatingConfig",
        "AppliedConfig", configPath);
}

inline void handleProcessorHead(
    crow::App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& /* systemName */, const std::string& /* processorId */)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/Processor/Processor.json>; rel=describedby");
}

inline void handleProcessorCollectionHead(
    crow::App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& /* systemName */)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/ProcessorCollection/ProcessorCollection.json>; rel=describedby");
}

inline void handleProcessorGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& systemName, const std::string& processorId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }
    if constexpr (BMCWEB_EXPERIMENTAL_REDFISH_MULTI_COMPUTER_SYSTEM)
    {
        // Option currently returns no systems.  TBD
        messages::resourceNotFound(asyncResp->res, "ComputerSystem",
                                   systemName);
        return;
    }
    if (systemName != BMCWEB_REDFISH_SYSTEM_URI_NAME)
    {
        messages::resourceNotFound(asyncResp->res, "ComputerSystem",
                                   systemName);
        return;
    }

    getProcessorObject(
        asyncResp, processorId,
        std::bind_front(getProcessorData, asyncResp, processorId));
}

inline void doPatchProcessor(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& processorId,
    const std::optional<boost::urls::url>& appliedConfigUri,
    std::optional<bool> locationIndicatorActive,
    std::optional<uint64_t> requestedSpeedLimitMinHz,
    std::optional<uint64_t> requestedSpeedLimitMaxHz,
    std::optional<std::string> minRedfishPropertyName,
    std::optional<std::string> maxRedfishPropertyName,
    const std::string& objectPath,
    const dbus::utility::MapperServiceMap& serviceMap)
{
    if (appliedConfigUri)
    {
        patchAppliedOperatingConfig(asyncResp, processorId, *appliedConfigUri,
                                    objectPath, serviceMap);
    }

    if (locationIndicatorActive)
    {
        // Utility function handles reporting errors
        setLocationIndicatorActive(asyncResp, objectPath,
                                   *locationIndicatorActive);
    }

    if (requestedSpeedLimitMinHz || requestedSpeedLimitMaxHz)
    {
        getProcessorControlSpeedObject(
            objectPath,
            std::bind_front(setOperatingClockSpeed, asyncResp,
                            requestedSpeedLimitMinHz, requestedSpeedLimitMaxHz,
                            std::move(minRedfishPropertyName),
                            std::move(maxRedfishPropertyName)));
    }
}

// A MHz value past this cannot be expressed in Hz in a uint64_t, and is far
// beyond any clock a device could take, so reject it rather than wrapping.
constexpr uint64_t maxSpeedLimitMhz =
    std::numeric_limits<uint64_t>::max() / hzPerMhz;

inline std::optional<uint64_t> speedLimitMhzToHz(
    crow::Response& res, std::string_view propertyName, uint64_t mhz)
{
    if (mhz > maxSpeedLimitMhz)
    {
        messages::propertyValueIncorrect(res, propertyName, mhz);
        return std::nullopt;
    }
    return mhz * hzPerMhz;
}

inline void handleProcessorPatch(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& systemName, const std::string& processorId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }
    if constexpr (BMCWEB_EXPERIMENTAL_REDFISH_MULTI_COMPUTER_SYSTEM)
    {
        // Option currently returns no systems.  TBD
        messages::resourceNotFound(asyncResp->res, "ComputerSystem",
                                   systemName);
        return;
    }
    if (systemName != BMCWEB_REDFISH_SYSTEM_URI_NAME)
    {
        messages::resourceNotFound(asyncResp->res, "ComputerSystem",
                                   systemName);
        return;
    }

    std::optional<std::string> appliedConfigStr;
    std::optional<bool> locationIndicatorActive;
    std::optional<uint64_t> speedLimitMHz;
    std::optional<bool> speedLocked;
    std::optional<nlohmann::json::object_t> operatingSpeedRange;
    if (!json_util::readJsonPatch(
            req, asyncResp->res,                                  //
            "AppliedOperatingConfig/@odata.id", appliedConfigStr, //
            "LocationIndicatorActive", locationIndicatorActive,   //
            "SpeedLimitMHz", speedLimitMHz,                       //
            "SpeedLocked", speedLocked,                           //
            "OperatingSpeedRangeMHz", operatingSpeedRange         //
            ))
    {
        return;
    }
    std::optional<boost::urls::url> appliedConfigUri;
    if (appliedConfigStr)
    {
        boost::system::result<boost::urls::url> parsed =
            boost::urls::parse_relative_ref(*appliedConfigStr);
        if (!parsed)
        {
            messages::propertyValueFormatError(
                asyncResp->res, *appliedConfigStr, "AppliedOperatingConfig");
            return;
        }
        appliedConfigUri = std::move(*parsed);
    }

    std::optional<uint64_t> settingMinMHz;
    std::optional<uint64_t> settingMaxMHz;
    if (operatingSpeedRange)
    {
        if (!json_util::readJsonObject(*operatingSpeedRange, asyncResp->res, //
                                       "SettingMin", settingMinMHz,          //
                                       "SettingMax", settingMaxMHz           //
                                       ))
        {
            return;
        }
    }

    const bool hasLockGroup = speedLimitMHz || speedLocked;
    const bool hasRangeGroup = settingMinMHz || settingMaxMHz;

    if (hasLockGroup && hasRangeGroup)
    {
        messages::propertyValueConflict(asyncResp->res, "SpeedLimitMHz",
                                        "OperatingSpeedRangeMHz");
        return;
    }

    std::optional<uint64_t> requestedSpeedLimitMinHz;
    std::optional<uint64_t> requestedSpeedLimitMaxHz;
    std::optional<std::string> minRedfishPropertyName;
    std::optional<std::string> maxRedfishPropertyName;

    if (hasLockGroup)
    {
        if (!speedLimitMHz || !speedLocked)
        {
            messages::propertyMissing(
                asyncResp->res,
                !speedLimitMHz ? "SpeedLimitMHz" : "SpeedLocked");
            return;
        }
        const std::optional<uint64_t> limitHz =
            speedLimitMhzToHz(asyncResp->res, "SpeedLimitMHz", *speedLimitMHz);
        if (!limitHz)
        {
            return;
        }
        if (*speedLocked)
        {
            // Lock at the requested limit: write Min = Max = limit.
            requestedSpeedLimitMinHz = limitHz;
            requestedSpeedLimitMaxHz = limitHz;
            minRedfishPropertyName = "SpeedLimitMHz";
            maxRedfishPropertyName = "SpeedLimitMHz";
        }
        else
        {
            // Unlock with new max: write only Max; the daemon fills Min from
            // the cached request or hardware MIN_GRAPHICS_CLOCK_LIMIT.
            requestedSpeedLimitMaxHz = limitHz;
            maxRedfishPropertyName = "SpeedLimitMHz";
        }
    }
    else if (hasRangeGroup)
    {
        if (settingMinMHz)
        {
            requestedSpeedLimitMinHz = speedLimitMhzToHz(
                asyncResp->res, "OperatingSpeedRangeMHz/SettingMin",
                *settingMinMHz);
            if (!requestedSpeedLimitMinHz)
            {
                return;
            }
            minRedfishPropertyName = "OperatingSpeedRangeMHz/SettingMin";
        }
        if (settingMaxMHz)
        {
            requestedSpeedLimitMaxHz = speedLimitMhzToHz(
                asyncResp->res, "OperatingSpeedRangeMHz/SettingMax",
                *settingMaxMHz);
            if (!requestedSpeedLimitMaxHz)
            {
                return;
            }
            maxRedfishPropertyName = "OperatingSpeedRangeMHz/SettingMax";
        }
    }

    // Check for 404 and find matching D-Bus object, then run
    // property patch handlers if that all succeeds.
    getProcessorObject(
        asyncResp, processorId,
        std::bind_front(doPatchProcessor, asyncResp, processorId,
                        appliedConfigUri, locationIndicatorActive,
                        requestedSpeedLimitMinHz, requestedSpeedLimitMaxHz,
                        std::move(minRedfishPropertyName),
                        std::move(maxRedfishPropertyName)));
}

inline void handleProcessorCollectionGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& systemName)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }
    if constexpr (BMCWEB_EXPERIMENTAL_REDFISH_MULTI_COMPUTER_SYSTEM)
    {
        // Option currently returns no systems.  TBD
        messages::resourceNotFound(asyncResp->res, "ComputerSystem",
                                   systemName);
        return;
    }

    if (systemName != BMCWEB_REDFISH_SYSTEM_URI_NAME)
    {
        messages::resourceNotFound(asyncResp->res, "ComputerSystem",
                                   systemName);
        return;
    }

    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/ProcessorCollection/ProcessorCollection.json>; rel=describedby");

    asyncResp->res.jsonValue["@odata.type"] =
        "#ProcessorCollection.ProcessorCollection";
    asyncResp->res.jsonValue["Name"] = "Processor Collection";

    asyncResp->res.jsonValue["@odata.id"] = std::format(
        "/redfish/v1/Systems/{}/Processors", BMCWEB_REDFISH_SYSTEM_URI_NAME);

    collection_util::getCollectionMembers(
        asyncResp,
        boost::urls::format("/redfish/v1/Systems/{}/Processors",
                            BMCWEB_REDFISH_SYSTEM_URI_NAME),
        processorInterfaces, "/xyz/openbmc_project/inventory");
}

inline void requestRoutesProcessor(App& app)
{
    /**
     * Functions triggers appropriate requests on DBus
     */
    BMCWEB_ROUTE(app, "/redfish/v1/Systems/<str>/Processors/")
        .privileges(redfish::privileges::headProcessorCollection)
        .methods(boost::beast::http::verb::head)(
            std::bind_front(handleProcessorCollectionHead, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Systems/<str>/Processors/")
        .privileges(redfish::privileges::getProcessorCollection)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handleProcessorCollectionGet, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Systems/<str>/Processors/<str>/")
        .privileges(redfish::privileges::headProcessor)
        .methods(boost::beast::http::verb::head)(
            std::bind_front(handleProcessorHead, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Systems/<str>/Processors/<str>/")
        .privileges(redfish::privileges::getProcessor)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handleProcessorGet, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Systems/<str>/Processors/<str>/")
        .privileges(redfish::privileges::patchProcessor)
        .methods(boost::beast::http::verb::patch)(
            std::bind_front(handleProcessorPatch, std::ref(app)));
}

} // namespace redfish
