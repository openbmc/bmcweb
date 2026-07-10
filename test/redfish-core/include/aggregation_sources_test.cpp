// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "aggregation_sources.hpp"
#include "dbus_utility.hpp"
#include "utility.hpp"

#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/url.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include <gtest/gtest.h>

namespace redfish
{

// Gives the tests access to the D-Bus driven part of AggregationSources
// without needing a real bus
struct AggregationSourcesTestAccess
{
    using SatelliteMap = std::unordered_map<std::string, boost::urls::url>;
    using InterfacesMap =
        std::map<std::string,
                 std::map<std::string, dbus::utility::DbusVariantType>>;

    static void interfacesAdded(AggregationSources& s, const std::string& path,
                                const InterfacesMap& interfaces)
    {
        s.addSatellite(sdbusplus::object_path(path), interfaces);
    }

    static void interfacesRemoved(AggregationSources& s,
                                  const std::string& path,
                                  const std::vector<std::string>& interfaces)
    {
        s.removeSatellite(sdbusplus::object_path(path), interfaces);
    }

    static void replaceEm(AggregationSources& s,
                          const boost::system::error_code& ec,
                          const SatelliteMap& map)
    {
        s.replaceEm(ec, map);
    }

    static void findConfigs(const dbus::utility::ManagedObjectType& objects,
                            SatelliteMap& map)
    {
        AggregationSources::findSatelliteConfigs(objects, map);
    }
};

namespace
{

using Access = AggregationSourcesTestAccess;

AggregationSource makeSource(const std::string& url,
                             const std::string& user = "",
                             const std::string& pass = "")
{
    return AggregationSource{boost::urls::url(url), user, pass};
}

std::map<std::string, dbus::utility::DbusVariantType> satelliteProps(
    const std::string& name, const std::string& host, uint64_t port,
    const std::string& authType)
{
    return {
        {"Name", name},
        {"Hostname", host},
        {"Port", port},
        {"AuthType", authType},
    };
}

Access::InterfacesMap satelliteInterfaces(
    const std::string& name, const std::string& host, uint64_t port,
    const std::string& authType = "MTLS")
{
    Access::InterfacesMap interfaces;
    interfaces[satelliteControllerIface] =
        satelliteProps(name, host, port, authType);
    return interfaces;
}

std::set<std::string> names(const AggregationSources& s)
{
    std::set<std::string> result;
    s.forEach([&result](const std::string& name, const boost::urls::url&) {
        result.insert(name);
    });
    return result;
}

// ---- Empty / lookup -------------------------------------------------------

TEST(AggregationSources, StartsEmptyWithoutDbus)
{
    AggregationSources s;
    EXPECT_TRUE(s.empty());
    EXPECT_FALSE(s.contains("a"));
    EXPECT_EQ(s.findUrl("a"), nullptr);
    EXPECT_EQ(s.findRest("a"), nullptr);
    EXPECT_FALSE(s.isEmManaged("a"));
    EXPECT_TRUE(names(s).empty());
}

TEST(AggregationSources, AddRestMakesSourceVisible)
{
    AggregationSources s;
    EXPECT_TRUE(s.addRest("a", makeSource("https://10.0.0.1:443", "u", "p")));

    EXPECT_FALSE(s.empty());
    EXPECT_TRUE(s.contains("a"));
    EXPECT_FALSE(s.isEmManaged("a"));

    const boost::urls::url* url = s.findUrl("a");
    ASSERT_NE(url, nullptr);
    EXPECT_EQ(url->host(), "10.0.0.1");

    const AggregationSource* rest = s.findRest("a");
    ASSERT_NE(rest, nullptr);
    EXPECT_EQ(rest->username, "u");
    EXPECT_EQ(rest->password, "p");
}

TEST(AggregationSources, AddRestRejectsDuplicateName)
{
    AggregationSources s;
    EXPECT_TRUE(s.addRest("a", makeSource("https://10.0.0.1:443")));
    EXPECT_FALSE(s.addRest("a", makeSource("https://10.0.0.2:443")));

    // original is kept
    EXPECT_EQ(s.findUrl("a")->host(), "10.0.0.1");
}

TEST(AggregationSources, RemoveRest)
{
    AggregationSources s;
    s.addRest("a", makeSource("https://10.0.0.1:443"));

    EXPECT_TRUE(s.removeRest("a"));
    EXPECT_FALSE(s.contains("a"));
    EXPECT_FALSE(s.removeRest("a"));
    EXPECT_TRUE(s.empty());
}

// ---- Credentials ----------------------------------------------------------

TEST(AggregationSources, UpdateRestCredentialsUpdatesOnlyProvidedFields)
{
    AggregationSources s;
    s.addRest("a", makeSource("https://10.0.0.1:443", "u", "p"));

    EXPECT_TRUE(s.updateRestCredentials("a", "newuser", std::nullopt));
    EXPECT_EQ(s.findRest("a")->username, "newuser");
    EXPECT_EQ(s.findRest("a")->password, "p");

    EXPECT_TRUE(s.updateRestCredentials("a", std::nullopt, "newpass"));
    EXPECT_EQ(s.findRest("a")->username, "newuser");
    EXPECT_EQ(s.findRest("a")->password, "newpass");

    EXPECT_TRUE(s.updateRestCredentials("a", std::nullopt, std::nullopt));
    EXPECT_EQ(s.findRest("a")->username, "newuser");
    EXPECT_EQ(s.findRest("a")->password, "newpass");
}

TEST(AggregationSources, UpdateRestCredentialsFailsForUnknownSource)
{
    AggregationSources s;
    EXPECT_FALSE(s.updateRestCredentials("nope", "u", "p"));
}

TEST(AggregationSources, UpdateRestCredentialsFailsForEmSource)
{
    AggregationSources s;
    Access::replaceEm(s, {},
                      {{"em", boost::urls::url("https://10.0.0.9:443")}});

    EXPECT_TRUE(s.isEmManaged("em"));
    EXPECT_FALSE(s.updateRestCredentials("em", "u", "p"));
}

TEST(AggregationSources, BasicAuthHeaderRequiresBothCredentials)
{
    AggregationSources s;
    s.addRest("both", makeSource("https://10.0.0.1:443", "user", "pass"));
    s.addRest("userOnly", makeSource("https://10.0.0.2:443", "user", ""));
    s.addRest("passOnly", makeSource("https://10.0.0.3:443", "", "pass"));
    s.addRest("none", makeSource("https://10.0.0.4:443"));

    std::optional<std::string> header = s.basicAuthHeader("both");
    ASSERT_TRUE(header.has_value());
    EXPECT_EQ(header.value_or(""),
              crow::utility::createBasicAuthHeader("user", "pass"));

    EXPECT_FALSE(s.basicAuthHeader("userOnly").has_value());
    EXPECT_FALSE(s.basicAuthHeader("passOnly").has_value());
    EXPECT_FALSE(s.basicAuthHeader("none").has_value());
    EXPECT_FALSE(s.basicAuthHeader("unknown").has_value());
}

TEST(AggregationSources, BasicAuthHeaderNotAvailableForEmSource)
{
    AggregationSources s;
    Access::replaceEm(s, {},
                      {{"em", boost::urls::url("https://10.0.0.9:443")}});

    EXPECT_FALSE(s.basicAuthHeader("em").has_value());
}

// ---- URL lookup / duplicate detection ------------------------------------

TEST(AggregationSources, HasUrlChecksBothRestAndEm)
{
    AggregationSources s;
    s.addRest("rest", makeSource("https://10.0.0.1:443"));
    Access::replaceEm(s, {},
                      {{"em", boost::urls::url("https://10.0.0.2:443")}});

    EXPECT_TRUE(s.hasUrl(boost::urls::url("https://10.0.0.1:443")));
    EXPECT_TRUE(s.hasUrl(boost::urls::url("https://10.0.0.2:443")));
    EXPECT_FALSE(s.hasUrl(boost::urls::url("https://10.0.0.3:443")));
}

TEST(AggregationSources, FindUrlPrefersRestOnNameCollision)
{
    AggregationSources s;
    Access::replaceEm(s, {},
                      {{"same", boost::urls::url("https://10.0.0.2:443")}});
    s.addRest("same", makeSource("https://10.0.0.1:443"));

    ASSERT_NE(s.findUrl("same"), nullptr);
    EXPECT_EQ(s.findUrl("same")->host(), "10.0.0.1");
}

// ---- Iteration ------------------------------------------------------------

TEST(AggregationSources, ForEachVisitsRestAndEmSources)
{
    AggregationSources s;
    s.addRest("r1", makeSource("https://10.0.0.1:443"));
    s.addRest("r2", makeSource("https://10.0.0.2:443"));
    Access::replaceEm(s, {},
                      {{"e1", boost::urls::url("https://10.0.0.3:443")}});

    EXPECT_EQ(names(s), (std::set<std::string>{"r1", "r2", "e1"}));
}

TEST(AggregationSources, ForEachVisitsCollidingNameOnceWithRestUrl)
{
    AggregationSources s;
    Access::replaceEm(s, {},
                      {{"same", boost::urls::url("https://10.0.0.2:443")},
                       {"em", boost::urls::url("https://10.0.0.3:443")}});
    s.addRest("same", makeSource("https://10.0.0.1:443"));

    size_t visits = 0;
    std::string sameHost;
    s.forEach([&visits, &sameHost](const std::string& name,
                                   const boost::urls::url& url) {
        ++visits;
        if (name == "same")
        {
            sameHost = std::string(url.host());
        }
    });

    EXPECT_EQ(visits, 2U);
    EXPECT_EQ(sameHost, "10.0.0.1");
}

// ---- Entity Manager resync -----------------------------------------------

TEST(AggregationSources, ReplaceEmReplacesPreviousContent)
{
    AggregationSources s;
    Access::replaceEm(s, {},
                      {{"old", boost::urls::url("https://10.0.0.1:443")},
                       {"kept", boost::urls::url("https://10.0.0.2:443")}});
    ASSERT_TRUE(s.isEmManaged("old"));

    // Satellite "old" disappeared while EM was down
    Access::replaceEm(s, {},
                      {{"kept", boost::urls::url("https://10.0.0.2:443")},
                       {"new", boost::urls::url("https://10.0.0.3:443")}});

    EXPECT_FALSE(s.contains("old"));
    EXPECT_TRUE(s.isEmManaged("kept"));
    EXPECT_TRUE(s.isEmManaged("new"));
}

TEST(AggregationSources, ReplaceEmKeepsStateOnError)
{
    AggregationSources s;
    Access::replaceEm(s, {}, {{"a", boost::urls::url("https://10.0.0.1:443")}});

    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);
    Access::replaceEm(s, ec, {});

