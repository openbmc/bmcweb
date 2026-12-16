#include "event_service_manager.hpp"
#include "event_service_store.hpp"
#include "http_client.hpp"
#include "persistent_data.hpp"
#include "ssl_key_handler.hpp"
#include "subscription.hpp"

#include <boost/asio/buffer.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/address.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/write.hpp>
#include <boost/beast/http/fields.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/error_code.hpp>
#include <boost/url/parse.hpp>
#include <boost/url/url.hpp>
#include <nlohmann/json.hpp>

#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace
{
void testStateDir()
{
    struct StateDir
    {
        std::string path =
            (std::filesystem::temp_directory_path() / "bmcweb-push-test-XXXXXX")
                .string();
        StateDir()
        {
            if (mkdtemp(path.data()) == nullptr ||
                setenv("STATE_DIRECTORY", path.c_str(), 1) != 0)
            {
                std::abort();
            }
        }
        ~StateDir()
        {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    };
    static StateDir state;
}

boost::urls::url parseUrl(const std::string& text)
{
    boost::system::result<boost::urls::url> parsed =
        boost::urls::parse_absolute_uri(text);
    EXPECT_TRUE(parsed);
    return parsed.value();
}

class LocalHttpServer : public std::enable_shared_from_this<LocalHttpServer>
{
  public:
    LocalHttpServer(boost::asio::io_context& iocIn, bool respondIn) :
        acceptor(iocIn, boost::asio::ip::tcp::endpoint(
                            boost::asio::ip::make_address("127.0.0.1"), 0)),
        respond(respondIn)
    {}

    void start()
    {
        if (started)
        {
            return;
        }
        started = true;
        startAccept();
    }

    uint16_t port() const
    {
        return acceptor.local_endpoint().port();
    }

    std::string url() const
    {
        return "http://127.0.0.1:" + std::to_string(port()) + "/";
    }

    size_t accepted() const
    {
        return sockets.size();
    }

    void enableResponses()
    {
        respond = true;
    }

    void close()
    {
        boost::system::error_code ec;
        acceptor.close(ec);
        for (auto& socket : sockets)
        {
            if (socket)
            {
                socket->close(ec);
            }
        }
        sockets.clear();
    }

  private:
    void startAccept()
    {
        auto socket = std::make_shared<boost::asio::ip::tcp::socket>(
            acceptor.get_executor());
        auto self = shared_from_this();
        acceptor.async_accept(*socket, [self,
                                        socket](const boost::system::error_code&
                                                    ec) {
            if (ec)
            {
                return;
            }
            self->sockets.push_back(socket);
            if (self->respond)
            {
                auto buf = std::make_shared<std::array<char, 4096>>();
                socket->async_read_some(
                    boost::asio::buffer(*buf),
                    [socket, buf](const boost::system::error_code& readEc,
                                  size_t /*bytes*/) {
                        (void)buf;
                        if (readEc)
                        {
                            return;
                        }
                        auto response = std::make_shared<std::string>(
                            "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                        boost::asio::async_write(
                            *socket, boost::asio::buffer(*response),
                            [socket, response](const boost::system::error_code&,
                                               size_t /*written*/) {
                                (void)socket;
                                (void)response;
                            });
                    });
            }
            self->startAccept();
        });
    }

    boost::asio::ip::tcp::acceptor acceptor;
    bool respond = false;
    bool started = false;
    std::vector<std::shared_ptr<boost::asio::ip::tcp::socket>> sockets;
};

std::shared_ptr<redfish::Subscription> makePushSubscription(
    boost::asio::io_context& ioc, const std::string& url,
    std::shared_ptr<crow::RequestByteQuota> quota)
{
    auto userSub = std::make_shared<persistent_data::UserSubscription>();
    userSub->id = "test-sub";
    userSub->protocol = "Redfish";
    userSub->retryPolicy = "TerminateAfterRetries";
    userSub->eventFormatType = "Event";
    userSub->subscriptionType = "RedfishEvent";

    boost::urls::url parsed = parseUrl(url);
    auto sub = std::make_shared<redfish::Subscription>(userSub, parsed, ioc);
    sub->setRequestByteLimits(crow::defaultMaxRequestBytesPerPool, quota);
    sub->updateRetryConfig(0, 0);
    sub->setAttemptTimeout(std::chrono::milliseconds(50));
    return sub;
}
} // namespace

TEST(HttpClient, PerPoolByteCapRejectsRequest)
{
    boost::asio::io_context ioc;
    auto quota = std::make_shared<crow::RequestByteQuota>(64 * 1024);
    auto policy = std::make_shared<crow::ConnectionPolicy>();
    policy->maxRequestQueueBytes = 1024;
    policy->requestByteQuota = quota;
    crow::HttpClient client(ioc, policy);

    boost::urls::url dest = parseUrl("http://127.0.0.1:1/");
    std::vector<unsigned> statuses;
    auto callback = [&statuses](const crow::Response& res) {
        statuses.push_back(res.resultInt());
    };
    boost::beast::http::fields headers;

    client.sendDataWithCallback(std::string(400, 'A'), dest,
                                ensuressl::VerifyCertificate::NoVerify, headers,
                                boost::beast::http::verb::post, callback);
    client.sendDataWithCallback(std::string(400, 'B'), dest,
                                ensuressl::VerifyCertificate::NoVerify, headers,
                                boost::beast::http::verb::post, callback);
    const size_t usedBeforeReject = quota->getUsed();
    client.sendDataWithCallback(std::string(400, 'C'), dest,
                                ensuressl::VerifyCertificate::NoVerify, headers,
                                boost::beast::http::verb::post, callback);

    ASSERT_EQ(statuses.size(), 1U);
    EXPECT_EQ(statuses[0], 429U);
    EXPECT_GT(usedBeforeReject, 800U);
    EXPECT_EQ(quota->getUsed(), usedBeforeReject);

    client.shutdown();
    EXPECT_EQ(quota->getUsed(), 0U);
    ioc.run_for(std::chrono::milliseconds(1));
}

TEST(HttpClient, SharedQuotaSpansConnectionPools)
{
    boost::asio::io_context ioc;
    auto quota = std::make_shared<crow::RequestByteQuota>(2000);
    auto policy = std::make_shared<crow::ConnectionPolicy>();
    policy->maxRequestQueueBytes = 0;
    policy->requestByteQuota = quota;
    crow::HttpClient client(ioc, policy);

    boost::urls::url dest1 = parseUrl("http://127.0.0.1:1/");
    boost::urls::url dest2 = parseUrl("http://127.0.0.1:2/");
    std::vector<unsigned> statuses;
    auto callback = [&statuses](const crow::Response& res) {
        statuses.push_back(res.resultInt());
    };
    boost::beast::http::fields headers;

    client.sendDataWithCallback(std::string(1200, 'A'), dest1,
                                ensuressl::VerifyCertificate::NoVerify, headers,
                                boost::beast::http::verb::post, callback);
    const size_t usedBeforeReject = quota->getUsed();
    client.sendDataWithCallback(std::string(900, 'B'), dest2,
                                ensuressl::VerifyCertificate::NoVerify, headers,
                                boost::beast::http::verb::post, callback);
    ASSERT_EQ(statuses.size(), 1U);
    EXPECT_EQ(statuses[0], 429U);
    EXPECT_EQ(quota->getUsed(), usedBeforeReject);

    client.sendDataWithCallback(std::string(600, 'C'), dest2,
                                ensuressl::VerifyCertificate::NoVerify, headers,
                                boost::beast::http::verb::post, callback);
    EXPECT_EQ(statuses.size(), 1U);
    EXPECT_GT(quota->getUsed(), usedBeforeReject);
    EXPECT_LE(quota->getUsed(), 2000U);

    client.shutdown();
    EXPECT_EQ(quota->getUsed(), 0U);
    ioc.run_for(std::chrono::milliseconds(1));
}

TEST(Subscription, MultipleStalledDestinationsShareQuotaAndExpire)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto server = std::make_shared<LocalHttpServer>(ioc, false);
    server->start();

    auto quota = std::make_shared<crow::RequestByteQuota>(64 * 1024);
    std::vector<std::shared_ptr<redfish::Subscription>> subs;
    int deleted = 0;
    for (int i = 0; i < 3; ++i)
    {
        auto sub = makePushSubscription(
            ioc, "http://127.0.0.1:" + std::to_string(server->port()) + "/",
            quota);
        sub->setRequestByteLimits(32 * 1024, quota);
        sub->setAttemptTimeout(std::chrono::milliseconds(50));
        sub->deleter = [&deleted]() { ++deleted; };
        subs.push_back(sub);
    }

    for (int round = 0; round < 3; ++round)
    {
        for (const auto& sub : subs)
        {
            EXPECT_TRUE(sub->sendEventToSubscriber(
                static_cast<uint64_t>(round + 1), std::string(16 * 1024, 'A')));
            EXPECT_LE(quota->getUsed(), 64U * 1024U);
        }
    }
    EXPECT_GT(quota->getUsed(), 0U);

    ioc.run_for(std::chrono::milliseconds(300));

    EXPECT_EQ(deleted, 3);
    EXPECT_EQ(quota->getUsed(), 0U);
    server->close();
    ioc.restart();
    ioc.run_for(std::chrono::milliseconds(1));
}

