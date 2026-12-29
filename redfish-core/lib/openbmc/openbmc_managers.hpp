#pragma once

#include "bmcweb_config.h"

#include "async_resp.hpp"
#include "dbus_singleton.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "io_context_singleton.hpp"
#include "logging.hpp"
#include "redfish.hpp"
#include "sub_request.hpp"
#include "utils/chassis_utils.hpp"
#include "utils/dbus_utils.hpp"
#include "utils/json_utils.hpp"
#include "verb.hpp"

#include <boost/asio/post.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/container/flat_map.hpp>
#include <boost/container/flat_set.hpp>
#include <boost/url/format.hpp>
#include <boost/url/url.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/asio/property.hpp>
#include <sdbusplus/message/native_types.hpp>
#include <sdbusplus/unpack_properties.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace redfish
{

static constexpr const char* objectManagerIface =
    "org.freedesktop.DBus.ObjectManager";
static constexpr const char* pidConfigurationIface =
    "xyz.openbmc_project.Configuration.Pid";
static constexpr const char* pidZoneConfigurationIface =
    "xyz.openbmc_project.Configuration.Pid.Zone";
static constexpr const char* stepwiseConfigurationIface =
    "xyz.openbmc_project.Configuration.Stepwise";
static constexpr const char* thermalModeIface =
    "xyz.openbmc_project.Control.ThermalMode";

inline void getChassisForZone(
    nlohmann::json& zone,
    const std::vector<sdbusplus::object_path>& chassisPaths,
    const sdbusplus::object_path& pidPath)
{
    sdbusplus::object_path currentPath = pidPath;

    while (currentPath.str.size() > 1)
    {
        currentPath = currentPath.parent_path();
        if (std::ranges::contains(chassisPaths, currentPath))
        {
            zone["Chassis"]["@odata.id"] = boost::urls::format(
                "/redfish/v1/Chassis/{}", currentPath.filename());
            return;
        }
    }
}

inline void afterAsyncPopulatePid(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& currentProfile,
    const std::vector<std::string>& supportedProfiles,
    const boost::system::error_code& ec,
    const dbus::utility::ManagedObjectType& managedObj)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("{}", ec);
        messages::internalError(asyncResp->res);
        return;
    }
    nlohmann::json& configRoot = asyncResp->res.jsonValue["Fan"];
    nlohmann::json& fans = configRoot["FanControllers"];
    fans["@odata.type"] = "#OpenBMCManager.v1_1_0.Manager.FanControllers";
    fans["@odata.id"] = boost::urls::format(
        "/redfish/v1/Managers/{}#/Oem/OpenBmc/Fan/FanControllers",
        BMCWEB_REDFISH_MANAGER_URI_NAME);

    nlohmann::json& pids = configRoot["PidControllers"];
    pids["@odata.type"] = "#OpenBMCManager.v1_1_0.Manager.PidControllers";
    pids["@odata.id"] = boost::urls::format(
        "/redfish/v1/Managers/{}#/Oem/OpenBmc/Fan/PidControllers",
        BMCWEB_REDFISH_MANAGER_URI_NAME);

    nlohmann::json& stepwise = configRoot["StepwiseControllers"];
    stepwise["@odata.type"] =
        "#OpenBMCManager.v1_1_0.Manager.StepwiseControllers";
    stepwise["@odata.id"] = boost::urls::format(
        "/redfish/v1/Managers/{}#/Oem/OpenBmc/Fan/StepwiseControllers",
        BMCWEB_REDFISH_MANAGER_URI_NAME);

    nlohmann::json& zones = configRoot["FanZones"];
    zones["@odata.id"] =
        boost::urls::format("/redfish/v1/Managers/{}#/Oem/OpenBmc/Fan/FanZones",
                            BMCWEB_REDFISH_MANAGER_URI_NAME);
    zones["@odata.type"] = "#OpenBMCManager.v1_1_0.Manager.FanZones";
    configRoot["@odata.id"] =
        boost::urls::format("/redfish/v1/Managers/{}#/Oem/OpenBmc/Fan",
                            BMCWEB_REDFISH_MANAGER_URI_NAME);
    configRoot["@odata.type"] = "#OpenBMCManager.v1_1_0.Manager.Fan";
    configRoot["Profile@Redfish.AllowableValues"] = supportedProfiles;

    if (!currentProfile.empty())
    {
        configRoot["Profile"] = currentProfile;
    }
    BMCWEB_LOG_DEBUG("profile = {} !", currentProfile);

    const std::vector<sdbusplus::object_path> chassisPaths =
        chassis_utils::getChassisFromManagedObj(managedObj);

    for (const auto& pathPair : managedObj)
    {
        for (const auto& intfPair : pathPair.second)
        {
            if (intfPair.first != pidConfigurationIface &&
                intfPair.first != pidZoneConfigurationIface &&
                intfPair.first != stepwiseConfigurationIface)
            {
                continue;
            }

            std::string name;

            for (const std::pair<std::string, dbus::utility::DbusVariantType>&
                     propPair : intfPair.second)
            {
                if (propPair.first == "Name")
                {
                    const std::string* namePtr =
                        std::get_if<std::string>(&propPair.second);
                    if (namePtr == nullptr)
                    {
                        BMCWEB_LOG_ERROR("Pid Name Field illegal");
                        messages::internalError(asyncResp->res);
                        return;
                    }
                    name = *namePtr;
                    dbus::utility::escapePathForDbus(name);
                }
                else if (propPair.first == "Profiles")
                {
                    const std::vector<std::string>* profiles =
                        std::get_if<std::vector<std::string>>(&propPair.second);
                    if (profiles == nullptr)
                    {
                        BMCWEB_LOG_ERROR("Pid Profiles Field illegal");
                        messages::internalError(asyncResp->res);
                        return;
                    }
                    if (std::ranges::find(*profiles, currentProfile) ==
                        profiles->end())
                    {
                        BMCWEB_LOG_INFO("{} not supported in current profile",
                                        name);
                        continue;
                    }
                }
            }
            nlohmann::json* config = nullptr;
            const std::string* classPtr = nullptr;

            for (const std::pair<std::string, dbus::utility::DbusVariantType>&
                     propPair : intfPair.second)
            {
                if (propPair.first == "Class")
                {
                    classPtr = std::get_if<std::string>(&propPair.second);
                }
            }

            boost::urls::url url(boost::urls::format(
                "/redfish/v1/Managers/{}", BMCWEB_REDFISH_MANAGER_URI_NAME));
            if (intfPair.first == pidZoneConfigurationIface)
            {
                nlohmann::json& zone = zones[name];
                getChassisForZone(zone, chassisPaths, pathPair.first);
                url.set_fragment(
                    ("/Oem/OpenBmc/Fan/FanZones"_json_pointer / name)
                        .to_string());
                zone["@odata.id"] = std::move(url);
                zone["@odata.type"] = "#OpenBMCManager.v1_1_0.Manager.FanZone";
                config = &zone;
            }

            else if (intfPair.first == stepwiseConfigurationIface)
            {
                if (classPtr == nullptr)
                {
                    BMCWEB_LOG_ERROR("Pid Class Field illegal");
                    messages::internalError(asyncResp->res);
                    return;
                }

                nlohmann::json& controller = stepwise[name];
                config = &controller;
                url.set_fragment(
                    ("/Oem/OpenBmc/Fan/StepwiseControllers"_json_pointer / name)
                        .to_string());
                controller["@odata.id"] = std::move(url);
                controller["@odata.type"] =
                    "#OpenBMCManager.v1_1_0.Manager.StepwiseController";

                controller["Direction"] = *classPtr;
            }

            // pid and fans are off the same configuration
            else if (intfPair.first == pidConfigurationIface)
            {
                if (classPtr == nullptr)
                {
                    BMCWEB_LOG_ERROR("Pid Class Field illegal");
                    messages::internalError(asyncResp->res);
                    return;
                }
                bool isFan = *classPtr == "fan";
                nlohmann::json& element = isFan ? fans[name] : pids[name];
                config = &element;
                if (isFan)
                {
                    url.set_fragment(
                        ("/Oem/OpenBmc/Fan/FanControllers"_json_pointer / name)
                            .to_string());
                    element["@odata.id"] = std::move(url);
                    element["@odata.type"] =
                        "#OpenBMCManager.v1_1_0.Manager.FanController";
                }
                else
                {
                    url.set_fragment(
                        ("/Oem/OpenBmc/Fan/PidControllers"_json_pointer / name)
                            .to_string());
                    element["@odata.id"] = std::move(url);
                    element["@odata.type"] =
                        "#OpenBMCManager.v1_1_0.Manager.PidController";
                }
            }
            else
            {
                BMCWEB_LOG_ERROR("Unexpected configuration");
                messages::internalError(asyncResp->res);
                return;
            }

            // used for making maps out of 2 vectors
            const std::vector<double>* keys = nullptr;
            const std::vector<double>* values = nullptr;

            // Optional PID-only properties (do NOT fail GET if missing)
            const bool* checkHysteresisWithSetpoint = nullptr;
            const double* dCoefficient = nullptr;
            if (intfPair.first == pidConfigurationIface)
            {
                (void)sdbusplus::unpackPropertiesNoThrow(
                    dbus_utils::UnpackErrorPrinter(), intfPair.second,
                    "CheckHysteresisWithSetpoint", checkHysteresisWithSetpoint,
                    "DCoefficient", dCoefficient);

                if (checkHysteresisWithSetpoint != nullptr)
                {
                    (*config)["CheckHysteresisWithSetpoint"] =
                        (*checkHysteresisWithSetpoint) ? "Setpoint" : "Input";
                }
                if (dCoefficient != nullptr)
                {
                    (*config)["DCoefficient"] = *dCoefficient;
                }
            }

            for (const auto& propertyPair : intfPair.second)
            {
                if (propertyPair.first == "Type" ||
                    propertyPair.first == "Class" ||
                    propertyPair.first == "Name" ||
                    propertyPair.first == "AccumulateSetPoint")
                {
                    continue;
                }
                // handled above via unpackPropertiesNoThrow (PID only)
                if (intfPair.first == pidConfigurationIface &&
                    (propertyPair.first == "CheckHysteresisWithSetpoint" ||
                     propertyPair.first == "DCoefficient"))
                {
                    continue;
                }
                // zones
                if (intfPair.first == pidZoneConfigurationIface)
                {
                    const double* ptr =
                        std::get_if<double>(&propertyPair.second);
                    if (ptr == nullptr)
                    {
                        BMCWEB_LOG_ERROR("Field Illegal {}",
                                         propertyPair.first);
                        messages::internalError(asyncResp->res);
                        return;
                    }
                    (*config)[propertyPair.first] = *ptr;
                }

                if (intfPair.first == stepwiseConfigurationIface)
                {
                    if (propertyPair.first == "Reading" ||
                        propertyPair.first == "Output")
                    {
                        const std::vector<double>* ptr =
                            std::get_if<std::vector<double>>(
                                &propertyPair.second);

                        if (ptr == nullptr)
                        {
                            BMCWEB_LOG_ERROR("Field Illegal {}",
                                             propertyPair.first);
                            messages::internalError(asyncResp->res);
                            return;
                        }

                        if (propertyPair.first == "Reading")
                        {
                            keys = ptr;
                        }
                        else
                        {
                            values = ptr;
                        }
                        if (keys != nullptr && values != nullptr)
                        {
                            if (keys->size() != values->size())
                            {
                                BMCWEB_LOG_ERROR(
                                    "Reading and Output size don't match ");
                                messages::internalError(asyncResp->res);
                                return;
                            }
                            nlohmann::json& steps = (*config)["Steps"];
                            steps = nlohmann::json::array();
                            for (size_t ii = 0; ii < keys->size(); ii++)
                            {
                                nlohmann::json::object_t step;
                                step["Target"] = (*keys)[ii];
                                step["Output"] = (*values)[ii];
                                steps.emplace_back(std::move(step));
                            }
                        }
                    }
                    if (propertyPair.first == "NegativeHysteresis" ||
                        propertyPair.first == "PositiveHysteresis")
                    {
                        const double* ptr =
                            std::get_if<double>(&propertyPair.second);
                        if (ptr == nullptr)
                        {
                            BMCWEB_LOG_ERROR("Field Illegal {}",
                                             propertyPair.first);
                            messages::internalError(asyncResp->res);
                            return;
                        }
                        (*config)[propertyPair.first] = *ptr;
                    }
                }

                // pid and fans are off the same configuration
                if (intfPair.first == pidConfigurationIface ||
                    intfPair.first == stepwiseConfigurationIface)
                {
                    if (propertyPair.first == "Zones")
                    {
                        const std::vector<std::string>* inputs =
                            std::get_if<std::vector<std::string>>(
                                &propertyPair.second);

                        if (inputs == nullptr)
                        {
                            BMCWEB_LOG_ERROR("Zones Pid Field Illegal");
                            messages::internalError(asyncResp->res);
                            return;
                        }
                        auto& data = (*config)[propertyPair.first];
                        data = nlohmann::json::array();
                        for (std::string itemCopy : *inputs)
                        {
                            dbus::utility::escapePathForDbus(itemCopy);
                            nlohmann::json::object_t input;
                            boost::urls::url managerUrl = boost::urls::format(
                                "/redfish/v1/Managers/{}#{}",
                                BMCWEB_REDFISH_MANAGER_URI_NAME,
                                ("/Oem/OpenBmc/Fan/FanZones"_json_pointer /
                                 itemCopy)
                                    .to_string());
                            input["@odata.id"] = std::move(managerUrl);
                            data.emplace_back(std::move(input));
                        }
                    }
                    // todo(james): may never happen, but this
                    // assumes configuration data referenced in the
                    // PID config is provided by the same daemon, we
                    // could add another loop to cover all cases,
                    // but I'm okay kicking this can down the road a
                    // bit

                    else if (propertyPair.first == "Inputs" ||
                             propertyPair.first == "Outputs")
                    {
                        auto& data = (*config)[propertyPair.first];
                        const std::vector<std::string>* inputs =
                            std::get_if<std::vector<std::string>>(
                                &propertyPair.second);

                        if (inputs == nullptr)
                        {
                            BMCWEB_LOG_ERROR("Field Illegal {}",
                                             propertyPair.first);
                            messages::internalError(asyncResp->res);
                            return;
                        }
                        data = *inputs;
                    }
                    else if (propertyPair.first == "SetPointOffset")
                    {
                        const std::string* ptr =
                            std::get_if<std::string>(&propertyPair.second);

                        if (ptr == nullptr)
                        {
                            BMCWEB_LOG_ERROR("Field Illegal {}",
                                             propertyPair.first);
                            messages::internalError(asyncResp->res);
                            return;
                        }
                        // translate from dbus to redfish
                        if (*ptr == "WarningHigh")
                        {
                            (*config)["SetPointOffset"] =
                                "UpperThresholdNonCritical";
                        }
                        else if (*ptr == "WarningLow")
                        {
                            (*config)["SetPointOffset"] =
                                "LowerThresholdNonCritical";
                        }
                        else if (*ptr == "CriticalHigh")
                        {
                            (*config)["SetPointOffset"] =
                                "UpperThresholdCritical";
                        }
                        else if (*ptr == "CriticalLow")
                        {
                            (*config)["SetPointOffset"] =
                                "LowerThresholdCritical";
                        }
                        else
                        {
                            BMCWEB_LOG_ERROR("Value Illegal {}", *ptr);
                            messages::internalError(asyncResp->res);
                            return;
                        }
                    }
                    // doubles
                    else if (propertyPair.first == "FFGainCoefficient" ||
                             propertyPair.first == "FFOffCoefficient" ||
                             propertyPair.first == "ICoefficient" ||
                             propertyPair.first == "ILimitMax" ||
                             propertyPair.first == "ILimitMin" ||
                             propertyPair.first == "PositiveHysteresis" ||
                             propertyPair.first == "NegativeHysteresis" ||
                             propertyPair.first == "OutLimitMax" ||
                             propertyPair.first == "OutLimitMin" ||
                             propertyPair.first == "PCoefficient" ||
                             propertyPair.first == "SetPoint" ||
                             propertyPair.first == "SlewNeg" ||
                             propertyPair.first == "SlewPos")
                    {
                        const double* ptr =
                            std::get_if<double>(&propertyPair.second);
                        if (ptr == nullptr)
                        {
                            BMCWEB_LOG_ERROR("Field Illegal {}",
                                             propertyPair.first);
                            messages::internalError(asyncResp->res);
                            return;
                        }
                        (*config)[propertyPair.first] = *ptr;
                    }
                }
            }
        }
    }
}
inline void asyncPopulatePid(
    const std::string& connection, const std::string& path,
    const std::string& currentProfile,
    const std::vector<std::string>& supportedProfiles,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp)
{
    sdbusplus::object_path objPath(path);
    dbus::utility::getManagedObjects(
        connection, objPath,
        std::bind_front(&afterAsyncPopulatePid, asyncResp, currentProfile,
                        supportedProfiles));
}

