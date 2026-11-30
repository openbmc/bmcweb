// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "bmcweb_config.h"

#include "app.hpp"
#include "async_resp.hpp"
#include "error_messages.hpp"
#include "http_request.hpp"
#include "http_response.hpp"
#include "io_context_singleton.hpp"
#include "logging.hpp"
#include "redfish_aggregator.hpp"
#include "utils/query_param.hpp"

#include <boost/asio/post.hpp>
#include <boost/beast/http/field.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/url_view.hpp>

#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace redfish
{
inline void afterIfMatchRequest(
    crow::App& app, const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::shared_ptr<crow::Request>& req, const std::string& ifMatchHeader,
    const crow::Response& resIn)
{
    std::string currentEtag = resIn.getCurrentEtag();
    BMCWEB_LOG_DEBUG("User provided if-match etag {} current etag {}",
                     ifMatchHeader, currentEtag);
    if (currentEtag != ifMatchHeader)
    {
        messages::preconditionFailed(asyncResp->res);
        return;
    }
    // Restart the request without if-match
    req->clearHeader(boost::beast::http::field::if_match);
    BMCWEB_LOG_DEBUG("Restarting request");
    app.handle(req, asyncResp);
}

inline void startIfMatchRequest(
    crow::App& app, const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    const std::shared_ptr<crow::Request>& req, const std::string& ifMatch)
{
    boost::system::error_code ec;

    // Try to GET the same resource
    auto getReq = std::make_shared<crow::Request>(
        crow::Request::Body{boost::beast::http::verb::get,
                            req->url().encoded_path(), 11},
        ec);

    if (ec)
    {
        messages::internalError(asyncResp->res);
        return;
    }

    // New request has the same credentials as the old request
    getReq->session = req->session;

    // Construct a new response object to fill in, and check the hash of before
    // we modify the Resource.
    std::shared_ptr<bmcweb::AsyncResp> getReqAsyncResp =
        std::make_shared<bmcweb::AsyncResp>();

    getReqAsyncResp->res.setCompleteRequestHandler(std::bind_front(
        afterIfMatchRequest, std::ref(app), asyncResp, req, ifMatch));

    app.handle(getReq, getReqAsyncResp);
}

inline std::unordered_map<std::string, std::deque<std::function<void()>>>&
    getIfMatchQueues()
{
    static std::unordered_map<std::string, std::deque<std::function<void()>>>
        queues;
    return queues;
}

inline void afterQueuedIfMatchRequest(
    const std::string& key,
    const std::function<void(crow::Response&)>& completeRequestHandler,
    crow::Response& res)
{
    if (completeRequestHandler)
    {
        completeRequestHandler(res);
    }

    auto& queues = getIfMatchQueues();
    auto it = queues.find(key);
    if (it == queues.end())
    {
        return;
    }
    it->second.pop_front();
    if (it->second.empty())
    {
        queues.erase(it);
        return;
    }
    // Start the next request from the io_context rather than from within the
    // destructor of the response that just completed.
    boost::asio::post(getIoContext(), std::move(it->second.front()));
}

// Runs |start| after every earlier conditional request to |path| has
// completed.
// When |asyncResp| completes, the next request in the queue starts.
inline void queueIfMatchRequest(
    std::string_view path, const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    std::function<void()>&& start)
{
    std::string key(path);
    while (key.size() > 1 && key.back() == '/')
    {
        key.pop_back();
    }

    asyncResp->res.setCompleteRequestHandler(
        std::bind_front(afterQueuedIfMatchRequest, key,
                        asyncResp->res.releaseCompleteRequestHandler()));

    std::deque<std::function<void()>>& queue = getIfMatchQueues()[key];
    queue.emplace_back(std::move(start));
    if (queue.size() == 1)
    {
        std::function<void()> first = std::move(queue.front());
        first();
    }
    else
    {
        BMCWEB_LOG_DEBUG("Waiting for {} conditional request(s) to {}",
                         queue.size() - 1, key);
    }
}

inline bool handleIfMatch(crow::App& app, const crow::Request& req,
                          const std::shared_ptr<bmcweb::AsyncResp>& asyncResp)
{
    if (req.session == nullptr)
    {
        // If the user isn't authenticated, don't even attempt to parse match
        // parameters
        return true;
    }

    std::string ifMatch{
        req.getHeaderValue(boost::beast::http::field::if_match)};
    if (ifMatch.empty())
    {
        // No If-Match header.  Nothing to do
        return true;
    }
    if (ifMatch == "*")
    {
        // Representing any resource
        // https://developer.mozilla.org/en-US/docs/Web/HTTP/Headers/If-Match
        return true;
    }
    if (req.method() != boost::beast::http::verb::patch &&
        req.method() != boost::beast::http::verb::post &&
        req.method() != boost::beast::http::verb::delete_)
    {
        messages::preconditionFailed(asyncResp->res);
        return false;
    }

    // Ideally we would have a shared_ptr to the original Request which we could
    // modify to remove the If-Match and restart it. But instead we have to make
    // a full copy to restart it.
    queueIfMatchRequest(
        req.url().encoded_path(), asyncResp,
        std::bind_front(startIfMatchRequest, std::ref(app), asyncResp,
                        std::make_shared<crow::Request>(req.copy()),
                        std::move(ifMatch)));
    return false;
}

// Sets up the Redfish Route and delegates some of the query parameter
// processing. |queryCapabilities| stores which query parameters will be
// handled by redfish-core/lib codes, then default query parameter handler won't
// process these parameters.
[[nodiscard]] inline bool setUpRedfishRouteWithDelegation(
    crow::App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
    query_param::Query& delegated,
    const query_param::QueryCapabilities& queryCapabilities)
{
    BMCWEB_LOG_DEBUG("setup redfish route");

    // Section 7.4 of the redfish spec "Redfish Services shall process the
    // [OData-Version header] in the following table as defined by the HTTP 1.1
    // specification..."
    // Required to pass redfish-protocol-validator REQ_HEADERS_ODATA_VERSION
    std::string_view odataHeader = req.getHeaderValue("OData-Version");
    if (!odataHeader.empty() && odataHeader != "4.0")
    {
        messages::preconditionFailed(asyncResp->res);
        return false;
    }

    asyncResp->res.addHeader("OData-Version", "4.0");

    std::optional<query_param::Query> queryOpt =
        query_param::parseParameters(req.url().params(), asyncResp->res);
    if (!queryOpt)
    {
        return false;
    }

    if constexpr (!BMCWEB_INSECURE_DISABLE_AUTH)
    {
        // Handle unauthorized expand query parameters for service root example
        // /redfish/v1/?$expand=< >
        if (req.session == nullptr &&
            queryOpt->expandType != query_param::ExpandType::None)
        {
            messages::resourceAtUriUnauthorized(asyncResp->res, req.url(),
                                                "Invalid username or password");
            return false;
        }
    }

    if (!handleIfMatch(app, req, asyncResp))
    {
        return false;
    }

    bool needToCallHandlers = true;

    if constexpr (BMCWEB_REDFISH_AGGREGATION)
    {
        needToCallHandlers =
            RedfishAggregator::getInstance().beginAggregation(req, asyncResp) ==
            Result::LocalHandle;

        // If the request should be forwarded to a satellite BMC then we don't
        // want to write anything to the asyncResp since it will get overwritten
        // later.
    }

    // If this isn't a get, no need to do anything with parameters
    if (req.method() != boost::beast::http::verb::get)
    {
        return needToCallHandlers;
    }

    // make a copy of the request because older request goes out of scope
    // trying to access it after it goes out of scope will cause a crash
    // Create a copy of the request using shared_ptr

    // The lambda capture of newReq by value in the lambda is causing problems
    // because the lambda needs to be copy-constructible, but crow::Request
    // isn't copy-constructible. So we use a shared_ptr to the request to avoid
    // copying the request.
    // TODO: making a copy for every GET request is expensive,
    // Cleanup is required here.
    auto newReq = std::make_shared<crow::Request>(req.copy());

    delegated = query_param::delegate(queryCapabilities, *queryOpt);
    std::function<void(crow::Response&)> handler =
        asyncResp->res.releaseCompleteRequestHandler();

    asyncResp->res.setCompleteRequestHandler(
        [&app, handler(std::move(handler)), query{std::move(*queryOpt)},
         delegated{delegated},
         newReq{std::move(newReq)}](crow::Response& resIn) mutable {
            processAllParams(app, query, delegated, handler, resIn, *newReq);
        });

    return needToCallHandlers;
}

// Sets up the Redfish Route. All parameters are handled by the default handler.
[[nodiscard]] inline bool setUpRedfishRoute(
    crow::App& app, const crow::Request& req,
    const std::shared_ptr<bmcweb::AsyncResp>& asyncResp)
{
    // This route |delegated| is never used
    query_param::Query delegated;
    return setUpRedfishRouteWithDelegation(app, req, asyncResp, delegated,
                                           query_param::QueryCapabilities{});
}
} // namespace redfish
