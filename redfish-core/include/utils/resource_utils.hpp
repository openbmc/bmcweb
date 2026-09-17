// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "generated/enums/resource.hpp"
#include "logging.hpp"

#include <asm-generic/errno.h>

#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <functional>
#include <memory>
#include <string>

namespace redfish
{
namespace resource_utils
{

/**
 * @brief D-Bus derived inputs used to compute Status.State.
 *
 * Every field defaults to true, which is the value used when the backing
 * D-Bus interface is not implemented.
 */
struct ResourceStateInputs
{
    bool present = true;
    bool available = true;
    bool enabled = true;
};

/**
 * @brief Fetches resource status.health from DBus interfaces
 *
 */
inline void determineResourceHealth(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const nlohmann::json::json_pointer& jsonPtr, bool functional)
{
    BMCWEB_LOG_DEBUG("determineResourceHealth");

    if (!functional)
    {
        asyncResp->res.jsonValue[jsonPtr]["Status"]["Health"] =
            resource::Health::Critical;
    }
    else
    {
        asyncResp->res.jsonValue[jsonPtr]["Status"]["Health"] =
            resource::Health::OK;
    }
}

/**
 * @brief Maps the inputs to a Status.State.
 *
 * Priority: Absent > UnavailableOffline > Disabled > Enabled
 */
inline resource::State toResourceState(const ResourceStateInputs& inputs)
{
    if (!inputs.present)
    {
        return resource::State::Absent;
    }
    if (!inputs.available)
    {
        return resource::State::UnavailableOffline;
    }
    if (!inputs.enabled)
    {
        return resource::State::Disabled;
    }
    return resource::State::Enabled;
}

inline void determineResourceState(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const ResourceStateInputs& inputs,
    const nlohmann::json::json_pointer& jsonPtr)
{
    BMCWEB_LOG_DEBUG("determineResourceState");
    asyncResp->res.jsonValue[jsonPtr]["Status"]["State"] =
        toResourceState(inputs);
}

inline void getStatusEnabledState(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const nlohmann::json::json_pointer& jsonPtr, ResourceStateInputs inputs,
    const boost::system::error_code& ec, bool enabled)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for {}, ec {}", "Enabled",
                             ec.value());
            messages::internalError(asyncResp->res);
            return;
        }
        // Interface is missing, keep the default of true
        enabled = true;
    }
    inputs.enabled = enabled;
    determineResourceState(asyncResp, inputs, jsonPtr);
}

inline void getStatusAvailableState(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path,
    const nlohmann::json::json_pointer& jsonPtr, ResourceStateInputs inputs,
    const boost::system::error_code& ec, bool available)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for {}, ec {}", "Available",
                             ec.value());
            messages::internalError(asyncResp->res);
            return;
        }
        // Interface is missing, keep the default of true
        available = true;
    }
    inputs.available = available;
    dbus::utility::getProperty<bool>(
        *crow::connections::systemBus, service, path,
        "xyz.openbmc_project.Object.Enable", "Enabled",
        std::bind_front(getStatusEnabledState, asyncResp, jsonPtr, inputs));
}

inline void getStatusPresentState(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path,
    const nlohmann::json::json_pointer& jsonPtr,
    const boost::system::error_code& ec, bool present)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for {}, ec {}", "Present",
                             ec.value());
            messages::internalError(asyncResp->res);
            return;
        }
        // Interface is missing, keep the default of true
        present = true;
    }
    ResourceStateInputs inputs;
    inputs.present = present;
    dbus::utility::getProperty<bool>(
        *crow::connections::systemBus, service, path,
        "xyz.openbmc_project.State.Decorator.Availability", "Available",
        std::bind_front(getStatusAvailableState, asyncResp, service, path,
                        jsonPtr, inputs));
}

inline void getResourceState(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path,
    const nlohmann::json::json_pointer& jsonPtr)
{
    BMCWEB_LOG_DEBUG("getResourceState");
    dbus::utility::getProperty<bool>(
        *crow::connections::systemBus, service, path,
        "xyz.openbmc_project.Inventory.Item", "Present",
        std::bind_front(getStatusPresentState, asyncResp, service, path,
                        jsonPtr));
}

/*
 * @brief Retrieves the status.state of the first service that implements
 * Inventory.Item, State.Decorator.Availability, or Object.Enable. If no service
 * implements these interfaces, it will default to Status.State Enabled
 *
 * @param[in] asyncResp AsyncResp object to update
 * @param[in] services Map of services to interfaces
 * @param[in] path D-Bus object path
 * @param[in] jsonPtr JSON pointer to where the parent JSON object is
 */
inline void getResourceState(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const dbus::utility::MapperServiceMap& services, const std::string& path,
    const nlohmann::json::json_pointer& jsonPtr)
{
    for (const auto& [serviceName, interfaces] : services)
    {
        for (const auto& interface : interfaces)
        {
            if (interface == "xyz.openbmc_project.Inventory.Item" ||
                interface ==
                    "xyz.openbmc_project.State.Decorator.Availability" ||
                interface == "xyz.openbmc_project.Object.Enable")
            {
                getResourceState(asyncResp, serviceName, path, jsonPtr);
                return;
            }
        }
    }
    asyncResp->res.jsonValue[jsonPtr]["Status"]["State"] =
        resource::State::Enabled;
}

inline void afterGetResourceHealth(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const nlohmann::json::json_pointer& jsonPtr,
    const boost::system::error_code& ec, bool functional)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for {}, ec {}", "Functional",
                             ec.value());
            messages::internalError(asyncResp->res);
            return;
        }
        // Interface missing, default to OK
        functional = true;
    }
    determineResourceHealth(asyncResp, jsonPtr, functional);
}

/*
 * @brief Retrieves the status of the resource's status.health
 *
 * Queries interface:
 * - xyz.openbmc_project.State.Decorator.OperationalStatus::Functional
 */
inline void getResourceHealth(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path,
    const nlohmann::json::json_pointer& jsonPtr)
{
    dbus::utility::getProperty<bool>(
        *crow::connections::systemBus, service, path,
        "xyz.openbmc_project.State.Decorator.OperationalStatus", "Functional",
        std::bind_front(afterGetResourceHealth, asyncResp, jsonPtr));
}

/*
 * @brief Retrieves the status.health of the first service that implements
 * State.Decorator.OperationalStatus. If no service implements the interface,
 * it will default to Status.Health OK
 *
 * @param[in] asyncResp AsyncResp object to update
 * @param[in] services Map of services to interfaces
 * @param[in] path D-Bus object path
 * @param[in] jsonPtr JSON pointer to where the parent JSON object is
 */
inline void getResourceHealth(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const dbus::utility::MapperServiceMap& services, const std::string& path,
    const nlohmann::json::json_pointer& jsonPtr)
{
    for (const auto& [serviceName, interfaces] : services)
    {
        for (const auto& interface : interfaces)
        {
            if (interface ==
                "xyz.openbmc_project.State.Decorator.OperationalStatus")
            {
                getResourceHealth(asyncResp, serviceName, path, jsonPtr);
                return;
            }
        }
    }
    asyncResp->res.jsonValue[jsonPtr]["Status"]["Health"] =
        resource::Health::OK;
}

} // namespace resource_utils
} // namespace redfish