TEST(Subscription, AttemptTimeoutDropsStalledDestination)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto server = std::make_shared<LocalHttpServer>(ioc, false);
    server->start();

    auto quota = std::make_shared<crow::RequestByteQuota>(64 * 1024);
    auto sub = makePushSubscription(
        ioc, "http://127.0.0.1:" + std::to_string(server->port()) + "/", quota);
    bool deleted = false;
    sub->deleter = [&deleted]() { deleted = true; };
    sub->setAttemptTimeout(std::chrono::milliseconds(50));

    std::string msg(128, 'A');
    EXPECT_TRUE(sub->sendEventToSubscriber(1, std::move(msg)));
    EXPECT_GT(quota->getUsed(), 128U);

    ioc.run_for(std::chrono::milliseconds(300));

    EXPECT_TRUE(deleted);
    EXPECT_EQ(quota->getUsed(), 0U);
    server->close();
    ioc.restart();
    ioc.run_for(std::chrono::milliseconds(1));
}

TEST(Subscription, SuccessfulDeliveryMarksSubscriptionAndCancelsTimeout)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto server = std::make_shared<LocalHttpServer>(ioc, true);
    server->start();

    auto quota = std::make_shared<crow::RequestByteQuota>(64 * 1024);
    auto sub = makePushSubscription(
        ioc, "http://127.0.0.1:" + std::to_string(server->port()) + "/", quota);
    bool deleted = false;
    sub->deleter = [&deleted]() { deleted = true; };
    sub->setAttemptTimeout(std::chrono::milliseconds(100));

    std::string msg(128, 'A');
    EXPECT_TRUE(sub->sendEventToSubscriber(1, std::move(msg)));
    ioc.run_for(std::chrono::milliseconds(300));

    EXPECT_FALSE(deleted);
    EXPECT_TRUE(sub->userSub->everDelivered);
    EXPECT_EQ(quota->getUsed(), 0U);
    server->close();
    ioc.restart();
    ioc.run_for(std::chrono::milliseconds(1));
}

