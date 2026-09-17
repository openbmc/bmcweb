// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "async_resp.hpp"
#include "generated/enums/resource.hpp"
#include "utils/resource_utils.hpp"

#include <asm-generic/errno.h>

#include <boost/beast/http/status.hpp>
#include <boost/system/error_code.hpp>
#include <nlohmann/json.hpp>

#include <memory>

#include <gtest/gtest.h>

namespace redfish::resource_utils
{
namespace
{

std::shared_ptr<bmcweb::AsyncResp> createAsyncResp()
{
    return std::make_shared<bmcweb::AsyncResp>();
}

// Tests for toResourceState

TEST(ToResourceState, DefaultsToEnabled)
{
    EXPECT_EQ(toResourceState(ResourceStateInputs{}), resource::State::Enabled);
}

TEST(ToResourceState, Absent)
{
    EXPECT_EQ(toResourceState({.present = false}), resource::State::Absent);
}

TEST(ToResourceState, UnavailableOffline)
{
    EXPECT_EQ(toResourceState({.available = false}),
              resource::State::UnavailableOffline);
}

TEST(ToResourceState, Disabled)
{
    EXPECT_EQ(toResourceState({.enabled = false}), resource::State::Disabled);
}

TEST(ToResourceState, AbsentTakesPriorityOverUnavailable)
{
    EXPECT_EQ(toResourceState({.present = false, .available = false}),
              resource::State::Absent);
}

TEST(ToResourceState, AbsentTakesPriorityOverDisabled)
{
    EXPECT_EQ(toResourceState({.present = false, .enabled = false}),
              resource::State::Absent);
}

TEST(ToResourceState, UnavailableTakesPriorityOverDisabled)
{
    EXPECT_EQ(toResourceState({.available = false, .enabled = false}),
              resource::State::UnavailableOffline);
}

// Tests for determineResourceState

TEST(DetermineResourceState, WritesState)
{
    auto asyncResp = createAsyncResp();

    determineResourceState(asyncResp, {.enabled = false}, ""_json_pointer);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["State"],
              resource::State::Disabled);
}

TEST(DetermineResourceState, WithJsonPointer)
{
    auto asyncResp = createAsyncResp();

    nlohmann::json::json_pointer ptr("/Assemblies/0");
    determineResourceState(asyncResp, ResourceStateInputs{}, ptr);

    EXPECT_EQ(asyncResp->res.jsonValue["Assemblies"][0]["Status"]["State"],
              resource::State::Enabled);
}

// Tests for determineResourceHealth

TEST(DetermineResourceHealth, OK)
{
    auto asyncResp = createAsyncResp();
    bool functional = true;

    determineResourceHealth(asyncResp, ""_json_pointer, functional);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["Health"],
              resource::Health::OK);
}

TEST(DetermineResourceHealth, Critical)
{
    auto asyncResp = createAsyncResp();
    bool functional = false;

    determineResourceHealth(asyncResp, ""_json_pointer, functional);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["Health"],
              resource::Health::Critical);
}

TEST(DetermineResourceHealth, WithJsonPointer)
{
    auto asyncResp = createAsyncResp();
    bool functional = false;
    nlohmann::json::json_pointer ptr("/Resource1");

    determineResourceHealth(asyncResp, ptr, functional);

    EXPECT_EQ(asyncResp->res.jsonValue["Resource1"]["Status"]["Health"],
              resource::Health::Critical);
}

// Integration-style tests

TEST(ResourceUtils, MultipleResourcesWithDifferentStates)
{
    auto asyncResp = createAsyncResp();

    determineResourceState(asyncResp, {.present = false},
                           "/Resource1"_json_pointer);
    determineResourceState(asyncResp, {.available = false},
                           "/Resource2"_json_pointer);
    determineResourceState(asyncResp, ResourceStateInputs{},
                           "/Resource3"_json_pointer);
    determineResourceState(asyncResp, {.enabled = false},
                           "/Resource4"_json_pointer);

    EXPECT_EQ(asyncResp->res.jsonValue["Resource1"]["Status"]["State"],
              resource::State::Absent);
    EXPECT_EQ(asyncResp->res.jsonValue["Resource2"]["Status"]["State"],
              resource::State::UnavailableOffline);
    EXPECT_EQ(asyncResp->res.jsonValue["Resource3"]["Status"]["State"],
              resource::State::Enabled);
    EXPECT_EQ(asyncResp->res.jsonValue["Resource4"]["Status"]["State"],
              resource::State::Disabled);
}

