// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "app.hpp"
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "generated/enums/resource.hpp"
#include "http_request.hpp"
#include "logging.hpp"
#include "power_supply.hpp"
#include "query.hpp"
#include "registries/privilege_registry.hpp"
#include "utils/chassis_utils.hpp"
#include "utils/dbus_utils.hpp"

#include <asm-generic/errno.h>

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/format.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/message/native_types.hpp>
#include <sdbusplus/unpack_properties.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace redfish
{

/**
 * @brief Sums the PowerCapacityWatts of the power supplies in a chassis.
 *
 * One instance is shared by every asynchronous per-PSU D-Bus read. When the
 * last read completes and releases its reference, the destructor stores the
 * total in the response.
 */
struct PowerSubsystemCapacity
{
    explicit PowerSubsystemCapacity(
        const std::shared_ptr<bmcweb::AsyncResp>& asyncRespIn) :
        asyncResp(asyncRespIn)
    {}

    PowerSubsystemCapacity(const PowerSubsystemCapacity&) = delete;
    PowerSubsystemCapacity& operator=(const PowerSubsystemCapacity&) = delete;
    PowerSubsystemCapacity(PowerSubsystemCapacity&&) = delete;
    PowerSubsystemCapacity& operator=(PowerSubsystemCapacity&&) = delete;

    ~PowerSubsystemCapacity()
    {
        // Only set CapacityWatts if at least one present PSU had a known
        // rating, no present PSU had an unknown/invalid rating, and the
        // response is ok.
        if (found && !invalid &&
            asyncResp->res.result() == boost::beast::http::status::ok)
        {
            asyncResp->res.jsonValue["CapacityWatts"] = totalWatts;
        }
    }

    std::shared_ptr<bmcweb::AsyncResp> asyncResp;
    uint64_t totalWatts = 0;
    bool found = false;
    bool invalid = false;
};

inline void afterGetPowerSupplyCapacity(
    const std::shared_ptr<PowerSubsystemCapacity>& capacity,
    const boost::system::error_code& ec, uint64_t value)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for PowerCapacityWatts {}",
                             ec.value());
            messages::internalError(capacity->asyncResp->res);
        }
        capacity->invalid = true;
        return;
    }
    // The PDI default is maxint (unknown). If any present PSU is unknown,
    // do not report a partial sum.
    if (value == std::numeric_limits<uint64_t>::max())
    {
        capacity->invalid = true;
        return;
    }
    capacity->totalWatts += value;
    capacity->found = true;
}

inline void afterGetPowerSupplyPresent(
    const std::shared_ptr<PowerSubsystemCapacity>& capacity,
    const std::string& service, const std::string& path,
    const boost::system::error_code& ec, bool present)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for Present {}", ec.value());
            messages::internalError(capacity->asyncResp->res);
            capacity->invalid = true;
            return;
        }
        // Interface is missing, default to true for Present
        present = true;
    }

    if (!present)
    {
        // Physically removed power supply is not counted towards capacity
        return;
    }

    dbus::utility::getProperty<uint64_t>(
        service, path,
        "xyz.openbmc_project.Inventory.Decorator.PowerAttributes",
        "PowerCapacityWatts",
        std::bind_front(afterGetPowerSupplyCapacity, capacity));
}

inline void afterGetPowerSupplies(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for PowerSupplies {}",
                             ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }

    auto capacity = std::make_shared<PowerSubsystemCapacity>(asyncResp);
    for (const auto& [path, serviceMap] : subtree)
    {
        if (serviceMap.empty())
        {
            continue;
        }
        const std::string& service = serviceMap.begin()->first;
        dbus::utility::getProperty<bool>(
            service, path, "xyz.openbmc_project.Inventory.Item", "Present",
            std::bind_front(afterGetPowerSupplyPresent, capacity, service,
                            path));
    }
}

inline void getPowerSubsystemCapacity(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId)
{
    dbus::utility::getAssociatedSubTreeById(
        chassisId, "/xyz/openbmc_project/inventory", chassisInterfaces,
        "powered_by", powerSupplyInterface,
        std::bind_front(afterGetPowerSupplies, asyncResp));
}

constexpr std::string_view allocationPowerCapInterface =
    "xyz.openbmc_project.Control.Power.Cap";
constexpr std::string_view allocationPowerCapLimitsInterface =
    "xyz.openbmc_project.Control.Power.CapLimits";

/**
 * @brief Values read from the power cap objects that control a chassis.
 *
 * xyz.openbmc_project.Control.Power.Cap holds the user settings (PowerCap and
 * PowerCapEnable). xyz.openbmc_project.Control.Power.CapLimits holds the
 * read-only limits (MaxPowerCapValue). The interfaces can be implemented by
 * one object or by separate objects, and MaxPowerCapValue may also still be
 * present on Power.Cap, so every value is optional.
 */
struct PowerCapAllocationValues
{
    std::optional<uint32_t> capLimitsMax;
    std::optional<uint32_t> capMax;
    std::optional<uint32_t> powerCap;
    std::optional<bool> powerCapEnable;
};

