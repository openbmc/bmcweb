// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "logging.hpp"

#include <sdbusplus/message/native_types.hpp>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace redfish
{
namespace power_utils
{
inline void afterGetPowerCapObject(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::function<void(const boost::system::error_code& ec,
                             const std::string& service,
                             const std::string& controlPath)>& callback,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec || subtree.empty())
    {
        callback(ec, {}, {});
        return;
    }

    if (subtree.size() > 1)
    {
        BMCWEB_LOG_ERROR(
            "More than one Power.Cap control in controlled_by association");
        messages::internalError(asyncResp->res);
        return;
    }

    const auto& [controlPath, serviceMap] = subtree.front();
    callback(ec, serviceMap.begin()->first, controlPath);
}

inline void getPowerCapObject(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& objectPath,
    const std::function<void(const boost::system::error_code& ec,
                             const std::string& service,
                             const std::string& controlPath)>& callback)
{
    BMCWEB_LOG_DEBUG("getPowerCapObject: {}", objectPath);

    sdbusplus::object_path associationPath(objectPath);
    associationPath /= "controlled_by";
    constexpr std::array<std::string_view, 1> powerCapInterface = {
        "xyz.openbmc_project.Control.Power.Cap"};
    dbus::utility::getAssociatedSubTree(
        associationPath, sdbusplus::object_path("/xyz/openbmc_project/control"),
        0, powerCapInterface,
        std::bind_front(afterGetPowerCapObject, asyncResp, callback));
}

} // namespace power_utils
} // namespace redfish
