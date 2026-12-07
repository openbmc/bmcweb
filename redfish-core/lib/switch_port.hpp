// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "app.hpp"
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages.hpp"
#include "fabric.hpp"
#include "generated/enums/port.hpp"
#include "generated/enums/resource.hpp"
#include "http_request.hpp"
#include "logging.hpp"
#include "query.hpp"
#include "registries/privilege_registry.hpp"

#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/message/native_types.hpp>
#include <sdbusplus/unpack_properties.hpp>

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace redfish
{
inline port::PortType dBusSensorPortTypeToRedfish(const std::string& portType)
{
    if (portType ==
        "xyz.openbmc_project.Inventory.Connector.Port.PortType.DownstreamPort")
    {
        return port::PortType::DownstreamPort;
    }

    if (portType ==
        "xyz.openbmc_project.Inventory.Connector.Port.PortType.UpstreamPort")
    {
        return port::PortType::UpstreamPort;
    }

    return port::PortType::Invalid;
}

inline port::LinkStatus dBusSensorPortLinkStatusToRedfish(
    const std::string& linkStatus)
{
    if (linkStatus ==
        "xyz.openbmc_project.Inventory.Connector.Port.LinkStatus.LinkUp")
    {
        return port::LinkStatus::LinkUp;
    }

    if (linkStatus ==
        "xyz.openbmc_project.Inventory.Connector.Port.LinkStatus.LinkDown")
    {
        return port::LinkStatus::LinkDown;
    }

    return port::LinkStatus::Invalid;
}

inline std::string dBusSensorPortProtocolToRedfish(
    const std::string& portProtocol)
{
    if (portProtocol ==
        "xyz.openbmc_project.Inventory.Connector.Port.PortProtocol.PCIe")
    {
        return "PCIe";
    }

    return "Unknown";
}

inline void afterGetFabricSwitchPortInfo(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::DBusPropertiesMap& properties)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBus response error on GetAllProperties {}",
                         ec.value());
        messages::internalError(asyncResp->res);
        return;
    }

    std::optional<uint64_t> speed;
    std::optional<size_t> width;
    std::optional<std::string> portType;
    std::optional<std::string> portProtocol;
    std::optional<std::string> linkStatus;

    const bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), properties, "Speed", speed, "Width",
        width, "PortType", portType, "PortProtocol", portProtocol, "LinkStatus",
        linkStatus);

    if (!success)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    if (speed.has_value())
    {
        if (*speed != 0 && *speed != std::numeric_limits<uint64_t>::max())
        {
            // Convert from bits per second to Gigabits per second (Gbps)
            static constexpr int gbpsToBps = 1 << 30;
            const double convertedSpeed =
                static_cast<double>(*speed) / gbpsToBps;

            asyncResp->res.jsonValue["CurrentSpeedGbps"] = convertedSpeed;
        }
    }
    if (width.has_value())
    {
        if (*width != 0 && *width != std::numeric_limits<size_t>::max())
        {
            asyncResp->res.jsonValue["ActiveWidth"] = *width;
        }
    }
    if (portType.has_value())
    {
        const port::PortType portTypeEnum =
            dBusSensorPortTypeToRedfish(*portType);
        if (portTypeEnum != port::PortType::Invalid)
        {
            asyncResp->res.jsonValue["PortType"] = portTypeEnum;
        }
    }
    if (portProtocol.has_value())
    {
        const std::string portProtocolStr =
            dBusSensorPortProtocolToRedfish(*portProtocol);
        if (portProtocolStr != "Unknown")
        {
            asyncResp->res.jsonValue["PortProtocol"] = portProtocolStr;
        }
    }
    if (linkStatus.has_value())
    {
        const port::LinkStatus linkStatusEnum =
            dBusSensorPortLinkStatusToRedfish(*linkStatus);
        if (linkStatusEnum != port::LinkStatus::Invalid)
        {
            asyncResp->res.jsonValue["LinkStatus"] = linkStatusEnum;
        }
    }
}