TEST(UserSubscription, EverDeliveredPersistsAndLegacyDefaultsSafe)
{
    nlohmann::json::object_t obj;
    obj["Id"] = "legacy";
    obj["Destination"] = "http://127.0.0.1:1/";
    obj["Protocol"] = "Redfish";
    obj["DeliveryRetryPolicy"] = "TerminateAfterRetries";
    obj["EventFormatType"] = "Event";
    obj["SubscriptionType"] = "RedfishEvent";

    std::optional<persistent_data::UserSubscription> legacy =
        persistent_data::UserSubscription::fromJson(obj);
    ASSERT_TRUE(legacy.has_value());
    EXPECT_TRUE(legacy->everDelivered);

    obj["EverDelivered"] = false;
    std::optional<persistent_data::UserSubscription> fresh =
        persistent_data::UserSubscription::fromJson(obj);
    ASSERT_TRUE(fresh.has_value());
    EXPECT_FALSE(fresh->everDelivered);
    EXPECT_FALSE(fresh->deliveryAttempted);
    obj["DeliveryAttempted"] = "invalid";
    EXPECT_FALSE(persistent_data::UserSubscription::fromJson(obj));
}

TEST(HttpClient, ShutdownKeepsWriteBuffersChargedUntilCompletion)
{
    boost::asio::io_context ioc;
    boost::asio::ip::tcp::acceptor listener(
        ioc, {boost::asio::ip::make_address("127.0.0.1"), 0});
    auto dest = parseUrl(
        "http://127.0.0.1:" + std::to_string(listener.local_endpoint().port()) +
        "/");
    auto quota = std::make_shared<crow::RequestByteQuota>(8192);
    auto policy = std::make_shared<crow::ConnectionPolicy>();
    policy->requestByteQuota = quota;
    crow::HttpClient client(ioc, policy);
    bool completed = false;
    auto send = [&]() {
        return client.sendDataWithCallback(
            std::string(512, 'x'), dest, ensuressl::VerifyCertificate::NoVerify,
            {}, boost::beast::http::verb::post,
            [&completed](const crow::Response&) { completed = true; });
    };
    ASSERT_TRUE(send());
    const size_t first = quota->getUsed();
    ASSERT_GT(first, 0U);
    ASSERT_TRUE(send());
    ASSERT_GT(quota->getUsed(), first);
    // Drive the connect operation until the peer sees data. A composed
    // connect can take more than one handler. Do not dispatch the write
    // completion before shutting down.
    boost::asio::ip::tcp::socket peer(ioc);
    listener.async_accept(peer, [](const boost::system::error_code& ec) {
        EXPECT_FALSE(ec);
    });
    while (!peer.is_open() || peer.available() == 0)
    {
        ASSERT_EQ(ioc.run_one_for(std::chrono::milliseconds(500)), 1U);
    }
    client.shutdown();
    client.shutdown();
    EXPECT_EQ(quota->getUsed(), first);
    ioc.run();
    EXPECT_EQ(quota->getUsed(), 0U);
    EXPECT_FALSE(completed);
}

