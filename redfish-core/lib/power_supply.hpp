// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "bmcweb_config.h"

#include "app.hpp"
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "generated/enums/resource.hpp"
#include "http_request.hpp"
#include "led.hpp"
#include "logging.hpp"
#include "query.hpp"
#include "registries/privilege_registry.hpp"
#include "utils/asset_utils.hpp"
#include "utils/chassis_utils.hpp"
#include "utils/dbus_utils.hpp"
#include "utils/json_utils.hpp"
#include "utils/name_utils.hpp"
#include "utils/power_supply_utils.hpp"
#include "utils/resource_utils.hpp"
#include "utils/time_utils.hpp"

#include <asm-generic/errno.h>

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/format.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/unpack_properties.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace redfish
{

// A power supply is contained_by exactly one chassis, but can power several,
// so only containing gives each power supply one URI.
static constexpr std::string_view powerSupplyAssociation =
    BMCWEB_REDFISH_POWER_SUPPLY_CONTAINMENT ? "containing" : "powered_by";

inline void updatePowerSupplyList(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId,
    const dbus::utility::MapperGetSubTreePathsResponse& powerSupplyPaths)
{
    nlohmann::json& powerSupplyList = asyncResp->res.jsonValue["Members"];
    for (const std::string& powerSupplyPath : powerSupplyPaths)
    {
        std::string powerSupplyName =
            sdbusplus::object_path(powerSupplyPath).filename();
        if (powerSupplyName.empty())
        {
            continue;
        }

        nlohmann::json item = nlohmann::json::object();
        item["@odata.id"] = boost::urls::format(
            "/redfish/v1/Chassis/{}/PowerSubsystem/PowerSupplies/{}", chassisId,
            powerSupplyName);

        powerSupplyList.emplace_back(std::move(item));
    }
    asyncResp->res.jsonValue["Members@odata.count"] = powerSupplyList.size();
}

inline void doPowerSupplyCollection(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& subtreePaths)
{
    if (ec)
    {
        if (ec.value() == boost::system::errc::io_error)
        {
            BMCWEB_LOG_WARNING("Chassis not found");
            messages::resourceNotFound(asyncResp->res, "Chassis", chassisId);
            return;
        }
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error{}", ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/PowerSupplyCollection/PowerSupplyCollection.json>; rel=describedby");
    asyncResp->res.jsonValue["@odata.type"] =
        "#PowerSupplyCollection.PowerSupplyCollection";
    asyncResp->res.jsonValue["Name"] = "Power Supply Collection";
    asyncResp->res.jsonValue["@odata.id"] = boost::urls::format(
        "/redfish/v1/Chassis/{}/PowerSubsystem/PowerSupplies", chassisId);
    asyncResp->res.jsonValue["Description"] =
        "The collection of PowerSupply resource instances.";
    asyncResp->res.jsonValue["Members"] = nlohmann::json::array();
    asyncResp->res.jsonValue["Members@odata.count"] = 0;

    updatePowerSupplyList(asyncResp, chassisId, subtreePaths);
}

inline void doPowerSupplyCollectionHead(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId,
    const std::optional<std::string>& validChassisPath)
{
    if (!validChassisPath)
    {
        BMCWEB_LOG_WARNING("Chassis not found");
        messages::resourceNotFound(asyncResp->res, "Chassis", chassisId);
        return;
    }
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/PowerSupplyCollection/PowerSupplyCollection.json>; rel=describedby");
}

inline void handlePowerSupplyCollectionHead(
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
        std::bind_front(doPowerSupplyCollectionHead, asyncResp, chassisId));
}

inline void handlePowerSupplyCollectionGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    const std::string reqpath = "/xyz/openbmc_project/inventory";

    dbus::utility::getAssociatedSubTreePathsById(
        chassisId, reqpath, chassisInterfaces, powerSupplyAssociation,
        powerSupplyInterface,
        [asyncResp, chassisId](
            const boost::system::error_code& ec,
            const dbus::utility::MapperGetSubTreePathsResponse& subtreePaths) {
            doPowerSupplyCollection(asyncResp, chassisId, ec, subtreePaths);
        });
}