inline nlohmann::json metricToJson(double value)
{
    // 2^63 is exact as a double, while INT64_MAX is not.
    constexpr double int64Limit = 9223372036854775808.0;
    if (!std::isfinite(value) || value < 0 || value >= int64Limit)
    {
        return nullptr;
    }
    return static_cast<int64_t>(value);
}

inline void populateMetricsProperty(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const nlohmann::json::json_pointer& jsonPtr,
    const boost::system::error_code& ec, double value)
{
    if (ec)
    {
        BMCWEB_LOG_DEBUG(
            "DBus response error on GetProperty {} for property {}", ec,
            jsonPtr.to_string());
        return;
    }

    nlohmann::json json = metricToJson(value);
    if (json.is_null())
    {
        BMCWEB_LOG_DEBUG("Received out of range value for property {}",
                         jsonPtr.to_string());
    }
    asyncResp->res.jsonValue[jsonPtr] = std::move(json);
}

inline void getMetricProperty(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& serviceName, const sdbusplus::object_path& objectPath,
    const nlohmann::json::json_pointer& jsonPtr)
{
    dbus::utility::getProperty<double>(
        serviceName, objectPath, "xyz.openbmc_project.Metric.Value", "Value",
        std::bind_front(populateMetricsProperty, asyncResp, jsonPtr));
}

inline void getMappedMetricProperty(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& serviceName, const sdbusplus::object_path& objectPath,
    std::string_view metricName,
    std::span<const std::pair<std::string_view, std::string_view>> table)
{
    for (const auto& [name, pointer] : table)
    {
        if (name != metricName)
        {
            continue;
        }
        getMetricProperty(asyncResp, serviceName, objectPath,
                          nlohmann::json::json_pointer(std::string(pointer)));
        return;
    }
}

inline std::optional<size_t> parsePcieLaneIndex(std::string_view name)
{
    constexpr std::string_view prefix = "lane_";
    constexpr size_t maxPcieLanes = 32;

    if (!name.starts_with(prefix))
    {
        return std::nullopt;
    }
    name.remove_prefix(prefix.size());

    size_t lane = 0;
    const auto [ptr, ec] = std::from_chars(name.begin(), name.end(), lane);
    if (ec != std::errc() || ptr != name.end() || lane >= maxPcieLanes)
    {
        return std::nullopt;
    }
    return lane;
}

inline void populateCdrLaneError(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp, size_t lane,
    const boost::system::error_code& ec, double value)
{
    if (ec)
    {
        BMCWEB_LOG_DEBUG(
            "DBus response error on CDR error count of lane {}: {}", lane, ec);
        return;
    }

    nlohmann::json& lanesJson =
        asyncResp->res.jsonValue["PCIeErrors"]["CDRErrorsPerLane"];
    nlohmann::json::array_t* lanes =
        lanesJson.get_ptr<nlohmann::json::array_t*>();
    if (lanes == nullptr)
    {
        lanesJson = nlohmann::json::array_t();
        lanes = lanesJson.get_ptr<nlohmann::json::array_t*>();
    }
    if (lanes->size() <= lane)
    {
        lanes->resize(lane + 1);
    }

    (*lanes)[lane] = metricToJson(value);
}

