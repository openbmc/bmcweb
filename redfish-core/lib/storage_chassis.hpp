// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
// SPDX-FileCopyrightText: Copyright 2019 Intel Corporation
#pragma once

#include "app.hpp"
#include "async_resp.hpp"
#include "error_messages.hpp"
#include "generated/enums/drive.hpp"
#include "generated/enums/protocol.hpp"
#include "generated/enums/resource.hpp"
#include "http_request.hpp"
#include "query.hpp"
#include "redfish_util.hpp"
#include "registries/privilege_registry.hpp"
#include "utils/name_utils.hpp"

namespace redfish
{

constexpr std::array<std::string_view, 1> driveInterface = {
    "xyz.openbmc_project.Inventory.Item.Drive"};

inline void getDrivePresent(const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
                            const std::string& connectionName,
                            const std::string& path)
{
    dbus::utility::getProperty<bool>(
        connectionName, path, "xyz.openbmc_project.Inventory.Item", "Present",
        // ast-grep-ignore: long-lambda
        [asyncResp,
         path](const boost::system::error_code& ec, const bool isPresent) {
            // this interface isn't necessary, only check it if
            // we get a good return
            if (ec)
            {
                return;
            }

            if (!isPresent)
            {
                asyncResp->res.jsonValue["Status"]["State"] =
                    resource::State::Absent;
            }
        });
}

inline void getDriveState(const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
                          const std::string& connectionName,
                          const std::string& path)
{
    dbus::utility::getProperty<bool>(
        connectionName, path, "xyz.openbmc_project.State.Drive", "Rebuilding",
        // ast-grep-ignore: long-lambda
        [asyncResp](const boost::system::error_code& ec, const bool updating) {
            // this interface isn't necessary, only check it
            // if we get a good return
            if (ec)
            {
                return;
            }

            // updating and disabled in the backend shouldn't be
            // able to be set at the same time, so we don't need
            // to check for the race condition of these two
            // calls
            if (updating)
            {
                asyncResp->res.jsonValue["Status"]["State"] =
                    resource::State::Updating;
            }
        });
}

inline std::optional<drive::MediaType> convertDriveType(std::string_view type)
{
    if (type == "xyz.openbmc_project.Inventory.Item.Drive.DriveType.HDD")
    {
        return drive::MediaType::HDD;
    }
    if (type == "xyz.openbmc_project.Inventory.Item.Drive.DriveType.SSD")
    {
        return drive::MediaType::SSD;
    }
    if (type == "xyz.openbmc_project.Inventory.Item.Drive.DriveType.SMR")
    {
        return drive::MediaType::SMR;
    }
    if (type == "xyz.openbmc_project.Inventory.Item.Drive.DriveType.Unknown")
    {
        return std::nullopt;
    }

    return drive::MediaType::Invalid;
}

inline std::optional<protocol::Protocol> convertDriveProtocol(
    std::string_view proto)
{
    if (proto == "xyz.openbmc_project.Inventory.Item.Drive.DriveProtocol.SAS")
    {
        return protocol::Protocol::SAS;
    }
    if (proto == "xyz.openbmc_project.Inventory.Item.Drive.DriveProtocol.SATA")
    {
        return protocol::Protocol::SATA;
    }
    if (proto == "xyz.openbmc_project.Inventory.Item.Drive.DriveProtocol.NVMe")
    {
        return protocol::Protocol::NVMe;
    }
    if (proto == "xyz.openbmc_project.Inventory.Item.Drive.DriveProtocol.FC")
    {
        return protocol::Protocol::FC;
    }
    if (proto == "xyz.openbmc_project.Inventory.Item.Drive.DriveProtocol.eMMC")
    {
        return protocol::Protocol::eMMC;
    }
    if (proto ==
        "xyz.openbmc_project.Inventory.Item.Drive.DriveProtocol.Unknown")
    {
        return std::nullopt;
    }

    return protocol::Protocol::Invalid;
}

inline void handleDriveItemProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& propertiesList)
{
    const uint64_t* capacity = nullptr;
    const std::string* protocol = nullptr;
    const std::string* type = nullptr;
    const std::string* encryptionStatus = nullptr;
    const std::string* lockedStatus = nullptr;
    const uint8_t* predictedMediaLifeLeftPercent = nullptr;
    const bool* resettable = nullptr;

    if (ec)
    {
        BMCWEB_LOG_ERROR("DBUS response error for getAllProperties{}",
                         ec.value());
        messages::internalError(asyncResp->res);
        return;
    }

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), propertiesList, "Capacity", capacity,
        "Protocol", protocol, "Type", type, "EncryptionStatus",
        encryptionStatus, "LockedStatus", lockedStatus,
        "PredictedMediaLifeLeftPercent", predictedMediaLifeLeftPercent,
        "Resettable", resettable);

    if (!success)
    {
        BMCWEB_LOG_ERROR("Could not unpack drive properties.");
        messages::internalError(asyncResp->res);
        return;
    }

    if (type == nullptr)
    {
        // illegal property
        BMCWEB_LOG_ERROR("Illegal property: Type");
        messages::internalError(asyncResp->res);
        return;
    }

    std::optional<drive::MediaType> mediaType = convertDriveType(*type);
    if (mediaType == std::nullopt)
    {
        BMCWEB_LOG_ERROR("Unknown drive type: {}", *type);
    }
    else if (*mediaType == drive::MediaType::Invalid)
    {
        messages::internalError(asyncResp->res);
        return;
    }
    else
    {
        asyncResp->res.jsonValue["MediaType"] = *mediaType;
    }

    if (capacity == nullptr)
    {
        BMCWEB_LOG_ERROR("Illegal property: Capacity");
        messages::internalError(asyncResp->res);
        return;
    }

    asyncResp->res.jsonValue["CapacityBytes"] = *capacity;

    if (protocol == nullptr)
    {
        BMCWEB_LOG_ERROR("Illegal property: Protocol");
        messages::internalError(asyncResp->res);
        return;
    }

    std::optional<protocol::Protocol> proto = convertDriveProtocol(*protocol);
    if (proto == std::nullopt)
    {
        BMCWEB_LOG_ERROR("Unknown drive protocol: {}", *protocol);
    }
    else if (*proto == protocol::Protocol::Invalid)
    {
        messages::internalError(asyncResp->res);
        return;
    }
    else
    {
        asyncResp->res.jsonValue["Protocol"] = *proto;
    }

    if (predictedMediaLifeLeftPercent == nullptr)
    {
        BMCWEB_LOG_ERROR("Illegal property: PredictedMediaLifeLeftPercent");
        messages::internalError(asyncResp->res);
        return;
    }
    // 255 means reading the value is not supported
    if (*predictedMediaLifeLeftPercent != 255)
    {
        asyncResp->res.jsonValue["PredictedMediaLifeLeftPercent"] =
            *predictedMediaLifeLeftPercent;
    }

    if (encryptionStatus == nullptr)
    {
        BMCWEB_LOG_ERROR("Illegal property: EncryptionStatus");
        messages::internalError(asyncResp->res);
        return;
    }

    if (lockedStatus == nullptr)
    {
        BMCWEB_LOG_ERROR("Illegal property: Locked");
        messages::internalError(asyncResp->res);
        return;
    }

    if (*encryptionStatus ==
        "xyz.openbmc_project.Inventory.Item.Drive.DriveEncryptionState.Unknown")
    {
        BMCWEB_LOG_WARNING("DriveEncryptionState: Unknown");
        return;
    }
    if (*encryptionStatus ==
        "xyz.openbmc_project.Inventory.Item.Drive.DriveEncryptionState.Unencrypted")
    {
        //"The drive is not currently encrypted."
        asyncResp->res.jsonValue["EncryptionStatus"] =
            drive::EncryptionStatus::Unencrypted;
        return;
    }
    if (*lockedStatus ==
        "xyz.openbmc_project.Inventory.Item.Drive.DriveLockState.Locked")
    {
        //"The drive is currently encrypted and the data is not
        // accessible to the user."
        asyncResp->res.jsonValue["EncryptionStatus"] =
            drive::EncryptionStatus::Locked;
        return;
    }
    if (*lockedStatus ==
        "xyz.openbmc_project.Inventory.Item.Drive.DriveLockState.Unknown")
    {
        BMCWEB_LOG_WARNING("DriveLockState: Unknown");
        return;
    }
    if (*lockedStatus ==
        "xyz.openbmc_project.Inventory.Item.Drive.DriveLockState.Unlocked")
    {
        // if not locked
        // "The drive is currently encrypted but the data is accessible
        // to the user in unencrypted form."
        asyncResp->res.jsonValue["EncryptionStatus"] =
            drive::EncryptionStatus::Unlocked;
    }
}

