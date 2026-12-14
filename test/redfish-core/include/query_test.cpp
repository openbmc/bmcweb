// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "app.hpp"
#include "async_resp.hpp"
#include "http_request.hpp"
#include "http_response.hpp"
#include "query.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>

#include <memory>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

using boost::beast::http::field;
using boost::beast::http::status;

TEST(Query, ReplayConditions)
{
    struct Case
    {
        std::string_view match;
        std::string_view none;
        status probe;
        status resp;
        status want;
    };
    constexpr std::string_view tag = "\"current\"";
    constexpr std::string_view other = "\"other\"";
    constexpr status ok = status::ok;
    constexpr status stop = status::precondition_failed;
    constexpr status replay = status::not_found;
    constexpr status no405 = status::method_not_allowed;
    constexpr status fail = status::internal_server_error;
    for (const Case& c : {
             Case{"", tag, ok, ok, stop},
             Case{other, "", ok, ok, stop},
             Case{"", other, ok, ok, replay},
             Case{tag, other, ok, ok, replay},
             Case{"", "*", ok, ok, stop},
             Case{"", tag, no405, ok, replay},
             Case{"", "*", no405, ok, replay},
             Case{"", tag, fail, ok, fail},
         })
    {
        crow::App app;
        app.validate();
        auto req = std::make_shared<crow::Request>();
        req->addHeader(field::if_match, c.match);
        req->addHeader(field::if_none_match, c.none);
        crow::Response probe;
        probe.jsonValue = {{"Value", 1}};
        probe.setCurrentOverrideEtag(tag);
        probe.result(c.probe);
        auto resp = std::make_shared<bmcweb::AsyncResp>();
        resp->res.result(c.resp);
        resp->res.addHeader(field::allow, "PATCH");
        afterIfMatchRequest(app, resp, req, std::string(c.match), probe);

        EXPECT_EQ(resp->res.result(), c.want);
        if (c.want == replay)
        {
            EXPECT_EQ(req->fields().count(field::if_match), 0U);
            EXPECT_EQ(req->fields().count(field::if_none_match), 0U);
            EXPECT_EQ(resp->res.fields().count(field::allow), 0U);
        }
    }
}

TEST(Query, SingleODataVersion)
{
    crow::App app;
    auto req = std::make_shared<crow::Request>();
    ASSERT_TRUE(req->target("/redfish/v1/Test"));
    auto resp = std::make_shared<bmcweb::AsyncResp>();
    ASSERT_TRUE(setUpRedfishRoute(app, *req, resp));
    ASSERT_TRUE(setUpRedfishRoute(app, *req, resp));
    EXPECT_EQ(resp->res.fields().count("OData-Version"), 1U);
}

} // namespace
} // namespace redfish