inline const char* getFanConfigInterface(std::string_view type)
{
    if (type == "FanZones")
    {
        return pidZoneConfigurationIface;
    }
    if (type == "StepwiseControllers")
    {
        return stepwiseConfigurationIface;
    }
    return pidConfigurationIface;
}

inline bool findFanObject(
    const dbus::utility::ManagedObjectType& objects, std::string_view type,
    std::string_view name,
    const dbus::utility::ManagedObjectType::value_type*& entry)
{
    entry = nullptr;
    bool otherClass = false;
    std::string escaped(name);
    std::ranges::replace(escaped, ' ', '_');
    std::string_view iface = getFanConfigInterface(type);
    for (const auto& object : objects)
    {
        if (object.first.filename() != escaped)
        {
            continue;
        }
        for (const auto& [interface, properties] : object.second)
        {
            if (interface != iface)
            {
                continue;
            }
            if (interface == pidConfigurationIface)
            {
                const std::string* pidClass = nullptr;
                if (!sdbusplus::unpackPropertiesNoThrow(
                        dbus_utils::UnpackErrorPrinter(), properties, "Class",
                        pidClass) ||
                    pidClass == nullptr)
                {
                    return false;
                }
                if ((*pidClass == "fan") != (type == "FanControllers"))
                {
                    otherClass = true;
                    continue;
                }
            }
            if (entry != nullptr)
            {
                return false;
            }
            entry = &object;
        }
    }
    // Reject the other class to avoid recreating a controller under the same
    // name.
    return entry != nullptr || !otherClass;
}