    EXPECT_TRUE(s.isEmManaged("a"));
}

TEST(AggregationSources, ReplaceEmDoesNotTouchRestSources)
{
    AggregationSources s;
    s.addRest("rest", makeSource("https://10.0.0.1:443"));
    Access::replaceEm(s, {},
                      {{"em", boost::urls::url("https://10.0.0.2:443")}});
    Access::replaceEm(s, {}, {});

    EXPECT_TRUE(s.contains("rest"));
    EXPECT_FALSE(s.contains("em"));
}

// ---- InterfacesAdded ------------------------------------------------------

TEST(AggregationSources, InterfacesAddedAddsSatellite)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));

    ASSERT_TRUE(s.isEmManaged("sat1"));
    const boost::urls::url* url = s.findUrl("sat1");
    ASSERT_NE(url, nullptr);
    EXPECT_EQ(url->scheme(), "https");
    EXPECT_EQ(url->host(), "10.1.1.1");
    EXPECT_EQ(url->port(), "443");
}

TEST(AggregationSources, InterfacesAddedMapsAuthTypeToScheme)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/a",
                            satelliteInterfaces("a", "10.1.1.1", 80, "None"));
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/b",
                            satelliteInterfaces("b", "10.1.1.2", 443, "MTLS"));

    EXPECT_EQ(s.findUrl("a")->scheme(), "http");
    EXPECT_EQ(s.findUrl("b")->scheme(), "https");
}

