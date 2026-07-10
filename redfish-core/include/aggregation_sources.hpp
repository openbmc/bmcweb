// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "dbus_singleton.hpp"
#include "dbus_utility.hpp"
#include "logging.hpp"
#include "utility.hpp"

#include <boost/system/error_code.hpp>
#include <boost/url/url.hpp>
#include <sdbusplus/bus/match.hpp>
#include <sdbusplus/message.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace redfish
{

struct AggregationSource
{
    boost::urls::url url;
    std::string username;
    std::string password;
};

static constexpr const char* satelliteControllerIface =
    "xyz.openbmc_project.Configuration.SatelliteController";

// Single owner of all aggregation source state:
//  - REST-created sources (writable, may carry credentials)
//  - Entity Manager managed sources (read-only via REST). These are kept
//    current by this class itself: it loads them at construction, follows
//    D-Bus InterfacesAdded / InterfacesRemoved signals and resyncs whenever
//    Entity Manager (re)appears on the bus.
// REST-created sources take precedence on a name collision.
class AggregationSources
{
  public:
    AggregationSources()
    {
        // Without a D-Bus connection (e.g. unit tests) only the REST-created
        // sources are usable
        if (crow::connections::systemBus == nullptr)
        {
            return;
        }

        syncEmSources();

        satelliteConfigAddedMatcher = std::make_unique<sdbusplus::bus::match_t>(
            *crow::connections::systemBus,
            "type='signal',member='InterfacesAdded',"
            "interface='org.freedesktop.DBus.ObjectManager',"
            "path='/xyz/openbmc_project/inventory'",
            std::bind_front(&AggregationSources::handleSatelliteAdded, this));

        satelliteConfigRemovedMatcher =
            std::make_unique<sdbusplus::bus::match_t>(
                *crow::connections::systemBus,
                "type='signal',member='InterfacesRemoved',"
                "interface='org.freedesktop.DBus.ObjectManager',"
                "path='/xyz/openbmc_project/inventory'",
                std::bind_front(&AggregationSources::handleSatelliteRemoved,
                                this));

        emOwnerChangedMatcher = std::make_unique<sdbusplus::bus::match_t>(
            *crow::connections::systemBus,
            "type='signal',member='NameOwnerChanged',"
            "interface='org.freedesktop.DBus',path='/org/freedesktop/DBus',"
            "arg0='xyz.openbmc_project.EntityManager'",
            std::bind_front(
                &AggregationSources::handleEntityManagerOwnerChanged, this));
    }

    // The D-Bus matchers capture `this`
    AggregationSources(const AggregationSources&) = delete;
    AggregationSources& operator=(const AggregationSources&) = delete;
    AggregationSources(AggregationSources&&) = delete;
    AggregationSources& operator=(AggregationSources&&) = delete;
    ~AggregationSources() = default;

    bool empty() const
    {
        return rest.empty() && em.empty();
    }

    bool contains(const std::string& name) const
    {
        return rest.contains(name) || em.contains(name);
    }

    // URL of the named source, or nullptr if unknown
    const boost::urls::url* findUrl(const std::string& name) const
    {
        if (auto it = rest.find(name); it != rest.end())
        {
            return &it->second.url;
        }
        if (auto it = em.find(name); it != em.end())
        {
            return &it->second;
        }
        return nullptr;
    }

    // REST-created source (with credentials), or nullptr
    const AggregationSource* findRest(const std::string& name) const
    {
        auto it = rest.find(name);
        return it != rest.end() ? &it->second : nullptr;
    }

    // Basic auth header for a REST-created source. Only available if both
    // username and password are set.
    std::optional<std::string> basicAuthHeader(const std::string& name) const
    {
        const AggregationSource* source = findRest(name);
        if (source == nullptr || source->username.empty() ||
            source->password.empty())
        {
            return std::nullopt;
        }
        return crow::utility::createBasicAuthHeader(source->username,
                                                    source->password);
    }

    bool isEmManaged(const std::string& name) const
    {
        return em.contains(name);
    }

    bool hasUrl(const boost::urls::url& url) const
    {
        return std::ranges::any_of(
                   rest,
                   [&url](const auto& e) { return e.second.url == url; }) ||
               std::ranges::any_of(em, [&url](const auto& e) {
                   return e.second == url;
               });
    }

    // Calls f(name, url) for every unique source
    template <typename F>
    void forEach(F&& f) const
    {
        auto notOverridden = [this](const auto& entry) {
            return !rest.contains(entry.first);
        };
        for (const auto& [name, url] : em | std::views::filter(notOverridden))
        {
            f(name, url);
        }
        for (const auto& [name, source] : rest)
        {
            f(name, source.url);
        }
    }

    // Returns false if a source with this name already exists
    bool addRest(std::string name, AggregationSource source)
    {
        return rest.emplace(std::move(name), std::move(source)).second;
    }

    bool removeRest(const std::string& name)
    {
        return rest.erase(name) != 0;
    }

    // Updates only the provided fields. Returns false if the source is not a
    // REST-created one.
    bool updateRestCredentials(const std::string& name,
                               const std::optional<std::string>& username,
                               const std::optional<std::string>& password)
    {
        auto it = rest.find(name);
        if (it == rest.end())
        {
            return false;
        }
        if (username.has_value())
        {
            it->second.username = *username;
        }
        if (password.has_value())
        {
            it->second.password = *password;
        }
        return true;
    }

  private:
    friend struct AggregationSourcesTestAccess;

    using SatelliteMap = std::unordered_map<std::string, boost::urls::url>;
    using InterfacesMap =
        std::map<std::string,
                 std::map<std::string, dbus::utility::DbusVariantType>>;

    // ---- Entity Manager satellite monitoring ----

    // Re-read all satellite configs from Entity Manager and replace the
    // EM-managed sources with them
    void syncEmSources()
    {
        getSatelliteConfigs(
            std::bind_front(&AggregationSources::replaceEm, this));
    }

    // Called when Entity Manager acquires the bus name (startup or restart).
    // Satellites removed while EM was down never produce InterfacesRemoved,
    // so do a full resync of the EM-managed sources.
    void handleEntityManagerOwnerChanged(sdbusplus::message_t& msg)
    {
        std::string name;
        std::string oldOwner;
        std::string newOwner;
        msg.read(name, oldOwner, newOwner);
        if (newOwner.empty())
        {
            // EM went away; keep last known sources until it comes back and
            // the resync below replaces them.
            return;
        }
        BMCWEB_LOG_DEBUG("Entity Manager owner changed, resyncing satellites");
        syncEmSources();
    }

    // Replace the EM-managed sources with the given satellite information
    void replaceEm(const boost::system::error_code& ec,
                   const SatelliteMap& satelliteInfo)
    {
        if (ec)
        {
            // Keep existing state; the D-Bus signals / owner change will
            // populate it later.
            return;
        }
        BMCWEB_LOG_DEBUG("There were {} satellite configs found",
                         std::to_string(satelliteInfo.size()));
        em = satelliteInfo;
        print();
    }

    // Called when a new D-Bus object is added to the inventory path.
    // If it exposes a SatelliteController interface, update the EM sources.
    void handleSatelliteAdded(sdbusplus::message_t& msg)
    {
        sdbusplus::object_path objPath;
        InterfacesMap interfaces;
        msg.read(objPath, interfaces);
        addSatellite(objPath, interfaces);
    }

    void addSatellite(const sdbusplus::object_path& objPath,
                      const InterfacesMap& interfaces)
    {
        auto it = std::ranges::find_if(interfaces, [](const auto& iface) {
            return iface.first == satelliteControllerIface;
        });
        if (it == interfaces.end())
        {
            return;
        }

        BMCWEB_LOG_DEBUG("SatelliteController added via signal at {}",
                         objPath.str);

        SatelliteMap satelliteInfo;
        addSatelliteConfig(it->second, satelliteInfo);

        for (const auto& [name, url] : satelliteInfo)
        {
            em[name] = url;
        }

        print();
    }

    void handleSatelliteRemoved(sdbusplus::message_t& msg)
    {
        sdbusplus::object_path objPath;
        std::vector<std::string> interfaces;
        msg.read(objPath, interfaces);
        removeSatellite(objPath, interfaces);
    }

    void removeSatellite(const sdbusplus::object_path& objPath,
                         const std::vector<std::string>& interfaces)
    {
        bool isSatellite =
            std::ranges::any_of(interfaces, [](const std::string& iface) {
                return iface == satelliteControllerIface;
            });

        if (!isSatellite)
        {
            return;
        }

        // Extract the last segment of the removed object path
        const std::string& fullPath = objPath.str;
        std::size_t lastSlash = fullPath.rfind('/');
        if (lastSlash == std::string::npos)
        {
            return;
        }
        std::string removedSegment = fullPath.substr(lastSlash + 1);

        // Erase the EM source whose escaped name matches the removed segment
        std::erase_if(em, [&removedSegment](const auto& entry) {
            std::string escapedKey = entry.first;
            dbus::utility::escapePathForDbus(escapedKey);
            return escapedKey == removedSegment;
        });

        BMCWEB_LOG_DEBUG("SatelliteController removed via signal at {}, "
                         "EM satellite sources now: {}",
                         objPath.str, em.size());
        print();
    }

    // Polls D-Bus to get all available satellite config information
    // Expects a handler which interacts with the returned configs
    static void getSatelliteConfigs(
        std::function<void(const boost::system::error_code&,
                           const SatelliteMap&)>
            handler)
    {
        BMCWEB_LOG_DEBUG("Gathering satellite configs");

        SatelliteMap satelliteInfo;
        sdbusplus::object_path path("/xyz/openbmc_project/inventory");
        dbus::utility::getManagedObjects(
            "xyz.openbmc_project.EntityManager", path,
            [handler{std::move(handler)},
             satelliteInfo = std::move(satelliteInfo)](
                const boost::system::error_code& ec,
                const dbus::utility::ManagedObjectType& objects) mutable {
                if (ec)
                {
                    BMCWEB_LOG_ERROR("DBUS response error {}, {}", ec.value(),
                                     ec.message());
                    handler(ec, satelliteInfo);
                    return;
                }

                // Maps a chosen alias representing a satellite BMC to a url
                // containing the information required to create a http
                // connection to the satellite
                findSatelliteConfigs(objects, satelliteInfo);

                if (!satelliteInfo.empty())
                {
                    BMCWEB_LOG_DEBUG(
                        "Redfish Aggregation enabled with {} satellite BMCs",
                        std::to_string(satelliteInfo.size()));
                }
                else
                {
                    BMCWEB_LOG_DEBUG(
                        "Redfish aggregation enabled, but no satellite BMCs detected");
                }
                handler(ec, satelliteInfo);
            });
    }

    // Search D-Bus objects for satellite config objects and add their
    // information if valid
    static void findSatelliteConfigs(
        const dbus::utility::ManagedObjectType& objects,
        SatelliteMap& satelliteInfo)
    {
        for (const auto& objectPath : objects)
        {
            for (const auto& interface : objectPath.second)
            {
                if (interface.first == satelliteControllerIface)
                {
                    BMCWEB_LOG_DEBUG("Found Satellite Controller at {}",
                                     objectPath.first.str);

                    if (!satelliteInfo.empty())
                    {
                        BMCWEB_LOG_ERROR(
                            "Redfish Aggregation only supports one satellite!");
                        BMCWEB_LOG_DEBUG("Clearing all satellite data");
                        satelliteInfo.clear();
                        return;
                    }

                    addSatelliteConfig(interface.second, satelliteInfo);
                }
            }
        }
    }

    template <typename PropertiesMap>
    static void addSatelliteConfig(const PropertiesMap& properties,
                                   SatelliteMap& satelliteInfo)
    {
        boost::urls::url url;
        std::string prefix;

        for (const auto& prop : properties)
        {
            if (prop.first == "Hostname")
            {
                const std::string* propVal =
                    std::get_if<std::string>(&prop.second);
                if (propVal == nullptr)
                {
                    BMCWEB_LOG_ERROR("Invalid Hostname value");
                    return;
                }
                url.set_host(*propVal);
            }

            else if (prop.first == "Port")
            {
                const uint64_t* propVal = std::get_if<uint64_t>(&prop.second);
                if (propVal == nullptr)
                {
                    BMCWEB_LOG_ERROR("Invalid Port value");
                    return;
                }

                if (*propVal > std::numeric_limits<uint16_t>::max())
                {
                    BMCWEB_LOG_ERROR("Port value out of range");
                    return;
                }
                url.set_port(std::to_string(static_cast<uint16_t>(*propVal)));
            }

            else if (prop.first == "AuthType")
            {
                const std::string* propVal =
                    std::get_if<std::string>(&prop.second);
                if (propVal == nullptr)
                {
                    BMCWEB_LOG_ERROR("Invalid AuthType value");
                    return;
                }

                if (*propVal == "None")
                {
                    url.set_scheme("http");
                }
                else if (*propVal == "MTLS")
                {
                    url.set_scheme("https");
                }
                else
                {
                    BMCWEB_LOG_ERROR(
                        R"(Unsupported AuthType value: {} , only "None" and "MTLS" are supported)",
                        *propVal);
                    return;
                }
            }
            else if (prop.first == "Name")
            {
                const std::string* propVal =
                    std::get_if<std::string>(&prop.second);
                if (propVal != nullptr && !propVal->empty())
                {
                    prefix = *propVal;
                    BMCWEB_LOG_DEBUG("Using Name property {} as prefix",
                                     prefix);
                }
                else
                {
                    BMCWEB_LOG_DEBUG(
                        "Invalid or empty Name property, invalid satellite config");
                    return;
                }
            }
        } // Finished reading properties

        // Make sure all required config information was made available
        if (url.host().empty())
        {
            BMCWEB_LOG_ERROR("Satellite config {} missing Host", prefix);
            return;
        }

        if (!url.has_port())
        {
            BMCWEB_LOG_ERROR("Satellite config {} missing Port", prefix);
            return;
        }

        if (!url.has_scheme())
        {
            BMCWEB_LOG_ERROR("Satellite config {} missing AuthType", prefix);
            return;
        }

        std::string resultString;
        auto result = satelliteInfo.insert_or_assign(prefix, std::move(url));
        if (result.second)
        {
            resultString = "Added new satellite config ";
        }
        else
        {
            resultString = "Updated existing satellite config ";
        }

        BMCWEB_LOG_DEBUG("{}{} at {}://{}", resultString, prefix,
                         result.first->second.scheme(),
                         result.first->second.encoded_host_and_port());
    }

    void print() const
    {
        BMCWEB_LOG_DEBUG("REST aggregation sources ({}):", rest.size());
        for (const auto& [name, source] : rest)
        {
            BMCWEB_LOG_DEBUG(
                "  [{}] url={}://{} username={}", name, source.url.scheme(),
                source.url.encoded_host_and_port(), source.username);
        }
        BMCWEB_LOG_DEBUG("EM satellite sources ({}):", em.size());
        for (const auto& [name, url] : em)
        {
            BMCWEB_LOG_DEBUG("  [{}] url={}://{}", name, url.scheme(),
                             url.encoded_host_and_port());
        }
    }

    // REST-created aggregation sources with their URLs and optional
    // credentials
    std::unordered_map<std::string, AggregationSource> rest;

    // Cache of satellite sources managed by Entity Manager
    SatelliteMap em;

    std::unique_ptr<sdbusplus::bus::match_t> satelliteConfigAddedMatcher;
    std::unique_ptr<sdbusplus::bus::match_t> satelliteConfigRemovedMatcher;
    std::unique_ptr<sdbusplus::bus::match_t> emOwnerChangedMatcher;
};

} // namespace redfish