inline void requestRoutesPowerSupplyCollection(App& app)
{
    BMCWEB_ROUTE(app, "/redfish/v1/Chassis/<str>/PowerSubsystem/PowerSupplies/")
        .privileges(redfish::privileges::headPowerSupplyCollection)
        .methods(boost::beast::http::verb::head)(
            std::bind_front(handlePowerSupplyCollectionHead, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Chassis/<str>/PowerSubsystem/PowerSupplies/")
        .privileges(redfish::privileges::getPowerSupplyCollection)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handlePowerSupplyCollectionGet, std::ref(app)));
}

inline void afterGetValidPowerSupplyPath(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& powerSupplyId, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree,
    const std::function<void(const std::string& powerSupplyPath,
                             const std::string& service)>& callback)
{
    if (ec)
    {
        if (ec.value() == boost::system::errc::io_error)
        {
            // Not found
            callback(std::string(), std::string());
            return;
        }
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error{}", ec.value());
            messages::internalError(asyncResp->res);
            return;
        }
        callback(std::string(), std::string());
        return;
    }
    for (const auto& [objectPath, service] : subtree)
    {
        sdbusplus::object_path path(objectPath);
        if (path.filename() == powerSupplyId)
        {
            callback(path, service.begin()->first);
            return;
        }
    }

    BMCWEB_LOG_WARNING("Power supply not found: {}", powerSupplyId);
    messages::resourceNotFound(asyncResp->res, "PowerSupplies", powerSupplyId);
}

inline void getValidPowerSupplyPath(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& powerSupplyId,
    std::function<void(const std::string& powerSupplyPath,
                       const std::string& service)>&& callback)
{
    const std::string reqpath = "/xyz/openbmc_project/inventory";

    dbus::utility::getAssociatedSubTreeById(
        chassisId, reqpath, chassisInterfaces, powerSupplyAssociation,
        powerSupplyInterface,
        [asyncResp, chassisId, powerSupplyId, callback{std::move(callback)}](
            const boost::system::error_code& ec,
            const dbus::utility::MapperGetSubTreeResponse& subtree) {
            afterGetValidPowerSupplyPath(asyncResp, powerSupplyId, ec, subtree,
                                         callback);
        });
}

inline void afterGetPowerSupplyAsset(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& propertiesList)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for Asset {}", ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }

    asset_utils::extractAssetInfo(asyncResp, ""_json_pointer, propertiesList,
                                  true);

    const std::string* buildDate = nullptr;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), propertiesList, "BuildDate",
        buildDate);
    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (buildDate != nullptr)
    {
        time_utils::productionDateReport(asyncResp->res, *buildDate);
    }
}

inline void getPowerSupplyAsset(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path)
{
    dbus::utility::getAllProperties(
        service, path, "xyz.openbmc_project.Inventory.Decorator.Asset",
        std::bind_front(afterGetPowerSupplyAsset, asyncResp));
}

inline void afterGetPowerSupplyFirmwareVersion(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, const std::string& value)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for FirmwareVersion {}",
                             ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }
    asyncResp->res.jsonValue["FirmwareVersion"] = value;
}

inline void getPowerSupplyFirmwareVersion(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path)
{
    dbus::utility::getProperty<std::string>(
        service, path, "xyz.openbmc_project.Software.Version", "Version",
        std::bind_front(afterGetPowerSupplyFirmwareVersion, asyncResp));
}

inline void afterGetPowerSupplyLocation(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, const std::string& value)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for Location {}", ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }
    asyncResp->res.jsonValue["Location"]["PartLocation"]["ServiceLabel"] =
        value;
}

inline void getPowerSupplyLocation(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path)
{
    dbus::utility::getProperty<std::string>(
        service, path, "xyz.openbmc_project.Inventory.Decorator.LocationCode",
        "LocationCode",
        std::bind_front(afterGetPowerSupplyLocation, asyncResp));
}

inline void handlePowerCapacityResponse(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, uint64_t value)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for PowerCapacityWatts {}",
                             ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }
    // The PDI default is maxint (unknown); omit from Redfish if unset
    if (value == std::numeric_limits<uint64_t>::max())
    {
        return;
    }
    asyncResp->res.jsonValue["PowerCapacityWatts"] = value;
}

inline void getPowerSupplyCapacity(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& service, const std::string& path)
{
    dbus::utility::getProperty<uint64_t>(
        service, path,
        "xyz.openbmc_project.Inventory.Decorator.PowerAttributes",
        "PowerCapacityWatts",
        std::bind_front(handlePowerCapacityResponse, asyncResp));
}

