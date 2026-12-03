// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "http_response.hpp"
#include "redfish_sessions.hpp"
#include "sessions.hpp"

#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

std::shared_ptr<persistent_data::UserSession> makeSession()
{
    auto session = std::make_shared<persistent_data::UserSession>();
    session->uniqueId = "abc123";
    session->username = "user1";
    session->clientIp = "10.0.0.1";
    return session;
}

TEST(FillSessionObject, KnownRoleIsReported)
{
    auto session = makeSession();
    session->userRole = "priv-admin";

    crow::Response res;
    fillSessionObject(res, *session);

    nlohmann::json expected = nlohmann::json::array({"Administrator"});
    EXPECT_EQ(res.jsonValue["Roles"], expected);
    EXPECT_EQ(res.jsonValue["UserName"], "user1");
}

TEST(FillSessionObject, EmptyRoleOmitsRoles)
{
    auto session = makeSession();

    crow::Response res;
    fillSessionObject(res, *session);

    EXPECT_FALSE(res.jsonValue.contains("Roles"));
    EXPECT_EQ(res.jsonValue["Id"], "abc123");
}

TEST(FillSessionObject, UnknownPrivilegeOmitsRoles)
{
    auto session = makeSession();
    session->userRole = "priv-unknown";

    crow::Response res;
    fillSessionObject(res, *session);

    EXPECT_FALSE(res.jsonValue.contains("Roles"));
}

TEST(AfterGetSessionUserInfo, PopulatesRoleFromDbus)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    auto session = makeSession();

    dbus::utility::DBusPropertiesMap userInfo;
    userInfo.emplace_back("UserPrivilege", std::string("priv-operator"));

    afterGetSessionUserInfo(asyncResp, session, {}, userInfo);

    EXPECT_EQ(session->userRole, "priv-operator");
    nlohmann::json expected = nlohmann::json::array({"Operator"});
    EXPECT_EQ(asyncResp->res.jsonValue["Roles"], expected);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(AfterGetSessionUserInfo, DbusErrorStillReturnsSession)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    auto session = makeSession();

    afterGetSessionUserInfo(asyncResp, session,
                            boost::system::errc::make_error_code(
                                boost::system::errc::host_unreachable),
                            {});

    EXPECT_TRUE(session->userRole.empty());
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Roles"));
    EXPECT_EQ(asyncResp->res.jsonValue["Id"], "abc123");
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

} // namespace
} // namespace redfish