TEST(AggregationSources, InterfacesAddedUpdatesExistingSatellite)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.9", 8443));

    EXPECT_EQ(names(s).size(), 1U);
    EXPECT_EQ(s.findUrl("sat1")->host(), "10.1.1.9");
    EXPECT_EQ(s.findUrl("sat1")->port(), "8443");
}

TEST(AggregationSources, InterfacesAddedIgnoresOtherInterfaces)
{
    AggregationSources s;
    Access::InterfacesMap interfaces;
    interfaces["xyz.openbmc_project.Inventory.Item"] =
        satelliteProps("sat1", "10.1.1.1", 443, "MTLS");
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            interfaces);

    EXPECT_TRUE(s.empty());
}

TEST(AggregationSources, InterfacesAddedDoesNotTouchRestSources)
{
    AggregationSources s;
    s.addRest("rest", makeSource("https://10.0.0.1:443", "u", "p"));
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));

    ASSERT_NE(s.findRest("rest"), nullptr);
    EXPECT_FALSE(s.isEmManaged("rest"));
    EXPECT_TRUE(s.isEmManaged("sat1"));
}

TEST(AggregationSources, InterfacesAddedRejectsInvalidConfigs)
{
    AggregationSources s;
    const std::string path = "/xyz/openbmc_project/inventory/system/sat";

    // Empty Name
    Access::interfacesAdded(s, path, satelliteInterfaces("", "10.1.1.1", 443));
    // Missing Hostname
    {
        auto props = satelliteProps("sat", "10.1.1.1", 443, "MTLS");
        props.erase("Hostname");
        Access::InterfacesMap i;
        i[satelliteControllerIface] = props;
        Access::interfacesAdded(s, path, i);
    }
    // Missing Port
    {
        auto props = satelliteProps("sat", "10.1.1.1", 443, "MTLS");
        props.erase("Port");
        Access::InterfacesMap i;
        i[satelliteControllerIface] = props;
        Access::interfacesAdded(s, path, i);
    }
    // Missing AuthType
    {
        auto props = satelliteProps("sat", "10.1.1.1", 443, "MTLS");
        props.erase("AuthType");
        Access::InterfacesMap i;
        i[satelliteControllerIface] = props;
        Access::interfacesAdded(s, path, i);
    }
    // Unsupported AuthType
    Access::interfacesAdded(s, path,
                            satelliteInterfaces("sat", "10.1.1.1", 443, "TLS"));
    // Port out of range
    Access::interfacesAdded(s, path,
                            satelliteInterfaces("sat", "10.1.1.1", 70000));
    // Wrong type for Port
    {
        auto props = satelliteProps("sat", "10.1.1.1", 443, "MTLS");
        props["Port"] = std::string("443");
        Access::InterfacesMap i;
        i[satelliteControllerIface] = props;
        Access::interfacesAdded(s, path, i);
    }
    // Wrong type for Hostname
    {
        auto props = satelliteProps("sat", "10.1.1.1", 443, "MTLS");
        props["Hostname"] = uint64_t{1};
        Access::InterfacesMap i;
        i[satelliteControllerIface] = props;
        Access::interfacesAdded(s, path, i);
    }

    EXPECT_TRUE(s.empty());
}

