// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "http_response.hpp"
#include "io_context_singleton.hpp"
#include "query.hpp"

#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

TEST(QueueIfMatchRequest, SerializesRequestsToTheSameUri)
{
    constexpr size_t numRequests = 4;
    std::vector<std::shared_ptr<bmcweb::AsyncResp>> asyncResps;
    std::vector<bool> started(numRequests, false);
    std::vector<bool> completed(numRequests, false);

    for (size_t i = 0; i < numRequests; i++)
    {
        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        asyncResp->res.setCompleteRequestHandler(
            [&completed, i](crow::Response&) { completed[i] = true; });
        // A trailing slash does not change which queue a request joins
        std::string_view path =
            (i % 2) == 0U ? "/redfish/v1/Foo/bar" : "/redfish/v1/Foo/bar/";
        queueIfMatchRequest(path, asyncResp, [&started, i]() {
            started[i] = true;
        });
        asyncResps.emplace_back(std::move(asyncResp));
    }

    for (size_t i = 0; i < numRequests; i++)
    {
        getIoContext().restart();
        getIoContext().poll();
        for (size_t j = 0; j < numRequests; j++)
        {
            EXPECT_EQ(started[j], j <= i);
            EXPECT_EQ(completed[j], j < i);
        }
        // Completing the request in progress starts the next one
        asyncResps[i].reset();
        EXPECT_TRUE(completed[i]);
    }
    getIoContext().restart();
    getIoContext().poll();
    EXPECT_TRUE(getIfMatchQueues().empty());
}

TEST(QueueIfMatchRequest, DifferentUrisRunConcurrently)
{
    bool fooStarted = false;
    bool bazStarted = false;
    auto fooResp = std::make_shared<bmcweb::AsyncResp>();
    auto bazResp = std::make_shared<bmcweb::AsyncResp>();

    queueIfMatchRequest("/redfish/v1/Foo", fooResp, [&fooStarted]() {
        fooStarted = true;
    });
    queueIfMatchRequest("/redfish/v1/Baz", bazResp, [&bazStarted]() {
        bazStarted = true;
    });
    EXPECT_TRUE(fooStarted);
    EXPECT_TRUE(bazStarted);

    fooResp.reset();
    bazResp.reset();
    EXPECT_TRUE(getIfMatchQueues().empty());
}

} // namespace
} // namespace redfish