inline void handleGetEfficiencyResponse(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec, uint32_t value)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for DeratingFactor {}",
                             ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }
    // The PDI default value is 0, if it hasn't been set leave off
    if (value == 0)
    {
        return;
    }

    nlohmann::json::array_t efficiencyRatings;
    nlohmann::json::object_t efficiencyPercent;
    efficiencyPercent["EfficiencyPercent"] = value;
    efficiencyRatings.emplace_back(std::move(efficiencyPercent));
    asyncResp->res.jsonValue["EfficiencyRatings"] =
        std::move(efficiencyRatings);
}

inline void handlePowerSupplyAttributesSubTreeResponse(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        if (ec.value() != EBADR)
        {
            BMCWEB_LOG_ERROR("DBUS response error for EfficiencyPercent {}",
                             ec.value());
            messages::internalError(asyncResp->res);
        }
        return;
    }

    if (subtree.empty())
    {
        BMCWEB_LOG_DEBUG("Can't find Power Supply Attributes!");
        return;
    }

    if (subtree.size() != 1)
    {
        BMCWEB_LOG_ERROR(
            "Unexpected number of paths returned by getSubTree: {}",
            subtree.size());
        messages::internalError(asyncResp->res);
        return;
    }

    const auto& [path, serviceMap] = *subtree.begin();
    const auto& [service, interfaces] = *serviceMap.begin();
    dbus::utility::getProperty<uint32_t>(
        service, path, "xyz.openbmc_project.Control.PowerSupplyAttributes",
        "DeratingFactor",
        [asyncResp](const boost::system::error_code& ec1, uint32_t value) {
            handleGetEfficiencyResponse(asyncResp, ec1, value);
        });
}

inline void getEfficiencyPercent(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp)
{
    constexpr std::array<std::string_view, 1> efficiencyIntf = {
        "xyz.openbmc_project.Control.PowerSupplyAttributes"};

    dbus::utility::getSubTree(
        "/xyz/openbmc_project", 0, efficiencyIntf,
        [asyncResp](const boost::system::error_code& ec,
                    const dbus::utility::MapperGetSubTreeResponse& subtree) {
            handlePowerSupplyAttributesSubTreeResponse(asyncResp, ec, subtree);
        });
}

inline void afterGetPowerSupplyPowering(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& poweredChassisPaths)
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

    nlohmann::json::array_t poweringChassis;
    bool poweringOtherChassis = false;
    for (const std::string& poweredChassisPath : poweredChassisPaths)
    {
        std::string poweredChassisId =
            sdbusplus::object_path(poweredChassisPath).filename();
        if (poweredChassisId.empty())
        {
            BMCWEB_LOG_WARNING("Malformed powered Chassis path {}",
                               poweredChassisPath);
            continue;
        }
        if (poweredChassisId != chassisId)
        {
            poweringOtherChassis = true;
        }
        nlohmann::json::object_t link;
        link["@odata.id"] =
            boost::urls::format("/redfish/v1/Chassis/{}", poweredChassisId);
        poweringChassis.emplace_back(std::move(link));
    }
    // PoweringChassis shall not be present if the power supply powers only
    // its containing parent chassis, the one in the power supply URI
    if (!poweringOtherChassis)
    {
        return;
    }
    asyncResp->res.jsonValue["Links"]["PoweringChassis@odata.count"] =
        poweringChassis.size();
    asyncResp->res.jsonValue["Links"]["PoweringChassis"] =
        std::move(poweringChassis);
}

inline void getPowerSupplyPoweringChassis(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& powerSupplyPath)
{
    dbus::utility::getAssociatedSubTreePaths(
        powerSupplyPath + "/powering",
        sdbusplus::object_path("/xyz/openbmc_project/inventory"), 0,
        chassisInterfaces,
        std::bind_front(afterGetPowerSupplyPowering, asyncResp, chassisId));
}

