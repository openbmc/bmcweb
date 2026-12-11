// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "error_messages_test_utils.hpp"
#include "http_response.hpp"
#include "roles.hpp"

#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

TEST(GetRoleFromPrivileges, KnownPrivilegesAreMapped)
{
    EXPECT_EQ(getRoleFromPrivileges("priv-admin"), "Administrator");
    EXPECT_EQ(getRoleFromPrivileges("priv-operator"), "Operator");
    EXPECT_EQ(getRoleFromPrivileges("priv-user"), "ReadOnly");
}

TEST(GetRoleFromPrivileges, UnknownPrivilegeReturnsEmpty)
{
    EXPECT_EQ(getRoleFromPrivileges("priv-noaccess"), "");
    EXPECT_EQ(getRoleFromPrivileges("Administrator"), "");
    EXPECT_EQ(getRoleFromPrivileges("PRIV-ADMIN"), "");
    EXPECT_EQ(getRoleFromPrivileges(""), "");
}

TEST(GetAssignedPrivFromRole, AdministratorHasAllPrivileges)
{
    std::optional<nlohmann::json::array_t> privs =
        getAssignedPrivFromRole("Administrator");

    ASSERT_TRUE(privs);
    EXPECT_EQ(nlohmann::json(*privs),
              R"(["Login", "ConfigureManager", "ConfigureUsers",
                  "ConfigureSelf", "ConfigureComponents"])"_json);
}

TEST(GetAssignedPrivFromRole, OperatorHasComponentPrivileges)
{
    std::optional<nlohmann::json::array_t> privs =
        getAssignedPrivFromRole("Operator");

    ASSERT_TRUE(privs);
    EXPECT_EQ(nlohmann::json(*privs),
              R"(["Login", "ConfigureSelf", "ConfigureComponents"])"_json);
}

TEST(GetAssignedPrivFromRole, ReadOnlyHasLoginAndConfigureSelf)
{
    std::optional<nlohmann::json::array_t> privs =
        getAssignedPrivFromRole("ReadOnly");

    ASSERT_TRUE(privs);
    EXPECT_EQ(nlohmann::json(*privs), R"(["Login", "ConfigureSelf"])"_json);
}

TEST(GetAssignedPrivFromRole, UnknownRoleReturnsNullopt)
{
    EXPECT_EQ(getAssignedPrivFromRole("NoAccess"), std::nullopt);
    EXPECT_EQ(getAssignedPrivFromRole("administrator"), std::nullopt);
    EXPECT_EQ(getAssignedPrivFromRole("priv-admin"), std::nullopt);
    EXPECT_EQ(getAssignedPrivFromRole(""), std::nullopt);
}

TEST(AfterGetAllPrivileges, ErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::timed_out);

    afterGetAllPrivileges(asyncResp, ec, {"priv-admin"});

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

TEST(AfterGetAllPrivileges, KnownPrivilegesAreListedAndUnknownSkipped)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    std::vector<std::string> privList = {"priv-admin", "priv-noaccess",
                                         "priv-operator", "priv-user"};

    afterGetAllPrivileges(asyncResp, ec, privList);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(asyncResp->res.jsonValue, R"({
        "Members": [
            {"@odata.id": "/redfish/v1/AccountService/Roles/Administrator"},
            {"@odata.id": "/redfish/v1/AccountService/Roles/Operator"},
            {"@odata.id": "/redfish/v1/AccountService/Roles/ReadOnly"}
        ],
        "Members@odata.count": 3
    })"_json);
}

TEST(AfterGetAllPrivileges, EmptyListSetsEmptyMembers)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;

    afterGetAllPrivileges(asyncResp, ec, {});

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(asyncResp->res.jsonValue,
              R"({"Members": [], "Members@odata.count": 0})"_json);
}

} // namespace
} // namespace redfish