inline bool findZoneChassis(const dbus::utility::ManagedObjectType& managedObj,
                            std::string_view zone, std::string& chassis)
{
    const dbus::utility::ManagedObjectType::value_type* entry = nullptr;
    if (!findFanObject(managedObj, "FanZones", zone, entry) || entry == nullptr)
    {
        return false;
    }
    // Use the parent because the board exposes AddObject for its zones.
    chassis = entry->first.parent_path().str;
    return true;
}

inline bool getZonesFromJsonReq(
    const std::shared_ptr<bmcweb::AsyncResp>& response,
    std::vector<nlohmann::json::object_t>& config,
    std::vector<std::string>& zones)
{
    if (config.empty())
    {
        BMCWEB_LOG_ERROR("Empty Zones");
        messages::propertyValueFormatError(response->res, config, "Zones");
        return false;
    }
    for (auto& odata : config)
    {
        std::string path;
        if (!redfish::json_util::readJsonObject(odata, response->res,
                                                "@odata.id", path))
        {
            return false;
        }

        boost::system::result<boost::urls::url_view> parsed =
            boost::urls::parse_relative_ref(path);
        if (!parsed)
        {
            BMCWEB_LOG_WARNING("Got invalid path {}", path);
            messages::propertyValueFormatError(response->res, path, "Zones");
            return false;
        }

        std::string input;

        // 8 below comes from
        // /redfish/v1/Managers/bmc#/Oem/OpenBmc/Fan/FanZones/Left
        std::string managerId;
        if (!crow::utility::readUrlSegments(
                *parsed, "redfish", "v1", "Managers", std::ref(managerId),
                "Oem", "OpenBmc", "Fan", "FanZones", std::ref(input)))
        {
            BMCWEB_LOG_ERROR("Got invalid path {}", path);
            BMCWEB_LOG_ERROR("Illegal Type Zones");
            messages::propertyValueFormatError(response->res, odata, "Zones");
            return false;
        }
        std::ranges::replace(input, '_', ' ');
        zones.emplace_back(std::move(input));
    }
    return true;
}

