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
#include "utils/power_utils.hpp"

#include <asm-generic/errno.h>

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/format.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/unpack_properties.hpp>

#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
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

inline void afterGetAllocationPowerCapProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for Power.Cap: {}", ec);
            messages::internalError(asyncResp->res);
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
        messages::internalError(asyncResp->res);
        return;
    }

    constexpr uint32_t invalidPowerCapValue =
        std::numeric_limits<uint32_t>::max();

    nlohmann::json::object_t allocation;

    // RequestedWatts is the maximum power cap.
    if (maxPowerCapValue != nullptr &&
        *maxPowerCapValue != invalidPowerCapValue)
    {
        allocation["RequestedWatts"] = *maxPowerCapValue;
    }

    // AllocatedWatts is the user power cap if it is enabled, otherwise the
    // maximum power cap.
    const uint32_t* allocated = maxPowerCapValue;
    if (powerCapEnable != nullptr && *powerCapEnable)
    {
        allocated = powerCap;
    }
    if (allocated != nullptr && *allocated != invalidPowerCapValue)
    {
        allocation["AllocatedWatts"] = *allocated;
    }

    if (!allocation.empty())
    {
        asyncResp->res.jsonValue["Allocation"] = std::move(allocation);
    }
}

inline void afterGetAllocationPowerCapObject(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, const std::string& service,
    const std::string& controlPath)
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

    if (service.empty() || controlPath.empty())
    {
        BMCWEB_LOG_DEBUG("No Power.Cap control object");
        return;
    }

    dbus::utility::getAllProperties(
        service, controlPath, "xyz.openbmc_project.Control.Power.Cap",
        std::bind_front(afterGetAllocationPowerCapProperties, asyncResp));
}

inline void getPowerSubsystemAllocation(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisPath)
{
    power_utils::getPowerCapObject(
        asyncResp, chassisPath,
        std::bind_front(afterGetAllocationPowerCapObject, asyncResp));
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