TEST(Subscription, RejectionDoesNotMarkAnAttempt)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto quota = std::make_shared<crow::RequestByteQuota>(512);
    auto sub = makePushSubscription(ioc, "http://127.0.0.1:1/", quota);
    sub->userSub->httpHeaders.set("X-Test", std::string(512, 'x'));
    bool deleted = false;
    sub->deleter = [&deleted]() { deleted = true; };
    EXPECT_TRUE(sub->sendEventToSubscriber(1, "{}"));
    ioc.run();
    EXPECT_FALSE(sub->userSub->deliveryAttempted);
    EXPECT_FALSE(sub->userSub->everDelivered);
    EXPECT_FALSE(deleted);
    EXPECT_EQ(quota->getUsed(), 0U);
}

TEST(Subscription, BackoffDoesNotConsumeAttemptTimeout)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto server = std::make_shared<LocalHttpServer>(ioc, false);
    server->start();
    auto quota = std::make_shared<crow::RequestByteQuota>(8192);
    auto sub = makePushSubscription(ioc, server->url(), quota);
    sub->updateRetryConfig(1, 1);
    int deleted = 0;
    sub->deleter = [&deleted]() { ++deleted; };
    EXPECT_TRUE(sub->sendEventToSubscriber(1, "{}"));
    ioc.run_for(std::chrono::milliseconds(200));
    EXPECT_TRUE(sub->userSub->deliveryAttempted);
    EXPECT_EQ(deleted, 0);
    EXPECT_GT(quota->getUsed(), 0U);
    EXPECT_EQ(server->accepted(), 1U);
    ioc.run_for(std::chrono::milliseconds(1250));
    EXPECT_EQ(server->accepted(), 2U);
    EXPECT_EQ(deleted, 1);
    EXPECT_EQ(quota->getUsed(), 0U);
    server->close();
    ioc.run();
}

TEST(Subscription, RetryForeverRecoversAfterAnExpiredAttempt)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto server = std::make_shared<LocalHttpServer>(ioc, false);
    server->start();
    auto quota = std::make_shared<crow::RequestByteQuota>(8192);
    auto sub = makePushSubscription(ioc, server->url(), quota);
    sub->setRetryPolicy("RetryForever");
    sub->updateRetryConfig(0, 1);
    bool deleted = false;
    sub->deleter = [&deleted]() { deleted = true; };
    EXPECT_TRUE(sub->sendEventToSubscriber(1, "{}"));
    ioc.run_for(std::chrono::milliseconds(200));
    EXPECT_EQ(server->accepted(), 1U);
    EXPECT_FALSE(sub->userSub->everDelivered);
    EXPECT_GT(quota->getUsed(), 0U);
    server->enableResponses();
    ioc.run_for(std::chrono::milliseconds(1200));
    EXPECT_EQ(server->accepted(), 2U);
    EXPECT_TRUE(sub->userSub->everDelivered);
    EXPECT_FALSE(deleted);
    EXPECT_EQ(quota->getUsed(), 0U);
    server->close();
    ioc.run();
}