inline bool createPidInterface(
    const std::shared_ptr<bmcweb::AsyncResp>& response, const std::string& type,
    std::string_view name, nlohmann::json& jsonValue,
    const dbus::utility::ManagedObjectType& managedObj,
    const dbus::utility::ManagedObjectType::value_type* managedItem,
    dbus::utility::DBusPropertiesMap& output, std::string& chassis,
    const std::string& profile)
{
    const bool createNewObject = managedItem == nullptr;
    if (!profile.empty() &&
        (type == "PidControllers" || type == "FanControllers" ||
         type == "StepwiseControllers"))
    {
        if (managedItem == nullptr)
        {
            output.emplace_back("Profiles", std::vector<std::string>{profile});
        }
        else
        {
            std::string interface;
            if (type == "StepwiseControllers")
            {
                interface = stepwiseConfigurationIface;
            }
            else
            {
                interface = pidConfigurationIface;
            }
            bool ifaceFound = false;
            for (const auto& iface : managedItem->second)
            {
                if (iface.first == interface)
                {
                    ifaceFound = true;
                    for (const auto& prop : iface.second)
                    {
                        if (prop.first == "Profiles")
                        {
                            const std::vector<std::string>* curProfiles =
                                std::get_if<std::vector<std::string>>(
                                    &(prop.second));
                            if (curProfiles == nullptr)
                            {
                                BMCWEB_LOG_ERROR(
                                    "Illegal profiles in managed object");
                                messages::internalError(response->res);
                                return false;
                            }
                            if (std::ranges::find(*curProfiles, profile) ==
                                curProfiles->end())
                            {
                                std::vector<std::string> newProfiles =
                                    *curProfiles;
                                newProfiles.push_back(profile);
                                output.emplace_back("Profiles", newProfiles);
                            }
                        }
                    }
                }
            }

            if (!ifaceFound)
            {
                BMCWEB_LOG_ERROR("Failed to find interface in managed object");
                messages::internalError(response->res);
                return false;
            }
        }
    }

    if (type == "PidControllers" || type == "FanControllers")
    {
        if (createNewObject)
        {
            output.emplace_back("Class",
                                type == "PidControllers" ? "temp" : "fan");
            output.emplace_back("Type", "Pid");
        }

        std::optional<std::vector<nlohmann::json::object_t>> zones;
        std::optional<std::vector<std::string>> inputs;
        std::optional<std::vector<std::string>> outputs;
        std::map<std::string, std::optional<double>> doubles;
        std::optional<std::string> hysteresisEval;

        std::optional<std::string> setpointOffset;
        if (!redfish::json_util::readJson(                           //
                jsonValue, response->res,                            //
                "CheckHysteresisWithSetpoint", hysteresisEval,       //
                "DCoefficient", doubles["DCoefficient"],             //
                "FFGainCoefficient", doubles["FFGainCoefficient"],   //
                "FFOffCoefficient", doubles["FFOffCoefficient"],     //
                "ICoefficient", doubles["ICoefficient"],             //
                "ILimitMax", doubles["ILimitMax"],                   //
                "ILimitMin", doubles["ILimitMin"],                   //
                "Inputs", inputs,                                    //
                "NegativeHysteresis", doubles["NegativeHysteresis"], //
                "OutLimitMax", doubles["OutLimitMax"],               //
                "OutLimitMin", doubles["OutLimitMin"],               //
                "Outputs", outputs,                                  //
                "PCoefficient", doubles["PCoefficient"],             //
                "PositiveHysteresis", doubles["PositiveHysteresis"], //
                "SetPoint", doubles["SetPoint"],                     //
                "SetPointOffset", setpointOffset,                    //
                "SlewNeg", doubles["SlewNeg"],                       //
                "SlewPos", doubles["SlewPos"],                       //
                "Zones", zones                                       //
                ))
        {
            return false;
        }

        if (zones)
        {
            std::vector<std::string> zonesStr;
            if (!getZonesFromJsonReq(response, *zones, zonesStr))
            {
                BMCWEB_LOG_ERROR("Illegal Zones");
                return false;
            }
            if (createNewObject &&
                !findZoneChassis(managedObj, zonesStr.front(), chassis))
            {
                messages::propertyValueNotInList(response->res,
                                                 zonesStr.front(), "Zones");
                return false;
            }
            output.emplace_back("Zones", std::move(zonesStr));
        }

        if (inputs)
        {
            for (std::string& value : *inputs)
            {
                std::ranges::replace(value, '_', ' ');
            }
            output.emplace_back("Inputs", *inputs);
        }

        if (outputs)
        {
            for (std::string& value : *outputs)
            {
                std::ranges::replace(value, '_', ' ');
            }
            output.emplace_back("Outputs", *outputs);
        }

        if (setpointOffset)
        {
            // translate between redfish and dbus names
            if (*setpointOffset == "UpperThresholdNonCritical")
            {
                output.emplace_back("SetPointOffset", "WarningLow");
            }
            else if (*setpointOffset == "LowerThresholdNonCritical")
            {
                output.emplace_back("SetPointOffset", "WarningHigh");
            }
            else if (*setpointOffset == "LowerThresholdCritical")
            {
                output.emplace_back("SetPointOffset", "CriticalLow");
            }
            else if (*setpointOffset == "UpperThresholdCritical")
            {
                output.emplace_back("SetPointOffset", "CriticalHigh");
            }
            else
            {
                BMCWEB_LOG_ERROR("Invalid setpointoffset {}", *setpointOffset);
                messages::propertyValueNotInList(response->res, name,
                                                 "SetPointOffset");
                return false;
            }
        }
        if (hysteresisEval)
        {
            bool value = false;

            if (*hysteresisEval == "Input")
            {
                value = false;
            }
            else if (*hysteresisEval == "Setpoint")
            {
                value = true;
            }
            else
            {
                messages::propertyValueNotInList(response->res, *hysteresisEval,
                                                 "CheckHysteresisWithSetpoint");
                return false;
            }

            output.emplace_back("CheckHysteresisWithSetpoint", value);
        }

        // doubles
        for (const auto& pairs : doubles)
        {
            if (!pairs.second)
            {
                continue;
            }
            BMCWEB_LOG_DEBUG("{} = {}", pairs.first, *pairs.second);
            output.emplace_back(pairs.first, *pairs.second);
        }
    }

    else if (type == "FanZones")
    {
        output.emplace_back("Type", "Pid.Zone");

        std::optional<std::string> chassisId;
        std::optional<double> failSafePercent;
        std::optional<double> minThermalOutput;
        if (!redfish::json_util::readJson(          //
                jsonValue, response->res,           //
                "Chassis/@odata.id", chassisId,     //
                "FailSafePercent", failSafePercent, //
                "MinThermalOutput", minThermalOutput))
        {
            return false;
        }

        if (chassisId)
        {
            boost::system::result<boost::urls::url_view> parsed =
                boost::urls::parse_relative_ref(*chassisId);
            if (!parsed || (createNewObject &&
                            (parsed->has_authority() || parsed->has_query() ||
                             parsed->has_fragment())))
            {
                BMCWEB_LOG_WARNING("Got invalid path {}", *chassisId);
                messages::propertyValueFormatError(response->res, *chassisId,
                                                   "Chassis/@odata.id");
                return false;
            }

            if (!crow::utility::readUrlSegments(*parsed, "redfish", "v1",
                                                "Chassis", std::ref(chassis)))
            {
                BMCWEB_LOG_WARNING("Got invalid path {}", *parsed);
                messages::propertyValueFormatError(response->res, *chassisId,
                                                   "Chassis/@odata.id");
                return false;
            }
        }

        if (minThermalOutput)
        {
            output.emplace_back("MinThermalOutput", *minThermalOutput);
        }
        if (failSafePercent)
        {
            output.emplace_back("FailSafePercent", *failSafePercent);
        }
    }
    else if (type == "StepwiseControllers")
    {
        output.emplace_back("Type", "Stepwise");

        std::optional<std::vector<nlohmann::json::object_t>> zones;
        std::optional<std::vector<nlohmann::json::object_t>> steps;
        std::optional<std::vector<std::string>> inputs;
        std::optional<double> positiveHysteresis;
        std::optional<double> negativeHysteresis;
        std::optional<std::string> direction; // upper clipping curve vs lower
        if (!redfish::json_util::readJson(    //
                jsonValue, response->res,     //
                "Direction", direction,       //
                "Inputs", inputs,             //
                "NegativeHysteresis", negativeHysteresis, //
                "PositiveHysteresis", positiveHysteresis, //
                "Steps", steps,                           //
                "Zones", zones                            //
                ))
        {
            return false;
        }

        if (zones)
        {
            std::vector<std::string> zonesStrs;
            if (!getZonesFromJsonReq(response, *zones, zonesStrs))
            {
                BMCWEB_LOG_ERROR("Illegal Zones");
                return false;
            }
            if (createNewObject &&
                !findZoneChassis(managedObj, zonesStrs.front(), chassis))
            {
                messages::propertyValueNotInList(response->res,
                                                 zonesStrs.front(), "Zones");
                return false;
            }
            output.emplace_back("Zones", std::move(zonesStrs));
        }
        if (steps)
        {
            std::vector<double> readings;
            std::vector<double> outputs;
            for (auto& step : *steps)
            {
                double target = 0.0;
                double out = 0.0;

                if (!redfish::json_util::readJsonObject( //
                        step, response->res,             //
                        "Output", out,                   //
                        "Target", target                 //
                        ))
                {
                    return false;
                }
                readings.emplace_back(target);
                outputs.emplace_back(out);
            }
            output.emplace_back("Reading", std::move(readings));
            output.emplace_back("Output", std::move(outputs));
        }
        if (inputs)
        {
            for (std::string& value : *inputs)
            {
                std::ranges::replace(value, '_', ' ');
            }
            output.emplace_back("Inputs", std::move(*inputs));
        }
        if (negativeHysteresis)
        {
            output.emplace_back("NegativeHysteresis", *negativeHysteresis);
        }
        if (positiveHysteresis)
        {
            output.emplace_back("PositiveHysteresis", *positiveHysteresis);
        }
        if (direction)
        {
            constexpr const std::array<const char*, 2> allowedDirections = {
                "Ceiling", "Floor"};
            if (std::ranges::find(allowedDirections, *direction) ==
                allowedDirections.end())
            {
                messages::propertyValueNotInList(response->res, *direction,
                                                 "Direction");
                return false;
            }
            output.emplace_back("Class", *direction);
        }
    }
    else
    {
        BMCWEB_LOG_ERROR("Illegal Type {}", type);
        messages::propertyUnknown(response->res, type);
        return false;
    }
    return true;
}

