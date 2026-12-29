// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "bmcweb_config.h"

#include "app.hpp"
#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "http_request.hpp"
#include "http_response.hpp"
#include "utils/dbus_event_log_entry.hpp"
#include "utils/eventlog_utils.hpp"
#include "utils/query_param.hpp"
#include "utils/time_utils.hpp"

#include <asm-generic/errno.h>

#include <boost/beast/http/status.hpp>
#include <boost/beast/http/verb.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace redfish::eventlog_utils
{
namespace
{

using dbus::utility::DBusInterfacesMap;
using dbus::utility::DBusPropertiesMap;
using dbus::utility::DbusVariantType;
using dbus::utility::ManagedObjectType;

struct EntrySpec
{
    uint32_t id = 1;
    std::string message = "OpenBMC.0.1.PowerButtonPressed";
    std::optional<std::string> path = "/tmp/attachment";
    std::optional<std::string> resolution = "Check PSU";
    bool resolved = false;
    std::string serviceProviderNotify =
        "xyz.openbmc_project.Logging.Entry.Notify.Notify";
    std::string severity = "xyz.openbmc_project.Logging.Entry.Level.Critical";
    uint64_t timestamp = 1700000000123ULL;
    uint64_t updateTimestamp = 1700000000123ULL;
};

ManagedObjectType::value_type makeManagedEntry(const EntrySpec& spec)
{
    DBusPropertiesMap entryProps = {
        {"Id", DbusVariantType(spec.id)},
        {"Message", DbusVariantType(spec.message)},
        {"Resolved", DbusVariantType(spec.resolved)},
        {"ServiceProviderNotify", DbusVariantType(spec.serviceProviderNotify)},
        {"Severity", DbusVariantType(spec.severity)},
        {"Timestamp", DbusVariantType(spec.timestamp)},
        {"UpdateTimestamp", DbusVariantType(spec.updateTimestamp)},
        {"AdditionalData",
         DbusVariantType(std::vector<std::string>{"KEY=VALUE"})},
        {"EventId", DbusVariantType(std::string("EVT-1"))},
    };
    if (spec.resolution.has_value())
    {
        entryProps.emplace_back("Resolution",
                                DbusVariantType(*spec.resolution));
    }

    DBusInterfacesMap ifaces = {
        {"xyz.openbmc_project.Object.Delete", DBusPropertiesMap{}},
        {"xyz.openbmc_project.Association.Definitions",
         DBusPropertiesMap{
             {"Associations",
              DbusVariantType(std::vector<std::tuple<std::string, std::string,
                                                     std::string>>{
                  {"chassis", "all_chassis",
                   "/xyz/openbmc_project/inventory/system"}})}}},
        {"xyz.openbmc_project.Logging.Entry", std::move(entryProps)},
        {"xyz.openbmc_project.Software.Version",
         DBusPropertiesMap{{"Version", DbusVariantType(std::string("1.0"))}}},
    };
    if (spec.path.has_value())
    {
        ifaces.emplace_back(
            "xyz.openbmc_project.Common.FilePath",
            DBusPropertiesMap{{"Path", DbusVariantType(*spec.path)}});
    }

    return {sdbusplus::object_path("/xyz/openbmc_project/logging/entry/" +
                                   std::to_string(spec.id)),
            std::move(ifaces)};
}

ManagedObjectType::value_type makeNonEntryObject(const std::string& path)
{
    DBusInterfacesMap ifaces = {
        {"xyz.openbmc_project.Object.Delete", DBusPropertiesMap{}},
    };
    return {sdbusplus::object_path(path), std::move(ifaces)};
}

nlohmann::json::array_t buildLegacyExpectedMembers(
    const ManagedObjectType& resp, const std::string& collectionStr,
    std::string_view memberId, const std::string& logEntryDescriptor)
{
    std::vector<std::pair<uint32_t, nlohmann::json>> items;
    for (const auto& [objPath, ifaces] : resp)
    {
        bool isEntry = std::ranges::any_of(ifaces, [](const auto& ifacePair) {
            return ifacePair.first == "xyz.openbmc_project.Logging.Entry";
        });
        if (!isEntry)
        {
            continue;
        }
        DBusPropertiesMap flattened;
        for (const auto& [ifaceName, props] : ifaces)
        {
            for (const auto& prop : props)
            {
                flattened.emplace_back(prop.first, prop.second);
            }
        }
        std::optional<DbusEventLogEntry> optEntry =
            fillDbusEventLogEntryFromPropertyMap(flattened);
        EXPECT_TRUE(optEntry.has_value());
        if (!optEntry.has_value())
        {
            return {};
        }
        nlohmann::json obj;
        fillEventLogLogEntryFromDbusLogEntry(*optEntry, obj, collectionStr,
                                             memberId, logEntryDescriptor);
        items.emplace_back(optEntry->Id, std::move(obj));
    }
    std::ranges::sort(items, [](const auto& a, const auto& b) {
        return a.first < b.first;
    });
    nlohmann::json::array_t members;
    for (auto& [id, obj] : items)
    {
        members.emplace_back(std::move(obj));
    }
    return members;
}

void removeProperty(ManagedObjectType::value_type& obj,
                    std::string_view targetIface, std::string_view targetProp)
{
    for (auto& [ifaceName, props] : obj.second)
    {
        if (ifaceName != targetIface)
        {
            continue;
        }
        std::erase_if(props, [targetProp](const auto& prop) {
            return prop.first == targetProp;
        });
    }
}

std::string dumpJson(const nlohmann::json& value)
{
    return value.dump(2, ' ', true, nlohmann::json::error_handler_t::replace);
}

void replaceProperty(ManagedObjectType::value_type& obj,
                     std::string_view targetIface, std::string_view targetProp,
                     const DbusVariantType& newValue)
{
    for (auto& [ifaceName, props] : obj.second)
    {
        if (ifaceName != targetIface)
        {
            continue;
        }
        for (auto& [propName, propVal] : props)
        {
            if (propName == targetProp)
            {
                propVal = newValue;
            }
        }
    }
}

TEST(EventLogUtils, FullCollectionMatchesLegacyJsonByteForByte)
{
    ManagedObjectType resp;
    resp.emplace_back(makeNonEntryObject("/xyz/openbmc_project/logging/other"));
    resp.emplace_back(makeManagedEntry(EntrySpec{
        .id = 10,
        .message = "Modified differs from Created",
        .path = std::nullopt,
        .resolution = "",
        .resolved = true,
        .serviceProviderNotify =
            "xyz.openbmc_project.Logging.Entry.Notify.Inhibit",
        .severity = "xyz.openbmc_project.Logging.Entry.Level.Warning",
        .timestamp = 1700000001000ULL,
        .updateTimestamp = 1700000099456ULL,
    }));
    resp.emplace_back(makeManagedEntry(EntrySpec{
        .id = 2,
        .message = "With attachment and resolution",
        .path = "/var/lib/phosphor-logging/extensions/2",
        .resolution = "Reseat DIMM",
        .resolved = false,
        .serviceProviderNotify =
            "xyz.openbmc_project.Logging.Entry.Notify.Notify",
        .severity = "xyz.openbmc_project.Logging.Entry.Level.Error",
        .timestamp = 1700000002000ULL,
        .updateTimestamp = 1700000002000ULL,
    }));
    resp.emplace_back(makeManagedEntry(EntrySpec{
        .id = 1,
        .message = "No resolution or notify",
        .path = std::nullopt,
        .resolution = std::nullopt,
        .resolved = false,
        .serviceProviderNotify = "UnknownNotify",
        .severity = "xyz.openbmc_project.Logging.Entry.Level.Informational",
        .timestamp = 1700000000000ULL,
        .updateTimestamp = 1700000000000ULL,
    }));

    nlohmann::json expected;
    expected["Members"] =
        buildLegacyExpectedMembers(resp, "Managers", "bmc", "Manager");
    expected["Members@odata.count"] = 3;

    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterLogEntriesGetManagedObjects(asyncResp, "Managers", "bmc", "Manager",
                                     std::nullopt, std::nullopt,
                                     boost::system::error_code{}, resp);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(dumpJson(asyncResp->res.jsonValue), dumpJson(expected));
}

TEST(EventLogUtils, SortsUint32IdsAboveInt32MaxCorrectly)
{
    const std::vector<uint32_t> unsortedIds = {
        4294967295U, 10U,         2147483648U, 2U,
        3000000000U, 2147483647U, 1U,          2147483649U};
    ManagedObjectType resp;
    for (uint32_t id : unsortedIds)
    {
        resp.emplace_back(makeManagedEntry(EntrySpec{.id = id}));
    }

    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterLogEntriesGetManagedObjects(asyncResp, "Systems", "system", "System",
                                     std::nullopt, std::nullopt,
                                     boost::system::error_code{}, resp);

    ASSERT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    ASSERT_EQ(asyncResp->res.jsonValue["Members@odata.count"], 8);
    const std::vector<std::string> expectedIds = {
        "1",          "2",          "10",         "2147483647",
        "2147483648", "2147483649", "3000000000", "4294967295"};
    const auto& members = asyncResp->res.jsonValue["Members"];
    ASSERT_EQ(members.size(), expectedIds.size());
    for (size_t i = 0; i < expectedIds.size(); ++i)
    {
        EXPECT_EQ(members[i]["Id"], expectedIds[i]);
    }
}

TEST(EventLogUtils, MissingRequiredPropertyReturns500)
{
    const std::vector<std::string_view> requiredProps = {
        "Id",       "Message",   "Resolved",       "ServiceProviderNotify",
        "Severity", "Timestamp", "UpdateTimestamp"};

    for (std::string_view missingProp : requiredProps)
    {
        SCOPED_TRACE(missingProp);
        ManagedObjectType resp;
        resp.emplace_back(makeManagedEntry(EntrySpec{.id = 1}));
        ManagedObjectType::value_type badObj =
            makeManagedEntry(EntrySpec{.id = 2});
        removeProperty(badObj, "xyz.openbmc_project.Logging.Entry",
                       missingProp);
        resp.emplace_back(std::move(badObj));

        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        afterLogEntriesGetManagedObjects(asyncResp, "Managers", "bmc",
                                         "Manager", std::nullopt, std::nullopt,
                                         boost::system::error_code{}, resp);

        EXPECT_EQ(asyncResp->res.result(),
                  boost::beast::http::status::internal_server_error);
        EXPECT_FALSE(asyncResp->res.jsonValue.contains("Members"));
    }
}

TEST(EventLogUtils, WrongPropertyTypeReturns500)
{
    struct WrongTypeCase
    {
        std::string_view iface;
        std::string_view prop;
        DbusVariantType value;
    };

    const std::vector<WrongTypeCase> cases = {
        {"xyz.openbmc_project.Logging.Entry", "Id",
         DbusVariantType(uint64_t{2})},
        {"xyz.openbmc_project.Logging.Entry", "Message",
         DbusVariantType(uint32_t{42})},
        {"xyz.openbmc_project.Logging.Entry", "Resolution",
         DbusVariantType(uint32_t{42})},
        {"xyz.openbmc_project.Common.FilePath", "Path",
         DbusVariantType(uint32_t{42})},
    };

    for (const auto& tc : cases)
    {
        SCOPED_TRACE(tc.prop);
        ManagedObjectType resp;
        ManagedObjectType::value_type badObj =
            makeManagedEntry(EntrySpec{.id = 1});
        replaceProperty(badObj, tc.iface, tc.prop, tc.value);
        resp.emplace_back(std::move(badObj));

        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        afterLogEntriesGetManagedObjects(asyncResp, "Managers", "bmc",
                                         "Manager", std::nullopt, std::nullopt,
                                         boost::system::error_code{}, resp);

        EXPECT_EQ(asyncResp->res.result(),
                  boost::beast::http::status::internal_server_error);
    }
}

TEST(EventLogUtils, MissingOptionalPropertiesReturn200)
{
    ManagedObjectType resp;
    resp.emplace_back(makeManagedEntry(EntrySpec{
        .id = 1,
        .path = std::nullopt,
        .resolution = std::nullopt,
    }));
    ManagedObjectType::value_type filePathWithoutPath =
        makeManagedEntry(EntrySpec{
            .id = 2,
            .path = "/tmp/placeholder",
            .resolution = "",
        });
    removeProperty(filePathWithoutPath, "xyz.openbmc_project.Common.FilePath",
                   "Path");
    resp.emplace_back(std::move(filePathWithoutPath));

    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterLogEntriesGetManagedObjects(asyncResp, "Managers", "bmc", "Manager",
                                     std::nullopt, std::nullopt,
                                     boost::system::error_code{}, resp);

    ASSERT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    ASSERT_EQ(asyncResp->res.jsonValue["Members@odata.count"], 2);
    const auto& members = asyncResp->res.jsonValue["Members"];
    ASSERT_EQ(members.size(), 2);
    EXPECT_FALSE(members[0].contains("AdditionalDataURI"));
    EXPECT_FALSE(members[0].contains("Resolution"));
    EXPECT_FALSE(members[1].contains("AdditionalDataURI"));
    EXPECT_FALSE(members[1].contains("Resolution"));
}

TEST(EventLogUtils, HandlesDbusErrors)
{
    ManagedObjectType resp;

    {
        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        afterLogEntriesGetManagedObjects(
            asyncResp, "Managers", "bmc", "Manager", std::nullopt, std::nullopt,
            boost::system::error_code(EBADR, boost::system::generic_category()),
            resp);
        EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
        EXPECT_EQ(asyncResp->res.jsonValue["Members@odata.count"], 0);
        EXPECT_TRUE(asyncResp->res.jsonValue["Members"].empty());
    }
    {
        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        afterLogEntriesGetManagedObjects(
            asyncResp, "Managers", "bmc", "Manager", std::nullopt, std::nullopt,
            boost::system::errc::make_error_code(
                boost::system::errc::host_unreachable),
            resp);
        EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
        EXPECT_EQ(asyncResp->res.jsonValue["Members@odata.count"], 0);
        EXPECT_TRUE(asyncResp->res.jsonValue["Members"].empty());
    }
    {
        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        afterLogEntriesGetManagedObjects(
            asyncResp, "Managers", "bmc", "Manager", std::nullopt, std::nullopt,
            boost::system::errc::make_error_code(
                boost::system::errc::permission_denied),
            resp);
        EXPECT_EQ(asyncResp->res.result(),
                  boost::beast::http::status::internal_server_error);
    }
}

TEST(EventLogUtils, DefaultConstructedViewSerializesSafely)
{
    DbusEventLogEntryView emptyView;
    nlohmann::json obj;
    fillEventLogLogEntryFromDbusLogEntryView(
        emptyView, obj, "Systems", "system", "System Event Log Entry",
        redfish::time_utils::getTimeZone());

    EXPECT_EQ(obj["Id"], "0");
    EXPECT_EQ(obj["Message"], "");
    EXPECT_EQ(obj["Severity"], "");
    EXPECT_EQ(obj["Resolved"], false);
    EXPECT_FALSE(obj.contains("ServiceProviderNotified"));
    EXPECT_FALSE(obj.contains("Resolution"));
    EXPECT_FALSE(obj.contains("AdditionalDataURI"));
}

ManagedObjectType makeNumberedEntries(uint32_t count)
{
    ManagedObjectType resp;
    resp.reserve(count);
    for (uint32_t i = count; i >= 1; --i)
    {
        const std::string severity =
            (i % 2 == 0)
                ? "xyz.openbmc_project.Logging.Entry.Level.Critical"
                : "xyz.openbmc_project.Logging.Entry.Level.Informational";
        resp.emplace_back(
            makeManagedEntry(EntrySpec{.id = i, .severity = severity}));
    }
    return resp;
}

std::vector<std::string> extractIds(const nlohmann::json& members)
{
    std::vector<std::string> ids;
    ids.reserve(members.size());
    for (const auto& entry : members)
    {
        ids.push_back(entry["Id"].get<std::string>());
    }
    return ids;
}

TEST(EventLogUtils, PaginationSlicesAndPreservesTotalCount)
{
    const ManagedObjectType resp = makeNumberedEntries(5);

    struct SliceCase
    {
        std::optional<size_t> skip;
        std::optional<size_t> top;
        std::vector<std::string> expectedIds;
    };

    const std::vector<SliceCase> cases = {
        {std::nullopt, 2, {"1", "2"}},
        {2, std::nullopt, {"3", "4", "5"}},
        {1, 2, {"2", "3"}},
        {std::nullopt, 0, {}},
        {5, 2, {}},
        {100, 2, {}},
        {std::numeric_limits<size_t>::max(), 2, {}},
        {2, std::numeric_limits<size_t>::max(), {"3", "4", "5"}},
    };

    for (const auto& tc : cases)
    {
        auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
        afterLogEntriesGetManagedObjects(asyncResp, "Managers", "bmc",
                                         "Manager", tc.skip, tc.top,
                                         boost::system::error_code{}, resp);
        ASSERT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
        EXPECT_EQ(asyncResp->res.jsonValue["Members@odata.count"], 5);
        EXPECT_EQ(extractIds(asyncResp->res.jsonValue["Members"]),
                  tc.expectedIds);
    }
}

TEST(EventLogUtils, UnpagedCollectionHasNoDefaultMaxTopTruncation)
{
    const ManagedObjectType resp = makeNumberedEntries(
        static_cast<uint32_t>(query_param::Query::maxTop) + 5U);
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterLogEntriesGetManagedObjects(asyncResp, "Systems", "system", "System",
                                     std::nullopt, std::nullopt,
                                     boost::system::error_code{}, resp);

    ASSERT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
    EXPECT_EQ(asyncResp->res.jsonValue["Members@odata.count"],
              query_param::Query::maxTop + 5);
    EXPECT_EQ(asyncResp->res.jsonValue["Members"].size(),
              query_param::Query::maxTop + 5);
    EXPECT_FALSE(asyncResp->res.jsonValue.contains("Members@odata.nextLink"));
}

TEST(EventLogUtils, QueryDelegationGuardBlocksOnlyAndFilter)
{
    auto makeReq = [](std::string_view target) {
        std::error_code ec;
        crow::Request req(
            crow::Request::Body{boost::beast::http::verb::get, target, 11}, ec);
        EXPECT_FALSE(ec);
        return req;
    };

    {
        crow::Request req = makeReq(
            "/redfish/v1/Managers/bmc/LogServices/EventLog/Entries?$top=2&$skip=1");
        const query_param::QueryCapabilities caps =
            getDBusEventLogQueryCapabilities(req);
        EXPECT_TRUE(caps.canDelegateTop);
        EXPECT_TRUE(caps.canDelegateSkip);

        crow::Response res;
        auto queryOpt = query_param::parseParameters(req.url().params(), res);
        if (!queryOpt.has_value())
        {
            ADD_FAILURE() << "parseParameters unexpectedly returned nullopt";
            return;
        }
        query_param::Query& query = *queryOpt;
        query_param::Query delegated = query_param::delegate(caps, query);
        EXPECT_EQ(delegated.top, 2);
        EXPECT_EQ(delegated.skip, 1);
        EXPECT_EQ(query.top, std::nullopt);
        EXPECT_EQ(query.skip, 0);
    }

    for (
        std::string_view target : {
            "/redfish/v1/Managers/bmc/LogServices/EventLog/Entries?only&$top=1",
            "/redfish/v1/Managers/bmc/LogServices/EventLog/Entries?%6fnly&$top=1",
            "/redfish/v1/Systems/system/LogServices/EventLog/Entries?$filter=Severity%20eq%20'Critical'&$top=1",
            "/redfish/v1/Systems/system/LogServices/EventLog/Entries?%24filter=Severity%20eq%20'Critical'&$skip=1",
        })
    {
        SCOPED_TRACE(target);
        crow::Request req = makeReq(target);
        const query_param::QueryCapabilities caps =
            getDBusEventLogQueryCapabilities(req);
        EXPECT_FALSE(caps.canDelegateTop);
        EXPECT_FALSE(caps.canDelegateSkip);
    }
}

crow::Response runEventLogQuery(
    crow::App& app, const crow::Request& req,
    const query_param::QueryCapabilities& caps, const ManagedObjectType& resp,
    const std::string& collectionStr, std::string_view memberId,
    const std::string& logEntryDescriptor)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    auto queryOpt =
        query_param::parseParameters(req.url().params(), asyncResp->res);
    if (!queryOpt.has_value())
    {
        ADD_FAILURE() << "parseParameters unexpectedly returned nullopt";
        return crow::Response{};
    }
    query_param::Query& query = *queryOpt;
    query_param::Query delegated = query_param::delegate(caps, query);

    afterLogEntriesGetManagedObjects(
        asyncResp, collectionStr, memberId, logEntryDescriptor, delegated.skip,
        delegated.top, boost::system::error_code{}, resp);

    crow::Response finalRes;
    std::function<void(crow::Response&)> completion =
        [&finalRes](crow::Response& r) { finalRes = std::move(r); };
    query_param::processAllParams(app, query, delegated, completion,
                                  asyncResp->res, req);
    return finalRes;
}

crow::Response runOnlyRequest(crow::App& app, const ManagedObjectType& resp)
{
    std::error_code ec;
    crow::Request req(
        crow::Request::Body{
            boost::beast::http::verb::get,
            "/redfish/v1/Managers/bmc/LogServices/EventLog/Entries?only&$top=1",
            11},
        ec);
    EXPECT_FALSE(ec);
    return runEventLogQuery(app, req, getDBusEventLogQueryCapabilities(req),
                            resp, "Managers", "bmc", "Manager");
}

TEST(EventLogUtils, OnlyWithTopDoesNotFalseRedirectMultiEntryCollection)
{
    crow::App app;
    BMCWEB_ROUTE(app,
                 "/redfish/v1/Managers/bmc/LogServices/EventLog/Entries/<str>/")
    ([](const crow::Request&,
        const std::shared_ptr<bmcweb::AsyncResp>& asyncResp,
        const std::string& id) {
        asyncResp->res.jsonValue["@odata.id"] =
            "/redfish/v1/Managers/bmc/LogServices/EventLog/Entries/" + id;
        asyncResp->res.jsonValue["Id"] = id;
    });
    app.validate();

    crow::Response multiRes = runOnlyRequest(app, makeNumberedEntries(3));
    ASSERT_EQ(multiRes.result(), boost::beast::http::status::ok);
    ASSERT_TRUE(multiRes.jsonValue.contains("Members"));
    EXPECT_EQ(multiRes.jsonValue["Members@odata.count"], 3);
    EXPECT_EQ(extractIds(multiRes.jsonValue["Members"]),
              (std::vector<std::string>{"1", "2", "3"}));

    crow::Response singleRes = runOnlyRequest(app, makeNumberedEntries(1));
    ASSERT_EQ(singleRes.result(), boost::beast::http::status::ok);
    EXPECT_FALSE(singleRes.jsonValue.contains("Members"));
    EXPECT_EQ(singleRes.jsonValue["Id"], "1");
}

TEST(EventLogUtils, FilterWithTopMatchesUndelegatedBaseline)
{
    if constexpr (!BMCWEB_INSECURE_ENABLE_REDFISH_QUERY)
    {
        GTEST_SKIP() << "insecure-enable-redfish-query is disabled";
    }
    const ManagedObjectType resp = makeNumberedEntries(6);
    std::error_code ec;
    crow::Request req(
        crow::Request::Body{
            boost::beast::http::verb::get,
            "/redfish/v1/Systems/system/LogServices/EventLog/Entries?$filter=Severity%20eq%20'Critical'&$top=2",
            11},
        ec);
    ASSERT_FALSE(ec);

    crow::App app;
    const crow::Response baseline =
        runEventLogQuery(app, req, query_param::QueryCapabilities{}, resp,
                         "Systems", "system", "System");
    const crow::Response guarded =
        runEventLogQuery(app, req, getDBusEventLogQueryCapabilities(req), resp,
                         "Systems", "system", "System");
    ASSERT_EQ(baseline.result(), boost::beast::http::status::ok);
    ASSERT_EQ(guarded.result(), boost::beast::http::status::ok);
    EXPECT_EQ(dumpJson(guarded.jsonValue), dumpJson(baseline.jsonValue));
}

} // namespace
} // namespace redfish::eventlog_utils
