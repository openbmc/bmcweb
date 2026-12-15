// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "app.hpp"
#include "async_resp.hpp"
#include "http_request.hpp"
#include "http_response.hpp"
#include "redfish_v1.hpp"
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

TEST(Query, MethodNotAllowedSkipsIfMatch)
{
    crow::App app;
    app.validate();
    auto req = std::make_shared<crow::Request>();
    req->method(boost::beast::http::verb::post);
    req->session = std::make_shared<persistent_data::UserSession>();
    req->addHeader(boost::beast::http::field::if_match, "\"stale\"");
    auto resp = std::make_shared<bmcweb::AsyncResp>();

    redfish405(app, *req, resp, "/redfish/v1/Test");
    EXPECT_EQ(resp->res.result(),
              boost::beast::http::status::method_not_allowed);
}

} // namespace
} // namespace redfish