inline void getDriveItemProperties(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& connectionName, const std::string& path)
{
    dbus::utility::getAllProperties(
        *crow::connections::systemBus, connectionName, path,
        "xyz.openbmc_project.Inventory.Item.Drive",
        [asyncResp](const boost::system::error_code& ec,
                    const dbus::utility::DBusPropertiesMap& propertiesList) {
            handleDriveItemProperties(asyncResp, ec, propertiesList);
        });
}

inline void addAllDriveInfo(const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
                            const std::string& connectionName,
                            const std::string& path,
                            const std::vector<std::string>& interfaces)
{
    for (const std::string& interface : interfaces)
    {
        if (interface == "xyz.openbmc_project.Inventory.Decorator.Asset")
        {
            asset_utils::getAssetInfo(asyncResp, connectionName, path,
                                      ""_json_pointer, false);
        }
        else if (interface == "xyz.openbmc_project.Inventory.Item")
        {
            getDrivePresent(asyncResp, connectionName, path);
        }
        else if (interface == "xyz.openbmc_project.State.Drive")
        {
            getDriveState(asyncResp, connectionName, path);
        }
        else if (interface == "xyz.openbmc_project.Inventory.Item.Drive")
        {
            getDriveItemProperties(asyncResp, connectionName, path);
        }
    }
}

