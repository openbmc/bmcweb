// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "logging.hpp"
#include "utils/chassis_utils.hpp"

#include <asm-generic/errno.h>

#include <boost/system/error_code.hpp>
#include <boost/url/format.hpp>
#include <boost/url/url.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace redfish
{
static constexpr std::array<std::string_view, 1> powerSupplyInterface = {
    "xyz.openbmc_project.Inventory.Item.PowerSupply"};

namespace power_supply_utils
{

/**
 * @brief Builds the power supply URI from the contained_by response and
 * invokes callback with it.
 */
inline void afterGetPowerSupplyContainedBy(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& powerSupplyPath,
    const std::function<void(const boost::urls::url& powerSupplyUri)>& callback,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& containingChassisPaths)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error {}", ec);
            messages::internalError(asyncResp->res);
        }
        return;
    }
    // The power supply URI is under the one chassis that contains it
    if (containingChassisPaths.size() != 1)
    {
        BMCWEB_LOG_ERROR("{} is contained by {} chassis, not 1",
                         powerSupplyPath, containingChassisPaths.size());
        return;
    }

    std::string powerSupplyId =
        sdbusplus::object_path(powerSupplyPath).filename();
    std::string containingChassisId =
        sdbusplus::object_path(containingChassisPaths[0]).filename();
    if (powerSupplyId.empty() || containingChassisId.empty())
    {
        BMCWEB_LOG_WARNING("Malformed power supply path {} or Chassis path {}",
                           powerSupplyPath, containingChassisPaths[0]);
        return;
    }

    callback(boost::urls::format(
        "/redfish/v1/Chassis/{}/PowerSubsystem/PowerSupplies/{}",
        containingChassisId, powerSupplyId));
}

/**
 * @brief Get the URI of a power supply, which is under the chassis that
 * contains it
 *
 * @param[in] asyncResp       Async response object
 * @param[in] powerSupplyPath D-Bus object path of the power supply
 * @param[in] callback        Called with the power supply URI; not called if
 *                            the power supply is not contained by exactly one
 *                            chassis
 */
inline void getPowerSupplyUri(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& powerSupplyPath,
    const std::function<void(const boost::urls::url& powerSupplyUri)>& callback)
{
    dbus::utility::getAssociatedSubTreePaths(
        powerSupplyPath + "/contained_by",
        sdbusplus::object_path("/xyz/openbmc_project/inventory"), 0,
        chassisInterfaces,
        std::bind_front(afterGetPowerSupplyContainedBy, asyncResp,
                        powerSupplyPath, callback));
}

} // namespace power_supply_utils
} // namespace redfish