static constexpr std::array<std::pair<std::string_view, std::string_view>, 23>
    pciePortMetrics = {{
        {"correctable_error_count", "/PCIeErrors/CorrectableErrorCount"},
        {"non_fatal_error_count", "/PCIeErrors/NonFatalErrorCount"},
        {"fatal_error_count", "/PCIeErrors/FatalErrorCount"},
        {"l0_to_recovery_count", "/PCIeErrors/L0ToRecoveryCount"},
        {"replay_count", "/PCIeErrors/ReplayCount"},
        {"replay_rollover_count", "/PCIeErrors/ReplayRolloverCount"},
        {"nak_sent_count", "/PCIeErrors/NAKSentCount"},
        {"nak_received_count", "/PCIeErrors/NAKReceivedCount"},
        {"unsupported_request_count", "/PCIeErrors/UnsupportedRequestCount"},
        {"framing_error_count", "/PCIeErrors/FramingErrorCount"},
        {"link_down_count", "/PCIeErrors/LinkDownCount"},
        {"training_sequence_error_count",
         "/PCIeErrors/TrainingSequenceErrorCount"},
        {"completion_credit_exhaustion_drops",
         "/PCIeMetrics/CompletionCreditExhaustionDrops"},
        {"np_credit_exhaustion_drops", "/PCIeMetrics/NPCreditExhaustionDrops"},
        {"inbound_completion_tlp_bytes",
         "/PCIeMetrics/InboundCompletionTLPBytes"},
        {"inbound_completion_tlp_count",
         "/PCIeMetrics/InboundCompletionTLPCount"},
        {"outbound_completion_tlp_bytes",
         "/PCIeMetrics/OutboundCompletionTLPBytes"},
        {"outbound_completion_tlp_count",
         "/PCIeMetrics/OutboundCompletionTLPCount"},
        {"outbound_read_tlp_bytes", "/PCIeMetrics/OutboundReadTLPBytes"},
        {"outbound_read_tlp_count", "/PCIeMetrics/OutboundReadTLPCount"},
        {"outbound_write_tlp_bytes", "/PCIeMetrics/OutboundWriteTLPBytes"},
        {"outbound_write_tlp_count", "/PCIeMetrics/OutboundWriteTLPCount"},
        {"tag_unavailability_drops", "/PCIeMetrics/TagUnavailabilityDrops"},
    }};

inline void handleFabricSwitchPortMetricsPathPortMetricsGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& object)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBus response error on GetAssociatedSubTree{}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    for (const auto& [path, service] : object)
    {
        if (service.size() != 1)
        {
            continue;
        }

        sdbusplus::object_path objectPah(path);

        const std::string metricType = objectPah.parent_path().filename();
        const std::string metricName = objectPah.filename();

        if (metricType == "cdr_error_count" &&
            objectPah.parent_path().parent_path().filename() == "pcie")
        {
            const std::optional<size_t> lane = parsePcieLaneIndex(metricName);
            if (lane)
            {
                dbus::utility::getProperty<double>(
                    service.begin()->first, path,
                    "xyz.openbmc_project.Metric.Value", "Value",
                    std::bind_front(populateCdrLaneError, asyncResp, *lane));
            }
            continue;
        }

        if (metricType != "pcie")
        {
            continue;
        }

        getMappedMetricProperty(asyncResp, service.begin()->first, path,
                                metricName, pciePortMetrics);
    }
}

inline void handleFabricSwitchPortPathPortMetricsGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId,
    const std::string& portId, const std::string& portPath,
    [[maybe_unused]] const std::string& serviceName)
{
    asyncResp->res.jsonValue["@odata.type"] = "#PortMetrics.v1_8_0.PortMetrics";
    asyncResp->res.jsonValue["@odata.id"] = boost::urls::format(
        "/redfish/v1/Fabrics/{}/Switches/{}/Ports/{}/Metrics", fabricId,
        switchId, portId);
    asyncResp->res.jsonValue["Id"] = "Metrics";
    asyncResp->res.jsonValue["Name"] =
        std::format("{} {} Port Metrics", switchId, portId);

    const sdbusplus::object_path associationPath =
        sdbusplus::object_path(portPath) / "measured_by";
    dbus::utility::getAssociatedSubTree(
        associationPath, sdbusplus::object_path("/xyz/openbmc_project/metric"),
        0, std::array<std::string_view, 1>{"xyz.openbmc_project.Metric.Value"},
        std::bind_front(handleFabricSwitchPortMetricsPathPortMetricsGet,
                        asyncResp));
}