struct GetPIDValues : std::enable_shared_from_this<GetPIDValues>
{
    struct CompletionValues
    {
        std::vector<std::string> supportedProfiles;
        std::string currentProfile;
        dbus::utility::MapperGetSubTreeResponse subtree;
    };

    explicit GetPIDValues(
        const std::shared_ptr<bmcweb::AsyncResp>& asyncRespIn) :
        asyncResp(asyncRespIn)

    {}

    void run()
    {
        std::shared_ptr<GetPIDValues> self = shared_from_this();

        // get all configurations
        constexpr std::array<std::string_view, 4> interfaces = {
            pidConfigurationIface, pidZoneConfigurationIface,
            objectManagerIface, stepwiseConfigurationIface};
        dbus::utility::getSubTree(
            "/", 0, interfaces,
            // ast-grep-ignore: long-lambda
            [self](
                const boost::system::error_code& ec,
                const dbus::utility::MapperGetSubTreeResponse& subtreeLocal) {
                if (ec)
                {
                    BMCWEB_LOG_ERROR("{}", ec);
                    messages::internalError(self->asyncResp->res);
                    return;
                }
                self->complete.subtree = subtreeLocal;
            });

        // at the same time get the selected profile
        constexpr std::array<std::string_view, 1> thermalModeIfaces = {
            thermalModeIface};
        dbus::utility::getSubTree(
            "/", 0, thermalModeIfaces,
            // ast-grep-ignore: long-lambda
            [self](
                const boost::system::error_code& ec,
                const dbus::utility::MapperGetSubTreeResponse& subtreeLocal) {
                if (ec || subtreeLocal.empty())
                {
                    return;
                }
                if (subtreeLocal[0].second.size() != 1)
                {
                    // invalid mapper response, should never happen
                    BMCWEB_LOG_ERROR("GetPIDValues: Mapper Error");
                    messages::internalError(self->asyncResp->res);
                    return;
                }

                const std::string& path = subtreeLocal[0].first;
                const std::string& owner = subtreeLocal[0].second[0].first;

                dbus::utility::getAllProperties(
                    *crow::connections::systemBus, owner, path,
                    thermalModeIface,
                    // ast-grep-ignore: long-lambda
                    [path, owner,
                     self](const boost::system::error_code& ec2,
                           const dbus::utility::DBusPropertiesMap& resp) {
                        if (ec2)
                        {
                            BMCWEB_LOG_ERROR(
                                "GetPIDValues: Can't get thermalModeIface {}",
                                path);
                            messages::internalError(self->asyncResp->res);
                            return;
                        }

                        const std::string* current = nullptr;
                        const std::vector<std::string>* supported = nullptr;

                        const bool success = sdbusplus::unpackPropertiesNoThrow(
                            dbus_utils::UnpackErrorPrinter(), resp, "Current",
                            current, "Supported", supported);

                        if (!success)
                        {
                            messages::internalError(self->asyncResp->res);
                            return;
                        }

                        if (current == nullptr || supported == nullptr)
                        {
                            BMCWEB_LOG_ERROR(
                                "GetPIDValues: thermal mode iface invalid {}",
                                path);
                            messages::internalError(self->asyncResp->res);
                            return;
                        }
                        self->complete.currentProfile = *current;
                        self->complete.supportedProfiles = *supported;
                    });
            });
    }

