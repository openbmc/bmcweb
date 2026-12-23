#pragma once

#include "dbus_utility.hpp"
#include "logging.hpp"
#include "utils/dbus_utils.hpp"

#include <sdbusplus/unpack_properties.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace redfish
{
struct DbusEventLogEntry
{
    // represents a subset of an instance of dbus interface
    // xyz.openbmc_project.Logging.Entry

    uint32_t Id = 0;
    std::string Message;
    const std::string* Path = nullptr;
    const std::string* Resolution = nullptr;
    bool Resolved = false;
    std::string ServiceProviderNotify;
    std::string Severity;
    uint64_t Timestamp = 0;
    uint64_t UpdateTimestamp = 0;
};

inline std::optional<DbusEventLogEntry> fillDbusEventLogEntryFromPropertyMap(
    const dbus::utility::DBusPropertiesMap& resp)
{
    DbusEventLogEntry entry;

    // clang-format off
    bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), resp,
        "Id", entry.Id,
        "Message", entry.Message,
        "Path", entry.Path,
        "Resolution", entry.Resolution,
        "Resolved", entry.Resolved,
        "ServiceProviderNotify", entry.ServiceProviderNotify,
        "Severity", entry.Severity,
        "Timestamp", entry.Timestamp,
        "UpdateTimestamp", entry.UpdateTimestamp
    );
    // clang-format on
    if (!success)
    {
        return std::nullopt;
    }
    return entry;
}

// Non-owning view into a ManagedObjectType entry's D-Bus properties.
// All pointer members borrow from the caller's property maps and must not
// escape the synchronous callback.
struct DbusEventLogEntryView
{
    uint32_t Id = 0;
    const std::string* Message = nullptr;
    const std::string* Path = nullptr;
    const std::string* Resolution = nullptr;
    bool Resolved = false;
    const std::string* ServiceProviderNotify = nullptr;
    const std::string* Severity = nullptr;
    uint64_t Timestamp = 0;
    uint64_t UpdateTimestamp = 0;
};

inline std::optional<DbusEventLogEntryView>
    fillDbusEventLogEntryViewFromPropertyMaps(
        const dbus::utility::DBusPropertiesMap& entryProps,
        const dbus::utility::DBusPropertiesMap* filePathProps)
{
    DbusEventLogEntryView entry;

    // clang-format off
    bool success = sdbusplus::unpackPropertiesNoThrow(
        dbus_utils::UnpackErrorPrinter(), entryProps,
        "Id", entry.Id,
        "Message", entry.Message,
        "Resolution", entry.Resolution,
        "Resolved", entry.Resolved,
        "ServiceProviderNotify", entry.ServiceProviderNotify,
        "Severity", entry.Severity,
        "Timestamp", entry.Timestamp,
        "UpdateTimestamp", entry.UpdateTimestamp
    );
    // clang-format on
    if (!success)
    {
        return std::nullopt;
    }

    if (filePathProps != nullptr)
    {
        // clang-format off
        success = sdbusplus::unpackPropertiesNoThrow(
            dbus_utils::UnpackErrorPrinter(), *filePathProps,
            "Path", entry.Path
        );
        // clang-format on
        if (!success)
        {
            return std::nullopt;
        }
    }

    // unpackPropertiesNoThrow treats pointer outputs as optional, so verify
    // required string properties are present.
    if (entry.Message == nullptr || entry.ServiceProviderNotify == nullptr ||
        entry.Severity == nullptr)
    {
        BMCWEB_LOG_ERROR(
            "Missing required DBus property in xyz.openbmc_project.Logging.Entry");
        return std::nullopt;
    }
    return entry;
}
} // namespace redfish