inline void handleFabricSwitchPortPathPortGet(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId,
    const std::string& portId, const std::string& portPath,
    const std::string& serviceName)
{
    asyncResp->res.jsonValue["@odata.type"] = "#Port.v1_4_0.Port";
    asyncResp->res.jsonValue["@odata.id"] =
        boost::urls::format("/redfish/v1/Fabrics/{}/Switches/{}/Ports/{}",
                            fabricId, switchId, portId);
    asyncResp->res.jsonValue["Id"] = portId;
    asyncResp->res.jsonValue["Name"] =
        std::format("{} {} Port", switchId, portId);

    nlohmann::json& status = asyncResp->res.jsonValue["Status"];
    status["Health"] = resource::Health::OK;
    status["State"] = resource::State::Enabled;

    asyncResp->res.jsonValue["Metrics"]["@odata.id"] = boost::urls::format(
        "/redfish/v1/Fabrics/{}/Switches/{}/Ports/{}/Metrics", fabricId,
        switchId, portId);

    dbus::utility::getAllProperties(
        serviceName, portPath, "xyz.openbmc_project.Inventory.Connector.Port",
        std::bind_front(afterGetFabricSwitchPortInfo, asyncResp));
}

inline void afterHandleFabricSwitchPortPaths(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& portId,
    const std::function<void(const std::string& portPath,
                             const std::string& serviceName)>& callback,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreeResponse& object)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBus response error on GetAssociatedSubTreeById {}",
                         ec);
        messages::internalError(asyncResp->res);
        return;
    }

    std::string portPath;
    std::string serviceName;
    for (const auto& [path, service] : object)
    {
        std::string portName = sdbusplus::object_path(path).filename();
        if (portName == portId)
        {
            portPath = path;
            if (service.size() != 1)
            {
                messages::internalError(asyncResp->res);
                return;
            }
            serviceName = service.begin()->first;
            break;
        }
    }

    if (portPath.empty())
    {
        messages::resourceNotFound(asyncResp->res, "Port", portId);
        return;
    }

    callback(portPath, serviceName);
}

inline void getAssociatedPortPath(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& portId,
    std::function<void(const std::string& portPath,
                       const std::string& serviceName)>&& callback,
    const std::string& switchPath)
{
    std::string associationPath = switchPath + "/connecting";
    dbus::utility::getAssociatedSubTree(
        associationPath,
        sdbusplus::object_path{"/xyz/openbmc_project/inventory"}, 0,
        std::array<std::string_view, 1>{
            "xyz.openbmc_project.Inventory.Connector.Port"},
        std::bind_front(afterHandleFabricSwitchPortPaths, asyncResp, portId,
                        std::move(callback)));
}

inline void handleFabricSwitchPathPortCollection(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId,
    const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& object)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBus response error on GetSubTreePaths {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    asyncResp->res.jsonValue["@odata.type"] = "#PortCollection.PortCollection";
    asyncResp->res.jsonValue["@odata.id"] = boost::urls::format(
        "/redfish/v1/Fabrics/{}/Switches/{}/Ports", fabricId, switchId);
    asyncResp->res.jsonValue["Name"] = switchId + " Port Collection";

    asyncResp->res.jsonValue["Members@odata.count"] = object.size();

    nlohmann::json::array_t members;
    for (const std::string& path : object)
    {
        std::string name = sdbusplus::object_path(path).filename();
        nlohmann::json::object_t member;
        member["@odata.id"] =
            boost::urls::format("/redfish/v1/Fabrics/{}/Switches/{}/Ports/{}",
                                fabricId, switchId, name);
        members.emplace_back(std::move(member));
    }

    asyncResp->res.jsonValue["Members"] = std::move(members);
}