    static void processingComplete(
        const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
        const CompletionValues& completion)
    {
        if (asyncResp->res.result() != boost::beast::http::status::ok)
        {
            return;
        }
        // create map of <connection, path to objMgr>>
        boost::container::flat_map<
            std::string, std::string, std::less<>,
            std::vector<std::pair<std::string, std::string>>>
            objectMgrPaths;
        boost::container::flat_set<std::string, std::less<>,
                                   std::vector<std::string>>
            calledConnections;
        for (const auto& pathGroup : completion.subtree)
        {
            for (const auto& connectionGroup : pathGroup.second)
            {
                auto findConnection =
                    calledConnections.find(connectionGroup.first);
                if (findConnection != calledConnections.end())
                {
                    break;
                }
                for (const std::string& interface : connectionGroup.second)
                {
                    if (interface == objectManagerIface)
                    {
                        objectMgrPaths[connectionGroup.first] = pathGroup.first;
                    }
                    // this list is alphabetical, so we
                    // should have found the objMgr by now
                    if (interface == pidConfigurationIface ||
                        interface == pidZoneConfigurationIface ||
                        interface == stepwiseConfigurationIface)
                    {
                        auto findObjMgr =
                            objectMgrPaths.find(connectionGroup.first);
                        if (findObjMgr == objectMgrPaths.end())
                        {
                            BMCWEB_LOG_DEBUG("{}Has no Object Manager",
                                             connectionGroup.first);
                            continue;
                        }

                        calledConnections.insert(connectionGroup.first);

                        asyncPopulatePid(findObjMgr->first, findObjMgr->second,
                                         completion.currentProfile,
                                         completion.supportedProfiles,
                                         asyncResp);
                        break;
                    }
                }
            }
        }
    }

    ~GetPIDValues()
    {
        boost::asio::post(getIoContext(),
                          std::bind_front(&processingComplete, asyncResp,
                                          std::move(complete)));
    }

    GetPIDValues(const GetPIDValues&) = delete;
    GetPIDValues(GetPIDValues&&) = delete;
    GetPIDValues& operator=(const GetPIDValues&) = delete;
    GetPIDValues& operator=(GetPIDValues&&) = delete;

    std::shared_ptr<bmcweb::AsyncResp> asyncResp;
    CompletionValues complete;
};

inline bool checkFanFields(crow::Response& res, const nlohmann::json& value,
                           std::string_view path,
                           std::initializer_list<std::string_view> fields)
{
    if (!value.is_object())
    {
        messages::propertyValueTypeError(res, value, path);
        return false;
    }
    for (std::string_view field : fields)
    {
        if (!value.contains(field))
        {
            messages::propertyMissing(res, std::format("{}/{}", path, field));
            return false;
        }
    }
    return true;
}

inline bool checkFanItems(crow::Response& res, const nlohmann::json& items,
                          std::string_view path,
                          std::initializer_list<std::string_view> fields)
{
    if (!items.is_array())
    {
        messages::propertyValueTypeError(res, items, path);
        return false;
    }
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (!checkFanFields(res, items[i], std::format("{}/{}", path, i),
                            fields))
        {
            return false;
        }
    }
    return true;
}

inline bool checkFanCreate(crow::Response& res, std::string_view type,
                           std::string_view name, const nlohmann::json& value)
{
    std::string path = std::format("Oem/OpenBmc/Fan/{}/{}", type, name);
    if (type == "FanZones")
    {
        return checkFanFields(res, value, path,
                              {"Chassis", "FailSafePercent",
                               "MinThermalOutput"}) &&
               checkFanFields(res, value.at("Chassis"), path + "/Chassis",
                              {"@odata.id"});
    }
    if (type == "StepwiseControllers")
    {
        if (!checkFanFields(res, value, path,
                            {"Zones", "Inputs", "Direction", "Steps",
                             "NegativeHysteresis", "PositiveHysteresis"}) ||
            !checkFanItems(res, value.at("Steps"), path + "/Steps",
                           {"Output", "Target"}))
        {
            return false;
        }
    }
    else if (!checkFanFields(res, value, path,
                             {"Zones", "Inputs", "PCoefficient", "ICoefficient",
                              "FFGainCoefficient", "FFOffCoefficient",
                              "ILimitMin", "ILimitMax", "OutLimitMin",
                              "OutLimitMax", "SlewNeg", "SlewPos"}))
    {
        return false;
    }
    return checkFanItems(res, value.at("Zones"), path + "/Zones",
                         {"@odata.id"});
}

struct SetPIDValues : std::enable_shared_from_this<SetPIDValues>
{
    SetPIDValues(
        const std::shared_ptr<bmcweb::AsyncResp>& asyncRespIn,
        std::vector<
            std::pair<std::string, std::optional<nlohmann::json::object_t>>>&&
            configurationsIn,
        std::optional<std::string>& profileIn) :
        asyncResp(asyncRespIn), configuration(std::move(configurationsIn)),
        profile(std::move(profileIn))
    {}

    SetPIDValues(const SetPIDValues&) = delete;
    SetPIDValues(SetPIDValues&&) = delete;
    SetPIDValues& operator=(const SetPIDValues&) = delete;
    SetPIDValues& operator=(SetPIDValues&&) = delete;