constexpr uint32_t unknownPowerCapValue = std::numeric_limits<uint32_t>::max();

/**
 * @brief Sets one Allocation property to a power cap value.
 *
 * Nothing is set if the value was not read. A value of UINT32_MAX is the PDI
 * default meaning unknown, and is reported as null.
 */
inline void setAllocationWatts(nlohmann::json& json, const char* name,
                               const std::optional<uint32_t>& watts)
{
    if (!watts)
    {
        return;
    }
    if (*watts == unknownPowerCapValue)
    {
        json["Allocation"][name] = nullptr;
        return;
    }
    json["Allocation"][name] = *watts;
}

/**
 * @brief Fills in PowerSubsystem Allocation from the power cap values.
 *
 * RequestedWatts is the max power cap. AllocatedWatts is PowerCap if
 * PowerCapEnable is true, otherwise the max power cap. The max prefers the
 * CapLimits value and falls back to the Cap value. A value of UINT32_MAX is
 * the PDI default meaning unknown, and is reported as null.
 */
inline void setAllocation(nlohmann::json& json,
                          const PowerCapAllocationValues& values)
{
    // Prefer the CapLimits max, and fall back to the Cap max if CapLimits is
    // missing or unknown.
    std::optional<uint32_t> max = values.capLimitsMax;
    if ((!max || *max == unknownPowerCapValue) && values.capMax)
    {
        max = values.capMax;
    }

    std::optional<uint32_t> allocated = max;
    if (values.powerCapEnable && *values.powerCapEnable)
    {
        allocated = values.powerCap;
    }

    setAllocationWatts(json, "RequestedWatts", max);
    setAllocationWatts(json, "AllocatedWatts", allocated);
}

/**
 * @brief Collects the values from every power cap read for a chassis.
 *
 * One instance is shared by each asynchronous D-Bus read. When the last read
 * completes and releases its reference, the destructor stores Allocation in
 * the response. Reading everything first avoids the result depending on
 * which read finishes first.
 */
struct PowerSubsystemAllocation
{
    explicit PowerSubsystemAllocation(
        const std::shared_ptr<bmcweb::AsyncResp>& asyncRespIn) :
        asyncResp(asyncRespIn)
    {}

    PowerSubsystemAllocation(const PowerSubsystemAllocation&) = delete;
    PowerSubsystemAllocation& operator=(const PowerSubsystemAllocation&) =
        delete;
    PowerSubsystemAllocation(PowerSubsystemAllocation&&) = delete;
    PowerSubsystemAllocation& operator=(PowerSubsystemAllocation&&) = delete;

    ~PowerSubsystemAllocation()
    {
        if (asyncResp->res.result() == boost::beast::http::status::ok)
        {
            setAllocation(asyncResp->res.jsonValue, values);
        }
    }

    std::shared_ptr<bmcweb::AsyncResp> asyncResp;
    PowerCapAllocationValues values;
};

inline void afterGetAllocationPowerCapProperties(
    const std::shared_ptr<PowerSubsystemAllocation>& allocation,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for Power.Cap: {}", ec);
            messages::internalError(allocation->asyncResp->res);
        }
        return;
    }

    const uint32_t* maxPowerCapValue = nullptr;
    const uint32_t* powerCap = nullptr;
    const bool* powerCapEnable = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "MaxPowerCapValue",
        maxPowerCapValue, "PowerCap", powerCap, "PowerCapEnable",
        powerCapEnable);

    if (!success)
    {
        messages::internalError(allocation->asyncResp->res);
        return;
    }

    if (maxPowerCapValue != nullptr)
    {
        allocation->values.capMax = *maxPowerCapValue;
    }
    if (powerCap != nullptr)
    {
        allocation->values.powerCap = *powerCap;
    }
    if (powerCapEnable != nullptr)
    {
        allocation->values.powerCapEnable = *powerCapEnable;
    }
}

inline void afterGetAllocationPowerCapLimitsProperties(
    const std::shared_ptr<PowerSubsystemAllocation>& allocation,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for Power.CapLimits: {}", ec);
            messages::internalError(allocation->asyncResp->res);
        }
        return;
    }

    const uint32_t* maxPowerCapValue = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "MaxPowerCapValue",
        maxPowerCapValue);

    if (!success)
    {
        messages::internalError(allocation->asyncResp->res);
        return;
    }

    if (maxPowerCapValue != nullptr)
    {
        allocation->values.capLimitsMax = *maxPowerCapValue;
    }
}