inline void doPowerSupplyGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& powerSupplyId,
    const std::string& powerSupplyPath, const std::string& service)
{
    if (powerSupplyPath.empty() || service.empty())
    {
        BMCWEB_LOG_WARNING("PowerSupply not found");
        messages::resourceNotFound(asyncResp->res, "PowerSupply",
                                   powerSupplyId);
        return;
    }

    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/PowerSupply/PowerSupply.json>; rel=describedby");
    asyncResp->res.jsonValue["@odata.type"] = "#PowerSupply.v1_5_0.PowerSupply";
    asyncResp->res.jsonValue["Id"] = powerSupplyId;
    asyncResp->res.jsonValue["@odata.id"] = boost::urls::format(
        "/redfish/v1/Chassis/{}/PowerSubsystem/PowerSupplies/{}", chassisId,
        powerSupplyId);

    resource_utils::getResourceState(asyncResp, service, powerSupplyPath,
                                     ""_json_pointer);
    resource_utils::getResourceHealth(asyncResp, service, powerSupplyPath,
                                      ""_json_pointer);
    name_utils::getPrettyName(asyncResp, service, powerSupplyPath,
                              "Power Supply");
    getPowerSupplyAsset(asyncResp, service, powerSupplyPath);
    getPowerSupplyFirmwareVersion(asyncResp, service, powerSupplyPath);
    getPowerSupplyLocation(asyncResp, service, powerSupplyPath);
    getPowerSupplyCapacity(asyncResp, service, powerSupplyPath);
    getEfficiencyPercent(asyncResp);
    getLocationIndicatorActive(asyncResp, powerSupplyPath);
    getPowerSupplyPoweringChassis(asyncResp, chassisId, powerSupplyPath);
}

inline void doPowerSupplyHead(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& powerSupplyId, const std::string& powerSupplyPath,
    const std::string& service)
{
    if (powerSupplyPath.empty() || service.empty())
    {
        BMCWEB_LOG_WARNING("PowerSupply not found");
        messages::resourceNotFound(asyncResp->res, "PowerSupply",
                                   powerSupplyId);
        return;
    }
    asyncResp->res.addHeader(
        boost::beast::http::field::link,
        "</redfish/v1/JsonSchemas/PowerSupply/PowerSupply.json>; rel=describedby");
}

inline void handlePowerSupplyHead(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& powerSupplyId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    // Get the correct Path and Service that match the input parameters
    getValidPowerSupplyPath(
        asyncResp, chassisId, powerSupplyId,
        std::bind_front(doPowerSupplyHead, asyncResp, powerSupplyId));
}

inline void handlePowerSupplyGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& powerSupplyId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }
    getValidPowerSupplyPath(
        asyncResp, chassisId, powerSupplyId,
        std::bind_front(doPowerSupplyGet, asyncResp, chassisId, powerSupplyId));
}

inline void doPatchPowerSupply(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const bool locationIndicatorActive, const std::string& powerSupplyPath,
    const std::string& /*service*/)
{
    setLocationIndicatorActive(asyncResp, powerSupplyPath,
                               locationIndicatorActive);
}

inline void handlePowerSupplyPatch(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& powerSupplyId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    std::optional<bool> locationIndicatorActive;
    if (!json_util::readJsonPatch(                             //
            req, asyncResp->res,                               //
            "LocationIndicatorActive", locationIndicatorActive //
            ))
    {
        return;
    }

    if (locationIndicatorActive)
    {
        // Get the correct power supply Path that match the input parameters
        getValidPowerSupplyPath(asyncResp, chassisId, powerSupplyId,
                                std::bind_front(doPatchPowerSupply, asyncResp,
                                                *locationIndicatorActive));
    }
}

inline void requestRoutesPowerSupply(App& app)
{
    BMCWEB_ROUTE(
        app, "/redfish/v1/Chassis/<str>/PowerSubsystem/PowerSupplies/<str>/")
        .privileges(redfish::privileges::headPowerSupply)
        .methods(boost::beast::http::verb::head)(
            std::bind_front(handlePowerSupplyHead, std::ref(app)));

    BMCWEB_ROUTE(
        app, "/redfish/v1/Chassis/<str>/PowerSubsystem/PowerSupplies/<str>/")
        .privileges(redfish::privileges::getPowerSupply)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handlePowerSupplyGet, std::ref(app)));

    BMCWEB_ROUTE(
        app, "/redfish/v1/Chassis/<str>/PowerSubsystem/PowerSupplies/<str>/")
        .privileges(redfish::privileges::patchPowerSupply)
        .methods(boost::beast::http::verb::patch)(
            std::bind_front(handlePowerSupplyPatch, std::ref(app)));
}

} // namespace redfish