    void run()
    {
        if (asyncResp->res.result() != boost::beast::http::status::ok)
        {
            return;
        }

        std::shared_ptr<SetPIDValues> self = shared_from_this();

        // todo(james): might make sense to do a mapper call here if this
        // interface gets more traction
        sdbusplus::object_path objPath("/xyz/openbmc_project/inventory");
        dbus::utility::getManagedObjects(
            "xyz.openbmc_project.EntityManager", objPath,
            // ast-grep-ignore: long-lambda
            [self](const boost::system::error_code& ec,
                   const dbus::utility::ManagedObjectType& mObj) {
                if (ec)
                {
                    BMCWEB_LOG_ERROR("Error communicating to Entity Manager");
                    messages::internalError(self->asyncResp->res);
                    return;
                }
                const std::array<const char*, 3> configurations = {
                    pidConfigurationIface, pidZoneConfigurationIface,
                    stepwiseConfigurationIface};

                for (const auto& [path, object] : mObj)
                {
                    for (const auto& [interface, _] : object)
                    {
                        if (std::ranges::find(configurations, interface) !=
                            configurations.end())
                        {
                            self->objectCount++;
                            break;
                        }
                    }
                }
                self->managedObj = mObj;
            });

        // at the same time get the profile information
        constexpr std::array<std::string_view, 1> thermalModeIfaces = {
            thermalModeIface};
        dbus::utility::getSubTree(
            "/", 0, thermalModeIfaces,
            // ast-grep-ignore: long-lambda
            [self](const boost::system::error_code& ec,
                   const dbus::utility::MapperGetSubTreeResponse& subtree) {
                if (ec || subtree.empty())
                {
                    return;
                }
                if (subtree[0].second.empty())
                {
                    // invalid mapper response, should never happen
                    BMCWEB_LOG_ERROR("SetPIDValues: Mapper Error");
                    messages::internalError(self->asyncResp->res);
                    return;
                }

                const std::string& path = subtree[0].first;
                const std::string& owner = subtree[0].second[0].first;
                dbus::utility::getAllProperties(
                    *crow::connections::systemBus, owner, path,
                    thermalModeIface,
                    // ast-grep-ignore: long-lambda
                    [self, path,
                     owner](const boost::system::error_code& ec2,
                            const dbus::utility::DBusPropertiesMap& r) {
                        if (ec2)
                        {
                            BMCWEB_LOG_ERROR(
                                "SetPIDValues: Can't get thermalModeIface {}",
                                path);
                            messages::internalError(self->asyncResp->res);
                            return;
                        }
                        const std::string* current = nullptr;
                        const std::vector<std::string>* supported = nullptr;

                        const bool success = sdbusplus::unpackPropertiesNoThrow(
                            dbus_utils::UnpackErrorPrinter(), r, "Current",
                            current, "Supported", supported);

                        if (!success)
                        {
                            messages::internalError(self->asyncResp->res);
                            return;
                        }

                        if (current == nullptr || supported == nullptr)
                        {
                            BMCWEB_LOG_ERROR(
                                "SetPIDValues: thermal mode iface invalid {}",
                                path);
                            messages::internalError(self->asyncResp->res);
                            return;
                        }
                        self->currentProfile = *current;
                        self->supportedProfiles = *supported;
                        self->profileConnection = owner;
                        self->profilePath = path;
                    });
            });
    }
    static void afterFanPropertySet(
        const std::shared_ptr<bmcweb::AsyncResp>& response,
        const std::string& propertyName, const boost::system::error_code& ec)
    {
        if (ec)
        {
            BMCWEB_LOG_ERROR("Error patching {}: {}", propertyName, ec);
            messages::internalError(response->res);
            return;
        }
        messages::success(response->res);
    }

    enum class FanAction
    {
        create,
        update,
        remove
    };

    struct FanPatch
    {
        std::string type;
        FanAction action;
        std::string path;
        dbus::utility::DBusPropertiesMap properties;
    };

    // Check the inventory interface because a child zone can have the
    // same name as the requested chassis.
    bool resolveFanTarget(std::string_view type, std::string_view selector,
                          std::string& path) const
    {
        const dbus::utility::ManagedObjectType::value_type* match = nullptr;
        for (const auto& candidate : managedObj)
        {
            const auto& [object, interfaces] = candidate;
            if (type == "FanZones")
            {
                if (object.filename() != selector ||
                    !std::ranges::any_of(interfaces, [](const auto& entry) {
                        return std::ranges::contains(chassisInterfaces,
                                                     entry.first);
                    }))
                {
                    continue;
                }
            }
            else if (object.str != selector)
            {
                continue;
            }
            if (match != nullptr)
            {
                messages::internalError(asyncResp->res);
                return false;
            }
            match = &candidate;
        }
        if (match == nullptr)
        {
            if (type == "FanZones")
            {
                messages::resourceMissingAtURI(
                    asyncResp->res,
                    boost::urls::format("/redfish/v1/Chassis/{}", selector));
            }
            else
            {
                messages::internalError(asyncResp->res);
            }
            return false;
        }
        if (!std::ranges::any_of(match->second, [](const auto& entry) {
                return entry.first == "xyz.openbmc_project.AddObject";
            }))
        {
            if (type == "FanZones")
            {
                messages::propertyValueNotInList(asyncResp->res, selector,
                                                 "Chassis/@odata.id");
            }
            else
            {
                messages::internalError(asyncResp->res);
            }
            return false;
        }
        path = match->first.str;
        return true;
    }

    bool prepareFanPatches(std::vector<FanPatch>& patches)
    {
        size_t count = objectCount;
        for (auto& [type, entries] : configuration)
        {
            if (!entries)
            {
                continue;
            }
            for (auto& [name, value] : *entries)
            {
                const dbus::utility::ManagedObjectType::value_type* existing =
                    nullptr;
                if (!findFanObject(managedObj, type, name, existing) ||
                    (existing == nullptr && value.is_null()))
                {
                    messages::propertyValueNotInList(asyncResp->res, name,
                                                     type);
                    return false;
                }
                if (existing != nullptr && value.is_null())
                {
                    patches.push_back(
                        {type, FanAction::remove, existing->first.str, {}});
                    continue;
                }
                const bool create = existing == nullptr;
                if (create)
                {
                    if (!checkFanCreate(asyncResp->res, type, name, value))
                    {
                        return false;
                    }
                    constexpr size_t controllerLimit = 500;
                    if (count >= controllerLimit)
                    {
                        messages::resourceExhaustion(asyncResp->res, type);
                        return false;
                    }
                    ++count;
                }

                std::string escaped = name;
                std::ranges::replace(escaped, '_', ' ');
                dbus::utility::DBusPropertiesMap properties;
                properties.emplace_back("Name", escaped);
                std::string chassis;
                if (!createPidInterface(asyncResp, type, name, value,
                                        managedObj, existing, properties,
                                        chassis,
                                        profile ? *profile : currentProfile))
                {
                    return false;
                }
                std::string path;
                if (existing != nullptr)
                {
                    path = existing->first.str;
                }
                else if (!resolveFanTarget(type, chassis, path))
                {
                    return false;
                }
                patches.push_back(
                    {type, create ? FanAction::create : FanAction::update,
                     std::move(path), std::move(properties)});
            }
        }
        return true;
    }