inline void afterGetAllocationPowerCapObjects(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("D-Bus response error {}", ec);
            messages::internalError(asyncResp->res);
        }
        return;
    }

    // Each interface may be implemented by only one controlling object, so
    // the value for a chassis is never ambiguous.
    size_t capCount = 0;
    size_t capLimitsCount = 0;
    for (const auto& [path, serviceMap] : subtree)
    {
        for (const auto& [service, interfaces] : serviceMap)
        {
            for (const std::string& interface : interfaces)
            {
                capCount += static_cast<size_t>(
                    interface == allocationPowerCapInterface);
                capLimitsCount += static_cast<size_t>(
                    interface == allocationPowerCapLimitsInterface);
            }
        }
    }
    if (capCount > 1 || capLimitsCount > 1)
    {
        BMCWEB_LOG_ERROR(
            "More than one Power.Cap or Power.CapLimits control in controlled_by association");
        messages::internalError(asyncResp->res);
        return;
    }

    auto allocation = std::make_shared<PowerSubsystemAllocation>(asyncResp);
    for (const auto& [path, serviceMap] : subtree)
    {
        for (const auto& [service, interfaces] : serviceMap)
        {
            for (const std::string& interface : interfaces)
            {
                if (interface == allocationPowerCapInterface)
                {
                    dbus::utility::getAllProperties(
                        service, path, interface,
                        std::bind_front(afterGetAllocationPowerCapProperties,
                                        allocation));
                }
                else if (interface == allocationPowerCapLimitsInterface)
                {
                    dbus::utility::getAllProperties(
                        service, path, interface,
                        std::bind_front(
                            afterGetAllocationPowerCapLimitsProperties,
                            allocation));
                }
            }
        }
    }
}

inline void getPowerSubsystemAllocation(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisPath)
{
    sdbusplus::object_path associationPath(chassisPath);
    associationPath /= "controlled_by";
    constexpr std::array<std::string_view, 2> powerCapInterfaces = {
        allocationPowerCapInterface, allocationPowerCapLimitsInterface};
    dbus::utility::getAssociatedSubTree(
        associationPath, sdbusplus::object_path("/xyz/openbmc_project/control"),
        0, powerCapInterfaces,
        std::bind_front(afterGetAllocationPowerCapObjects, asyncResp));
}

inline void doPowerSubsystemCollection(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId,
    const std::optional<std::string>& validChassisPath)
{
    if (!validChassisPath)
    {
        messages::resourceNotFound(asyncResp->res, "Chassis", chassisId);
        return;
    }

    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/PowerSubsystem/PowerSubsystem.json>; rel=describedby");
    asyncResp->res.jsonValue["@odata.type"] =
        "#PowerSubsystem.v1_1_0.PowerSubsystem";
    asyncResp->res.jsonValue["Name"] = "Power Subsystem";
    asyncResp->res.jsonValue["Id"] = "PowerSubsystem";
    asyncResp->res.jsonValue["@odata.id"] =
        boost::urls::format("/redfish/v1/Chassis/{}/PowerSubsystem", chassisId);
    asyncResp->res.jsonValue["Status"]["State"] = resource::State::Enabled;
    asyncResp->res.jsonValue["Status"]["Health"] = resource::Health::OK;
    asyncResp->res.jsonValue["PowerSupplies"]["@odata.id"] =
        boost::urls::format(
            "/redfish/v1/Chassis/{}/PowerSubsystem/PowerSupplies", chassisId);
}

inline void doPowerSubsystemCollectionHead(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId,
    const std::optional<std::string>& validChassisPath)
{
    if (!validChassisPath)
    {
        messages::resourceNotFound(asyncResp->res, "Chassis", chassisId);
        return;
    }
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/PowerSubsystem/PowerSubsystem.json>; rel=describedby");
}

inline void handlePowerSubsystemCollectionHead(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    redfish::chassis_utils::getValidChassisPath(
        asyncResp, chassisId,
        std::bind_front(doPowerSubsystemCollectionHead, asyncResp, chassisId));
}

inline void afterGetValidChassisPathForGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId,
    const std::optional<std::string>& validChassisPath)
{
    doPowerSubsystemCollection(asyncResp, chassisId, validChassisPath);
    if (!validChassisPath)
    {
        return;
    }
    // D-Bus lookups live here, not in doPowerSubsystemCollection, so that the
    // unit test for the static properties does not need a D-Bus connection.
    getPowerSubsystemCapacity(asyncResp, chassisId);
    getPowerSubsystemAllocation(asyncResp, *validChassisPath);
}

inline void handlePowerSubsystemCollectionGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    redfish::chassis_utils::getValidChassisPath(
        asyncResp, chassisId,
        std::bind_front(afterGetValidChassisPathForGet, asyncResp, chassisId));
}

inline void requestRoutesPowerSubsystem(App& app)
{
    BMCWEB_ROUTE(app, "/redfish/v1/Chassis/<str>/PowerSubsystem/")
        .privileges(redfish::privileges::headPowerSubsystem)
        .methods(boost::beast::http::verb::head)(
            std::bind_front(handlePowerSubsystemCollectionHead, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Chassis/<str>/PowerSubsystem/")
        .privileges(redfish::privileges::getPowerSubsystem)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handlePowerSubsystemCollectionGet, std::ref(app)));
}

} // namespace redfish