inline void afterGetSubtreeSystemsStorageDrive(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& driveId, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("Drive mapper call error: {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    auto drive = std::ranges::find_if(
        subtree,
        [&driveId](const std::pair<std::string,
                                   dbus::utility::MapperServiceMap>& object) {
            return sdbusplus::object_path(object.first).filename() == driveId;
        });

    if (drive == subtree.end())
    {
        messages::resourceNotFound(asyncResp->res, "Drive", driveId);
        return;
    }

    const std::string& path = drive->first;
    const dbus::utility::MapperServiceMap& connectionNames = drive->second;

    asyncResp->res.jsonValue["@odata.type"] = "#Drive.v1_7_0.Drive";
    asyncResp->res.jsonValue["@odata.id"] =
        boost::urls::format("/redfish/v1/Systems/{}/Storage/1/Drives/{}",
                            BMCWEB_REDFISH_SYSTEM_URI_NAME, driveId);
    asyncResp->res.jsonValue["Id"] = driveId;

    if (connectionNames.size() != 1)
    {
        BMCWEB_LOG_ERROR("Connection size {}, not equal to 1",
                         connectionNames.size());
        messages::internalError(asyncResp->res);
        return;
    }

    name_utils::getPrettyName(asyncResp, connectionNames, path, driveId);

    getMainChassisId(
        asyncResp, [](const std::string& chassisId,
                      const std::shared_ptr<bmcweb::AsyncResp>& aRsp) {
            aRsp->res.jsonValue["Links"]["Chassis"]["@odata.id"] =
                boost::urls::format("/redfish/v1/Chassis/{}", chassisId);
        });

    // default it to Enabled
    asyncResp->res.jsonValue["Status"]["State"] = resource::State::Enabled;

    addAllDriveInfo(asyncResp, connectionNames[0].first, path,
                    connectionNames[0].second);
}