    void pidSetDone()
    {
        if (asyncResp->res.result() != boost::beast::http::status::ok)
        {
            return;
        }
        std::vector<FanPatch> patches;
        if (!prepareFanPatches(patches))
        {
            return;
        }
        std::shared_ptr<bmcweb::AsyncResp> response = asyncResp;
        if (profile)
        {
            if (std::ranges::find(supportedProfiles, *profile) ==
                supportedProfiles.end())
            {
                messages::actionParameterUnknown(response->res, "Profile",
                                                 *profile);
                return;
            }
            sdbusplus::asio::setProperty(
                *crow::connections::systemBus, profileConnection, profilePath,
                thermalModeIface, "Current", *profile,
                [response](const boost::system::error_code& ec) {
                    if (ec)
                    {
                        BMCWEB_LOG_ERROR("Error patching profile{}", ec);
                        messages::internalError(response->res);
                    }
                });
        }

        for (const auto& [type, action, path, output] : patches)
        {
            if (action == FanAction::remove)
            {
                dbus::utility::async_method_call(
                    response,
                    [response, path](const boost::system::error_code& ec) {
                        if (ec)
                        {
                            BMCWEB_LOG_ERROR("Error deleting {}: {}", path, ec);
                            messages::internalError(response->res);
                            return;
                        }
                        messages::success(response->res);
                    },
                    "xyz.openbmc_project.EntityManager", path,
                    getFanConfigInterface(type), "Delete");
            }
            else if (action == FanAction::update)
            {
                for (const auto& property : output)
                {
                    dbus::utility::async_method_call(
                        asyncResp,
                        [response, propertyName = property.first](
                            const boost::system::error_code& ec) {
                            afterFanPropertySet(response, propertyName, ec);
                        },
                        "xyz.openbmc_project.EntityManager", path,
                        "org.freedesktop.DBus.Properties", "Set",
                        getFanConfigInterface(type), property.first,
                        property.second);
                }
            }
            else
            {
                dbus::utility::async_method_call(
                    asyncResp,
                    [response](const boost::system::error_code& ec) {
                        if (ec)
                        {
                            BMCWEB_LOG_ERROR("Error Adding Pid Object {}", ec);
                            messages::internalError(response->res);
                            return;
                        }
                        messages::success(response->res);
                    },
                    "xyz.openbmc_project.EntityManager", path,
                    "xyz.openbmc_project.AddObject", "AddObject", output);
            }
        }
    }

    ~SetPIDValues()
    {
        try
        {
            pidSetDone();
        }
        catch (...)
        {
            BMCWEB_LOG_CRITICAL("pidSetDone threw exception");
        }
    }

    std::shared_ptr<bmcweb::AsyncResp> asyncResp;
    std::vector<std::pair<std::string, std::optional<nlohmann::json::object_t>>>
        configuration;
    std::optional<std::string> profile;
    dbus::utility::ManagedObjectType managedObj;
    std::vector<std::string> supportedProfiles;
    std::string currentProfile;
    std::string profileConnection;
    std::string profilePath;
    size_t objectCount = 0;
};

inline void handleGetManagerOpenBmc(
    const SubRequest& /*req*/,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& /*managerId*/)
{
    // Default OEM data
    nlohmann::json& oemOpenbmc = asyncResp->res.jsonValue;
    oemOpenbmc["@odata.type"] = "#OpenBMCManager.v1_1_0.Manager";
    oemOpenbmc["@odata.id"] =
        boost::urls::format("/redfish/v1/Managers/{}#/Oem/OpenBmc",
                            BMCWEB_REDFISH_MANAGER_URI_NAME);

    nlohmann::json::object_t certificates;
    certificates["@odata.id"] =
        boost::urls::format("/redfish/v1/Managers/{}/Truststore/Certificates",
                            BMCWEB_REDFISH_MANAGER_URI_NAME);
    oemOpenbmc["Certificates"] = std::move(certificates);

    if constexpr (BMCWEB_REDFISH_OEM_MANAGER_FAN_DATA)
    {
        auto pids = std::make_shared<GetPIDValues>(asyncResp);
        pids->run();
    }
}

inline void handlePatchManagerOpenBmc(
    const SubRequest& req, const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& /*managerId*/)
{
    nlohmann::json::object_t payload = req.payload();

    std::optional<nlohmann::json::object_t> pidControllers;
    std::optional<nlohmann::json::object_t> fanControllers;
    std::optional<nlohmann::json::object_t> fanZones;
    std::optional<nlohmann::json::object_t> stepwiseControllers;
    std::optional<std::string> profile;

    if (!json_util::readJsonObject(
            payload, asyncResp->res, "OpenBmc/Fan/PidControllers",
            pidControllers, "OpenBmc/Fan/FanControllers", fanControllers,
            "OpenBmc/Fan/FanZones", fanZones, "OpenBmc/Fan/StepwiseControllers",
            stepwiseControllers, "OpenBmc/Fan/Profile", profile))
    {
        return;
    }

    if (pidControllers || fanControllers || fanZones || stepwiseControllers ||
        profile)
    {
        if constexpr (BMCWEB_REDFISH_OEM_MANAGER_FAN_DATA)
        {
            std::vector<
                std::pair<std::string, std::optional<nlohmann::json::object_t>>>
                configuration;

            if (pidControllers)
            {
                configuration.emplace_back("PidControllers",
                                           std::move(pidControllers));
            }
            if (fanControllers)
            {
                configuration.emplace_back("FanControllers",
                                           std::move(fanControllers));
            }
            if (fanZones)
            {
                configuration.emplace_back("FanZones", std::move(fanZones));
            }
            if (stepwiseControllers)
            {
                configuration.emplace_back("StepwiseControllers",
                                           std::move(stepwiseControllers));
            }

            auto pid = std::make_shared<SetPIDValues>(
                asyncResp, std::move(configuration), profile);
            pid->run();
        }
        else
        {
            messages::propertyUnknown(asyncResp->res, "Oem");
            return;
        }
    }
}

inline void requestRoutesOpenBmcManager(RedfishService& service)
{
    REDFISH_SUB_ROUTE<"/redfish/v1/Managers/<str>/#/Oem/OpenBmc">(
        service, HttpVerb::Get)(handleGetManagerOpenBmc);

    REDFISH_SUB_ROUTE<"/redfish/v1/Managers/<str>/#/Oem/OpenBmc">(
        service, HttpVerb::Patch)(handlePatchManagerOpenBmc);
}

} // namespace redfish
