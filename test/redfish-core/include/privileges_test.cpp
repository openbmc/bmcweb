// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "privileges.hpp"
#include "sessions.hpp"

#include <boost/beast/http/verb.hpp>

#include <array>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace redfish
{
namespace
{

using ::testing::IsEmpty;
using ::testing::UnorderedElementsAre;

TEST(PrivilegeTest, PrivilegeConstructor)
{
    Privileges privileges{"Login", "ConfigureManager"};

    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::BASE),
                UnorderedElementsAre("Login", "ConfigureManager"));
}

TEST(PrivilegeTest, PrivilegeCheckForNoPrivilegesRequired)
{
    Privileges userPrivileges{"Login"};

    OperationMap entityPrivileges{{boost::beast::http::verb::get, {{"Login"}}}};

    EXPECT_TRUE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForSingleCaseSuccess)
{
    auto userPrivileges = Privileges{"Login"};
    OperationMap entityPrivileges{{boost::beast::http::verb::get, {}}};

    EXPECT_TRUE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForSingleCaseFailure)
{
    auto userPrivileges = Privileges{"Login"};
    OperationMap entityPrivileges{
        {boost::beast::http::verb::get, {{"ConfigureManager"}}}};

    EXPECT_FALSE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForANDCaseSuccess)
{
    auto userPrivileges =
        Privileges{"Login", "ConfigureManager", "ConfigureSelf"};
    OperationMap entityPrivileges{
        {boost::beast::http::verb::get,
         {{"Login", "ConfigureManager", "ConfigureSelf"}}}};

    EXPECT_TRUE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForANDCaseFailure)
{
    auto userPrivileges = Privileges{"Login", "ConfigureManager"};
    OperationMap entityPrivileges{
        {boost::beast::http::verb::get,
         {{"Login", "ConfigureManager", "ConfigureSelf"}}}};

    EXPECT_FALSE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForORCaseSuccess)
{
    auto userPrivileges = Privileges{"ConfigureManager"};
    OperationMap entityPrivileges{
        {boost::beast::http::verb::get, {{"Login"}, {"ConfigureManager"}}}};

    EXPECT_TRUE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForORCaseFailure)
{
    auto userPrivileges = Privileges{"ConfigureComponents"};
    OperationMap entityPrivileges = OperationMap(
        {{boost::beast::http::verb::get, {{"Login"}, {"ConfigureManager"}}}});

    EXPECT_FALSE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, DefaultPrivilegeBitsetsAreEmpty)
{
    Privileges privileges;

    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::BASE),
                IsEmpty());

    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::OEM),
                IsEmpty());
}

TEST(PrivilegeTest, GetActivePrivilegeNames)
{
    Privileges privileges;

    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::BASE),
                IsEmpty());

    std::array<const char*, 5> expectedPrivileges{
        "Login", "ConfigureManager", "ConfigureUsers", "ConfigureComponents",
        "ConfigureSelf"};

    for (const auto& privilege : expectedPrivileges)
    {
        EXPECT_TRUE(privileges.setSinglePrivilege(privilege));
    }

    EXPECT_THAT(
        privileges.getActivePrivilegeNames(PrivilegeType::BASE),
        UnorderedElementsAre(expectedPrivileges[0], expectedPrivileges[1],
                             expectedPrivileges[2], expectedPrivileges[3],
                             expectedPrivileges[4]));
}

TEST(PrivilegeTest, PrivilegeHostConsoleConstructor)
{
    Privileges privileges{"OpenBMCHostConsole"};

    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::OEM),
                UnorderedElementsAre("OpenBMCHostConsole"));
}

TEST(PrivilegeTest, PrivilegeCheckForMethodNotPresent)
{
    auto userPrivileges = Privileges{"Login"};

    OperationMap entityPrivileges{{boost::beast::http::verb::get, {{"Login"}}}};

    EXPECT_FALSE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::post, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForMixedAndOrSuccess)
{
    auto userPrivileges = Privileges{"Login", "ConfigureManager"};

    OperationMap entityPrivileges{
        {boost::beast::http::verb::get,
         {{"Login", "ConfigureManager"}, {"ConfigureUsers"}}}};

    EXPECT_TRUE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, PrivilegeCheckForMixedAndOrFailure)
{
    auto userPrivileges = Privileges{"ConfigureComponents"};

    OperationMap entityPrivileges{
        {boost::beast::http::verb::get,
         {{"Login", "ConfigureManager"}, {"ConfigureUsers"}}}};

    EXPECT_FALSE(isMethodAllowedWithPrivileges(
        boost::beast::http::verb::get, entityPrivileges, userPrivileges));
}

TEST(PrivilegeTest, ConfigureSelfOnlySessionGetsNoAdministrativePrivileges)
{
    persistent_data::UserSession session;
    session.username = "admin";
    session.userRole = "priv-admin";
    session.isConfigureSelfOnly = true;

    Privileges privileges = getUserPrivileges(session);

    EXPECT_FALSE(privileges.isSupersetOf({"ConfigureUsers"}));
    EXPECT_FALSE(privileges.isSupersetOf({"ConfigureManager"}));
    EXPECT_FALSE(privileges.isSupersetOf({"ConfigureComponents"}));
    EXPECT_FALSE(privileges.isSupersetOf({"Login"}));
    EXPECT_TRUE(privileges.isSupersetOf({"ConfigureSelf"}));
}

TEST(PrivilegeTest, ConfigureSelfOnlySessionGetsNoHostConsolePrivilege)
{
    persistent_data::UserSession session;
    session.username = "admin";
    session.userRole = "priv-admin";
    session.userGroups = {"hostconsole"};
    session.isConfigureSelfOnly = true;

    Privileges privileges = getUserPrivileges(session);

    EXPECT_FALSE(privileges.isSupersetOf({"OpenBMCHostConsole"}));
    EXPECT_TRUE(privileges.isSupersetOf({"ConfigureSelf"}));
}

TEST(PrivilegeTest, ConfigureSelfOnlyDoesNotGrantPrivilegesWithoutARole)
{
    persistent_data::UserSession session;
    session.isConfigureSelfOnly = true;

    Privileges privileges = getUserPrivileges(session);

    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::BASE),
                IsEmpty());
    EXPECT_THAT(privileges.getActivePrivilegeNames(PrivilegeType::OEM),
                IsEmpty());
}

TEST(PrivilegeTest, AdministratorWithCurrentPasswordKeepsAllPrivileges)
{
    persistent_data::UserSession session;
    session.username = "admin";
    session.userRole = "priv-admin";
    session.userGroups = {"hostconsole"};
    session.isConfigureSelfOnly = false;

    Privileges privileges = getUserPrivileges(session);

    EXPECT_TRUE(privileges.isSupersetOf({"Login"}));
    EXPECT_TRUE(privileges.isSupersetOf({"ConfigureUsers"}));
    EXPECT_TRUE(privileges.isSupersetOf({"ConfigureManager"}));
    EXPECT_TRUE(privileges.isSupersetOf({"ConfigureComponents"}));
    EXPECT_TRUE(privileges.isSupersetOf({"ConfigureSelf"}));
    EXPECT_TRUE(privileges.isSupersetOf({"OpenBMCHostConsole"}));
}

} // namespace
} // namespace redfish