// ---- InterfacesRemoved ----------------------------------------------------

TEST(AggregationSources, InterfacesRemovedRemovesSatellite)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat2",
                            satelliteInterfaces("sat2", "10.1.1.2", 443));

    Access::interfacesRemoved(s, "/xyz/openbmc_project/inventory/system/sat1",
                              {satelliteControllerIface});

    EXPECT_FALSE(s.contains("sat1"));
    EXPECT_TRUE(s.isEmManaged("sat2"));
}

TEST(AggregationSources, InterfacesRemovedMatchesDbusEscapedName)
{
    AggregationSources s;
    // '-' is not allowed in a D-Bus path, so the object path segment is the
    // escaped form of the satellite name
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat_1",
                            satelliteInterfaces("sat-1", "10.1.1.1", 443));
    ASSERT_TRUE(s.isEmManaged("sat-1"));

    Access::interfacesRemoved(s, "/xyz/openbmc_project/inventory/system/sat_1",
                              {satelliteControllerIface});

    EXPECT_FALSE(s.contains("sat-1"));
}

TEST(AggregationSources, InterfacesRemovedIgnoresOtherInterfaces)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));

    Access::interfacesRemoved(s, "/xyz/openbmc_project/inventory/system/sat1",
                              {"xyz.openbmc_project.Inventory.Item"});

    EXPECT_TRUE(s.isEmManaged("sat1"));
}