inline void handleDriveCollection(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::urls::url& collectionPath,
    const nlohmann::json::json_pointer& jsonKeyName,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& items)
{
    if (ec)
    {
        if (ec.value() == boost::system::errc::io_error || ec.value() == EBADR)
        {
            asyncResp->res.jsonValue["Members"] = nlohmann::json::array();
            asyncResp->res.jsonValue["Members@odata.count"] = 0;
            BMCWEB_LOG_DEBUG("No associated resources (drives): {}", ec);
            return;
        }
        BMCWEB_LOG_ERROR("DBUS response error {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }
    collection_util::handleCollectionMembers(asyncResp, collectionPath,
                                             jsonKeyName, ec, items);
}

inline void afterGetValidPathDriveCollectionGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId,
    const std::optional<std::string>& validChassisPath)
{
    if (!validChassisPath)
    {
        BMCWEB_LOG_ERROR("Not a valid chassis ID: {}", chassisId);
        messages::resourceNotFound(asyncResp->res, "Chassis", chassisId);
        return;
    }

    sdbusplus::object_path chassisPath(*validChassisPath);

    asyncResp->res.jsonValue["@odata.type"] =
        "#DriveCollection.DriveCollection";
    asyncResp->res.jsonValue["@odata.id"] =
        boost::urls::format("/redfish/v1/Chassis/{}/Drives", chassisId);
    asyncResp->res.jsonValue["Name"] = "Drive Collection";

    dbus::utility::getAssociatedSubTreePaths(
        chassisPath / "containing",
        sdbusplus::object_path("/xyz/openbmc_project/inventory"), 0,
        driveInterface,
        std::bind_front(
            handleDriveCollection, asyncResp,
            boost::urls::format("/redfish/v1/Chassis/{}/Drives", chassisId),
            nlohmann::json::json_pointer("/Members")));
}

/**
 * Chassis drives, this URL will show all the DriveCollection
 * information
 */
inline void chassisDriveCollectionGet(
    crow::App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    redfish::chassis_utils::getValidChassisPath(
        asyncResp, chassisId,
        std::bind_front(afterGetValidPathDriveCollectionGet, asyncResp,
                        chassisId));
}

inline void buildDrive(const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
                       const std::string& chassisId,
                       const std::string& driveName,
                       const boost::system::error_code& ec,
                       const dbus::utility::MapperGetSubTreeResponse& subtree)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBUS response error {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    // Iterate over all retrieved ObjectPaths.
    for (const auto& [path, connectionNames] : subtree)
    {
        sdbusplus::object_path objPath(path);
        if (objPath.filename() != driveName)
        {
            continue;
        }

        if (connectionNames.empty())
        {
            BMCWEB_LOG_ERROR("Got 0 Connection names");
            continue;
        }

        asyncResp->res.jsonValue["@odata.id"] = boost::urls::format(
            "/redfish/v1/Chassis/{}/Drives/{}", chassisId, driveName);

        asyncResp->res.jsonValue["@odata.type"] = "#Drive.v1_7_0.Drive";
        asyncResp->res.jsonValue["Name"] = driveName;
        asyncResp->res.jsonValue["Id"] = driveName;
        // default it to Enabled
        asyncResp->res.jsonValue["Status"]["State"] = resource::State::Enabled;

        nlohmann::json::object_t linkChassisNav;
        linkChassisNav["@odata.id"] =
            boost::urls::format("/redfish/v1/Chassis/{}", chassisId);
        asyncResp->res.jsonValue["Links"]["Chassis"] = linkChassisNav;

        addAllDriveInfo(asyncResp, connectionNames[0].first, path,
                        connectionNames[0].second);
        return;
    }
    BMCWEB_LOG_ERROR("Drive not found: {}", driveName);
    messages::resourceNotFound(asyncResp->res, "Drive", driveName);
}

inline void afterGetValidPathDriveGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& driveName,
    const std::optional<std::string>& validChassisPath)
{
    if (!validChassisPath)
    {
        BMCWEB_LOG_ERROR("Not a valid chassis ID: {}", chassisId);
        messages::resourceNotFound(asyncResp->res, "Chassis", chassisId);
        return;
    }

    dbus::utility::getAssociatedSubTreeById(
        chassisId, "/xyz/openbmc_project/inventory", chassisInterfaces,
        "containing", driveInterface,
        std::bind_front(buildDrive, asyncResp, chassisId, driveName));
}

inline void handleChassisDriveGet(
    crow::App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& chassisId, const std::string& driveName)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    redfish::chassis_utils::getValidChassisPath(
        asyncResp, chassisId,
        std::bind_front(afterGetValidPathDriveGet, asyncResp, chassisId,
                        driveName));
}

/**
 * This URL will show the drive interface for the specific drive in the chassis
 */
inline void requestRoutesChassisDrive(App& app)
{
    BMCWEB_ROUTE(app, "/redfish/v1/Chassis/<str>/Drives/")
        .privileges(redfish::privileges::getDriveCollection)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(chassisDriveCollectionGet, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Chassis/<str>/Drives/<str>/")
        .privileges(redfish::privileges::getDrive)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handleChassisDriveGet, std::ref(app)));
}

} // namespace redfish
