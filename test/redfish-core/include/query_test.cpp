// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "app.hpp"
#include "async_resp.hpp"
#include "http_request.hpp"
#include "http_response.hpp"
#include "query.hpp"
#include "sessions.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>
#include <boost/beast/http/verb.hpp>

#include <memory>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

using boost::beast::http::field;
using boost::beast::http::status;

TEST(Query, MethodNotAllowedSkipsIfMatch)
{
    crow::App app;
    app.validate();
    auto req = std::make_shared<crow::Request>();
    req->method(boost::beast::http::verb::post);
    req->session = std::make_shared<persistent_data::UserSession>();
    req->addHeader(field::if_match, "\"stale\"");
    auto resp = std::make_shared<bmcweb::AsyncResp>();
    resp->res.result(status::method_not_allowed);
    EXPECT_TRUE(setUpRedfishRoute(app, *req, resp));
    EXPECT_EQ(resp->res.result(), status::method_not_allowed);

    auto other = std::make_shared<bmcweb::AsyncResp>();
    EXPECT_FALSE(setUpRedfishRoute(app, *req, other));
}

} // namespace
} // namespace redfish