TEST(Subscription, SuspendRetriesDropsQueueAndPreservesSubscription)
{
    testStateDir();
    boost::asio::io_context ioc;
    auto server = std::make_shared<LocalHttpServer>(ioc, false);
    server->start();
    auto quota = std::make_shared<crow::RequestByteQuota>(8192);
    auto sub = makePushSubscription(ioc, server->url(), quota);
    sub->setRetryPolicy("SuspendRetries");
    bool deleted = false;
    sub->deleter = [&deleted]() { deleted = true; };
    EXPECT_TRUE(sub->sendEventToSubscriber(1, "{}"));
    EXPECT_TRUE(sub->sendEventToSubscriber(2, "{}"));
    ioc.run_for(std::chrono::milliseconds(200));
    EXPECT_TRUE(sub->userSub->deliverySuspended);
    EXPECT_EQ(quota->getUsed(), 0U);
    EXPECT_TRUE(sub->sendEventToSubscriber(3, "{}"));
    EXPECT_EQ(quota->getUsed(), 0U);
    EXPECT_EQ(server->accepted(), 1U);
    server->enableResponses();
    sub->setRetryPolicy("TerminateAfterRetries");
    EXPECT_TRUE(sub->sendEventToSubscriber(4, "{}"));
    ioc.run_for(std::chrono::milliseconds(200));
    EXPECT_FALSE(deleted);
    EXPECT_FALSE(sub->userSub->deliverySuspended);
    EXPECT_TRUE(sub->userSub->everDelivered);
    EXPECT_EQ(quota->getUsed(), 0U);
    server->close();
    ioc.run();
}

TEST(EventServiceManager, RestoreDistinguishesQuietAndUnconfirmedDestinations)
{
    testStateDir();
    auto& config = persistent_data::getConfig();
    auto& entries = persistent_data::EventServiceStore::getInstance()
                        .subscriptionsConfigMap;
    auto& manager = redfish::EventServiceManager::getInstance();
    auto add = [&entries](const std::string& id, const std::string& policy,
                          bool attempted, bool delivered, bool suspended) {
        auto entry = std::make_shared<persistent_data::UserSubscription>();
        entry->id = id;
        entry->destinationUrl = parseUrl("http://127.0.0.1:1/");
        entry->protocol = "Redfish";
        entry->retryPolicy = policy;
        entry->eventFormatType = "Other";
        entry->subscriptionType = "RedfishEvent";
        entry->deliveryAttempted = attempted;
        entry->everDelivered = delivered;
        entry->deliverySuspended = suspended;
        entries.emplace(id, entry);
    };
    add("quiet", "TerminateAfterRetries", false, false, false);
    add("pending", "TerminateAfterRetries", true, false, false);
    add("delivered", "TerminateAfterRetries", true, true, false);
    add("suspended", "SuspendRetries", true, false, true);
    add("retry", "RetryForever", true, false, false);
    config.writeData();
    entries.clear();
    config.readData();
    ASSERT_EQ(entries.size(), 5U);
    manager.initConfig();

    EXPECT_FALSE(manager.isSubscriptionExist("pending"));
    EXPECT_FALSE(entries.contains("pending"));
    EXPECT_TRUE(manager.isSubscriptionExist("quiet"));
    EXPECT_TRUE(manager.isSubscriptionExist("delivered"));
    EXPECT_TRUE(manager.isSubscriptionExist("suspended"));
    EXPECT_TRUE(manager.isSubscriptionExist("retry"));
    // Verify that pruning also reached disk, not just the live map.
    entries.clear();
    config.readData();
    ASSERT_EQ(entries.size(), 4U);
    EXPECT_FALSE(entries.contains("pending"));
    EXPECT_FALSE(entries.at("quiet")->deliveryAttempted);
    EXPECT_TRUE(entries.at("delivered")->everDelivered);
    EXPECT_TRUE(entries.at("suspended")->deliverySuspended);
    EXPECT_TRUE(entries.at("retry")->deliveryAttempted);
    for (const auto& id : manager.getAllIDs())
    {
        manager.deleteSubscription(id);
    }
}