TEST(AggregationSources, InterfacesRemovedForUnknownSatelliteIsNoop)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));

    Access::interfacesRemoved(s, "/xyz/openbmc_project/inventory/system/other",
                              {satelliteControllerIface});

    EXPECT_TRUE(s.isEmManaged("sat1"));
}

TEST(AggregationSources, InterfacesRemovedWithoutSlashIsNoop)
{
    AggregationSources s;
    Access::interfacesAdded(s, "/xyz/openbmc_project/inventory/system/sat1",
                            satelliteInterfaces("sat1", "10.1.1.1", 443));

    Access::interfacesRemoved(s, "sat1", {satelliteControllerIface});

    EXPECT_TRUE(s.isEmManaged("sat1"));
}

TEST(AggregationSources, InterfacesRemovedDoesNotTouchRestSources)
{
    AggregationSources s;
    s.addRest("sat1", makeSource("https://10.0.0.1:443"));

    Access::interfacesRemoved(s, "/xyz/openbmc_project/inventory/system/sat1",
                              {satelliteControllerIface});

    EXPECT_NE(s.findRest("sat1"), nullptr);
}

// ---- Parsing of the EM managed objects ------------------------------------

dbus::utility::DBusPropertiesMap toProps(
    const std::map<std::string, dbus::utility::DbusVariantType>& m)
{
    return {m.begin(), m.end()};
}

TEST(AggregationSources, FindSatelliteConfigsParsesSingleSatellite)
{
    dbus::utility::ManagedObjectType objects;
    objects.emplace_back(
        sdbusplus::object_path("/xyz/openbmc_project/inventory/system/sat1"),
        dbus::utility::DBusInterfacesMap{
            {satelliteControllerIface,
             toProps(satelliteProps("sat1", "10.1.1.1", 443, "MTLS"))}});
    // unrelated object
    objects.emplace_back(
        sdbusplus::object_path("/xyz/openbmc_project/inventory/system/board"),
        dbus::utility::DBusInterfacesMap{
            {"xyz.openbmc_project.Inventory.Item", {}}});

    Access::SatelliteMap result;
    Access::findConfigs(objects, result);

    ASSERT_EQ(result.size(), 1U);
    ASSERT_TRUE(result.contains("sat1"));
    EXPECT_EQ(result.at("sat1").scheme(), "https");
    EXPECT_EQ(result.at("sat1").host(), "10.1.1.1");
    EXPECT_EQ(result.at("sat1").port(), "443");
}

TEST(AggregationSources, FindSatelliteConfigsRejectsMultipleSatellites)
{
    dbus::utility::ManagedObjectType objects;
    objects.emplace_back(
        sdbusplus::object_path("/xyz/openbmc_project/inventory/system/sat1"),
        dbus::utility::DBusInterfacesMap{
            {satelliteControllerIface,
             toProps(satelliteProps("sat1", "10.1.1.1", 443, "MTLS"))}});
    objects.emplace_back(
        sdbusplus::object_path("/xyz/openbmc_project/inventory/system/sat2"),
        dbus::utility::DBusInterfacesMap{
            {satelliteControllerIface,
             toProps(satelliteProps("sat2", "10.1.1.2", 443, "MTLS"))}});

    Access::SatelliteMap result;
    Access::findConfigs(objects, result);

    // Only one satellite is supported, so all data is dropped
    EXPECT_TRUE(result.empty());
}

TEST(AggregationSources, FindSatelliteConfigsWithNoSatellites)
{
    dbus::utility::ManagedObjectType objects;
    objects.emplace_back(
        sdbusplus::object_path("/xyz/openbmc_project/inventory/system/board"),
        dbus::utility::DBusInterfacesMap{
            {"xyz.openbmc_project.Inventory.Item", {}}});

    Access::SatelliteMap result;
    Access::findConfigs(objects, result);

    EXPECT_TRUE(result.empty());
}

} // namespace
} // namespace redfish