inline void getFabricSwitchPortPaths(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId,
    const std::string& switchPath, const std::string& /*switchService*/)
{
    std::string associationPath = switchPath + "/connecting";
    dbus::utility::getAssociatedSubTreePaths(
        associationPath,
        sdbusplus::object_path{"/xyz/openbmc_project/inventory"}, 0,
        std::array<std::string_view, 1>{
            "xyz.openbmc_project.Inventory.Connector.Port"},
        std::bind_front(handleFabricSwitchPathPortCollection, asyncResp,
                        fabricId, switchId));
}

inline void handleFabricSwitchPortPathsSwitchCollection(
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const boost::system::error_code& ec,
    const dbus::utility::MapperGetSubTreePathsResponse& object)
{
    if (ec)
    {
        BMCWEB_LOG_ERROR("DBus response error on GetSubTreePaths {}", ec);
        messages::internalError(asyncResp->res);
        return;
    }

    asyncResp->res.jsonValue["@odata.id"] =
        boost::urls::format("/redfish/v1/Fabrics/{}/Switches", fabricId);
    asyncResp->res.jsonValue["@odata.type"] =
        "#SwitchCollection.SwitchCollection";
    asyncResp->res.jsonValue["Name"] = fabricId + " Switch Collection";

    asyncResp->res.jsonValue["Members@odata.count"] = object.size();

    nlohmann::json::array_t members;
    for (const std::string& path : object)
    {
        nlohmann::json::object_t member;
        std::string name = sdbusplus::object_path(path).filename();
        member["@odata.id"] = boost::urls::format(
            "/redfish/v1/Fabrics/{}/Switches/{}", fabricId, name);
        members.emplace_back(std::move(member));
    }

    asyncResp->res.jsonValue["Members"] = std::move(members);
}

inline void handleFabricSwitchPortMetricsGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId,
    const std::string& portId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    getFabricSwitchPath(
        asyncResp, fabricId, switchId,
        [asyncResp, fabricId, switchId,
         portId](const std::string& switchPath,
                 const std::string& /*switchService*/) {
            getAssociatedPortPath(
                asyncResp, portId,
                std::bind_front(handleFabricSwitchPortPathPortMetricsGet,
                                asyncResp, fabricId, switchId, portId),
                switchPath);
        });
}

inline void handleFabricSwitchPortGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId,
    const std::string& portId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    getFabricSwitchPath(
        asyncResp, fabricId, switchId,
        [asyncResp, fabricId, switchId,
         portId](const std::string& switchPath,
                 const std::string& /*switchService*/) {
            getAssociatedPortPath(
                asyncResp, portId,
                std::bind_front(handleFabricSwitchPortPathPortGet, asyncResp,
                                fabricId, switchId, portId),
                switchPath);
        });
}

inline void handleFabricSwitchPortsCollectionGet(
    App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::string& fabricId, const std::string& switchId)
{
    if (!redfish::setUpRedfishRoute(app, req, asyncResp))
    {
        return;
    }

    getFabricSwitchPath(asyncResp, fabricId, switchId,
                        std::bind_front(getFabricSwitchPortPaths, asyncResp,
                                        fabricId, switchId));
}

inline void requestRoutesFabricSwitchPort(App& app)
{
    BMCWEB_ROUTE(app, "/redfish/v1/Fabrics/<str>/Switches/<str>/Ports/")
        .privileges(redfish::privileges::getPortCollection)
        .methods(boost::beast::http::verb::get)(std::bind_front(
            handleFabricSwitchPortsCollectionGet, std::ref(app)));

    BMCWEB_ROUTE(app, "/redfish/v1/Fabrics/<str>/Switches/<str>/Ports/<str>/")
        .privileges(redfish::privileges::getPort)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handleFabricSwitchPortGet, std::ref(app)));

    BMCWEB_ROUTE(
        app, "/redfish/v1/Fabrics/<str>/Switches/<str>/Ports/<str>/Metrics/")
        .privileges(redfish::privileges::getPortMetrics)
        .methods(boost::beast::http::verb::get)(
            std::bind_front(handleFabricSwitchPortMetricsGet, std::ref(app)));
}
} // namespace redfish