TEST(ResourceUtils, StateAndHealthSeparately)
{
    auto asyncResp = createAsyncResp();

    determineResourceState(asyncResp, ResourceStateInputs{}, ""_json_pointer);
    determineResourceHealth(asyncResp, ""_json_pointer, false);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["State"],
              resource::State::Enabled);
    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["Health"],
              resource::Health::Critical);
}

TEST(ResourceUtils, StateAndHealthWithJsonPointer)
{
    auto asyncResp = createAsyncResp();
    nlohmann::json::json_pointer ptr("/Component");

    determineResourceState(asyncResp, {.available = false}, ptr);
    determineResourceHealth(asyncResp, ptr, true);

    EXPECT_EQ(asyncResp->res.jsonValue["Component"]["Status"]["State"],
              resource::State::UnavailableOffline);
    EXPECT_EQ(asyncResp->res.jsonValue["Component"]["Status"]["Health"],
              resource::Health::OK);
}

// Tests for getStatusEnabledState

TEST(GetStatusEnabledState, MissingInterfaceDefaultsToEnabled)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(EBADR, boost::system::generic_category());

    // EBADR should default enabled=true, yielding Enabled state
    getStatusEnabledState(asyncResp, ""_json_pointer, ResourceStateInputs{}, ec,
                          false);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["State"],
              resource::State::Enabled);
}

TEST(GetStatusEnabledState, MissingInterfacePreservesAbsent)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(EBADR, boost::system::generic_category());

    // present=false takes priority even when enabled defaults to true
    getStatusEnabledState(asyncResp, ""_json_pointer, {.present = false}, ec,
                          false);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["State"],
              resource::State::Absent);
}

TEST(GetStatusEnabledState, NonMissingInterfaceError)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(ENONET, boost::system::generic_category());

    getStatusEnabledState(asyncResp, ""_json_pointer, {.present = false}, ec,
                          true);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_FALSE(asyncResp->res.jsonValue["Status"].contains("State"));
}

TEST(GetStatusEnabledState, EnabledFalseYieldsDisabled)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec;

    getStatusEnabledState(asyncResp, ""_json_pointer, ResourceStateInputs{}, ec,
                          false);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["State"],
              resource::State::Disabled);
}

// Tests for getStatusAvailableState

TEST(GetStatusAvailableState, NonMissingInterfaceError)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(ENONET, boost::system::generic_category());

    getStatusAvailableState(asyncResp, "Service", "Path", ""_json_pointer,
                            {.present = false}, ec, true);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_FALSE(asyncResp->res.jsonValue["Status"].contains("State"));
}

TEST(GetStatusPresentState, NonMissingInterfaceError)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(ENONET, boost::system::generic_category());

    getStatusPresentState(asyncResp, "Service", "Path", ""_json_pointer, ec,
                          true);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_FALSE(asyncResp->res.jsonValue["Status"].contains("State"));
}

TEST(AfterGetResourceHealth, MissingInterfaceDefaultsToOK)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(EBADR, boost::system::generic_category());

    // The bool value supplied on error is false, but on EBADR result in OK
    afterGetResourceHealth(asyncResp, ""_json_pointer, ec, false);

    EXPECT_EQ(asyncResp->res.jsonValue["Status"]["Health"],
              resource::Health::OK);
}

TEST(AfterGetResourceHealth, NonMissingInterfaceError)
{
    auto asyncResp = createAsyncResp();

    boost::system::error_code ec(ENONET, boost::system::generic_category());

    afterGetResourceHealth(asyncResp, ""_json_pointer, ec, true);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_FALSE(asyncResp->res.jsonValue["Status"].contains("Health"));
}

} // namespace
} // namespace redfish::resource_utils
