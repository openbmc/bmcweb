// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "utils/bios_utils.hpp"

#include <boost/asio/error.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace redfish::bios_utils
{
namespace
{

constexpr const char* typePrefix =
    "xyz.openbmc_project.BIOSConfig.Manager.AttributeType.";

void add(nlohmann::json& attributes, const std::string& name,
         const std::string& type, const dbus::utility::DbusVariantType& value)
{
    addAttribute(attributes, name, std::string(typePrefix) + type, value);
}

TEST(BiosUtilsAddAttribute, KnownTypesKeepValue)
{
    nlohmann::json attributes = nlohmann::json::object();
    add(attributes, "Str", "String", std::string("abc"));
    add(attributes, "Enum", "Enumeration", std::string("Enabled"));
    add(attributes, "Int", "Integer", int64_t{42});
    add(attributes, "On", "Boolean", int64_t{1});
    add(attributes, "Off", "Boolean", int64_t{0});
    EXPECT_EQ(attributes["Str"], "abc");
    EXPECT_EQ(attributes["Enum"], "Enabled");
    EXPECT_EQ(attributes["Int"], 42);
    EXPECT_EQ(attributes["On"], true);
    EXPECT_EQ(attributes["Off"], false);
}

TEST(BiosUtilsAddAttribute, PasswordIsNull)
{
    nlohmann::json attributes = nlohmann::json::object();
    add(attributes, "Pwd", "Password", std::string("secret"));
    ASSERT_TRUE(attributes.contains("Pwd"));
    EXPECT_TRUE(attributes["Pwd"].is_null());
}

TEST(BiosUtilsAddAttribute, WrongValueTypeGivesDefault)
{
    nlohmann::json attributes = nlohmann::json::object();
    add(attributes, "Str", "String", int64_t{5});
    add(attributes, "Int", "Integer", std::string("5"));
    EXPECT_EQ(attributes["Str"], "");
    EXPECT_EQ(attributes["Int"], 0);
}

TEST(BiosUtilsAddAttribute, UnknownTypeIsSkipped)
{
    nlohmann::json attributes = nlohmann::json::object();
    add(attributes, "X", "Unknown", std::string("abc"));
    addAttribute(attributes, "Y", int64_t{1}, std::string("abc"));
    EXPECT_TRUE(attributes.empty());
}

TEST(BiosUtilsAfterGetBIOSManagerObject, ErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;
    afterGetBIOSManagerObject(asyncResp,
                              [&called](const std::string&) { called = true; },
                              boost::asio::error::invalid_argument, {});
    EXPECT_FALSE(called);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(BiosUtilsAfterGetBIOSManagerObject, EmptyObjectSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;
    afterGetBIOSManagerObject(asyncResp,
                              [&called](const std::string&) { called = true; },
                              boost::system::error_code{}, {});
    EXPECT_FALSE(called);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
}

TEST(BiosUtilsAfterGetBIOSManagerObject, SingleServicePassedToCallback)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    bool called = false;
    dbus::utility::MapperGetObject object = {
        {"xyz.openbmc_project.BIOSConfigManager",
         {"xyz.openbmc_project.BIOSConfig.Manager"}}};
    afterGetBIOSManagerObject(
        asyncResp,
        [&called](const std::string& service) {
            called = true;
            EXPECT_EQ(service, "xyz.openbmc_project.BIOSConfigManager");
        },
        boost::system::error_code{}, object);
    EXPECT_TRUE(called);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

} // namespace
} // namespace redfish::bios_utils
