// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "dbus_utility.hpp"
#include "log_services.hpp"

#include <cstdint>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

TEST(GetOEMDiagnosticType, KnownTypesAreMapped)
{
    EXPECT_EQ(getOEMDiagnosticType("OnDemand"), OEMDiagnosticType::onDemand);
    EXPECT_EQ(getOEMDiagnosticType("Telemetry"), OEMDiagnosticType::telemetry);
}

TEST(GetOEMDiagnosticType, UnknownTypeReturnsInvalid)
{
    EXPECT_EQ(getOEMDiagnosticType("ondemand"), OEMDiagnosticType::invalid);
    EXPECT_EQ(getOEMDiagnosticType("TELEMETRY"), OEMDiagnosticType::invalid);
    EXPECT_EQ(getOEMDiagnosticType("PECICrashdump"),
              OEMDiagnosticType::invalid);
    EXPECT_EQ(getOEMDiagnosticType(""), OEMDiagnosticType::invalid);
}

TEST(ParseCrashdumpParameters, AllPropertiesAreCopied)
{
    dbus::utility::DBusPropertiesMap params = {
        {"Filename", std::string("crashdump.json")},
        {"Timestamp", std::string("2026-01-01T00:00:00Z")},
        {"Log", std::string("/var/lib/crashdump/crashdump.json")}};
    std::string filename;
    std::string timestamp;
    std::string logfile;

    parseCrashdumpParameters(params, filename, timestamp, logfile);

    EXPECT_EQ(filename, "crashdump.json");
    EXPECT_EQ(timestamp, "2026-01-01T00:00:00Z");
    EXPECT_EQ(logfile, "/var/lib/crashdump/crashdump.json");
}

TEST(ParseCrashdumpParameters, MissingPropertiesLeaveOutputsUnchanged)
{
    dbus::utility::DBusPropertiesMap params = {
        {"Filename", std::string("crashdump.json")}};
    std::string filename;
    std::string timestamp = "unset";
    std::string logfile = "unset";

    parseCrashdumpParameters(params, filename, timestamp, logfile);

    EXPECT_EQ(filename, "crashdump.json");
    EXPECT_EQ(timestamp, "unset");
    EXPECT_EQ(logfile, "unset");
}

TEST(ParseCrashdumpParameters, WrongPropertyTypeLeavesOutputsUnchanged)
{
    dbus::utility::DBusPropertiesMap params = {
        {"Filename", std::string("crashdump.json")},
        {"Timestamp", uint64_t{1767225600}},
        {"Log", std::string("/var/lib/crashdump/crashdump.json")}};
    std::string filename = "unset";
    std::string timestamp = "unset";
    std::string logfile = "unset";

    parseCrashdumpParameters(params, filename, timestamp, logfile);

    EXPECT_EQ(filename, "unset");
    EXPECT_EQ(timestamp, "unset");
    EXPECT_EQ(logfile, "unset");
}

TEST(ParseCrashdumpParameters, EmptyMapLeavesOutputsUnchanged)
{
    std::string filename = "unset";
    std::string timestamp = "unset";
    std::string logfile = "unset";

    parseCrashdumpParameters({}, filename, timestamp, logfile);

    EXPECT_EQ(filename, "unset");
    EXPECT_EQ(timestamp, "unset");
    EXPECT_EQ(logfile, "unset");
}

} // namespace
} // namespace redfish
