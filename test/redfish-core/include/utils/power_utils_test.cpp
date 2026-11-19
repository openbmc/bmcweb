// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "dbus_utility.hpp"
#include "error_messages_test_utils.hpp"
#include "utils/power_utils.hpp"

#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>

#include <functional>
#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace redfish::power_utils
{
namespace
{

void assertEmptyResult(
    bool& callbackCalled, const boost::system::error_code& expectedEc,
    const boost::system::error_code& cbEc, const std::string& service,
    const std::string& controlPath)
{
    callbackCalled = true;
    EXPECT_EQ(cbEc, expectedEc);
    EXPECT_EQ(service, "");
    EXPECT_EQ(controlPath, "");
}

TEST(AfterGetPowerCapObject, SuccessSingleEntry)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    const dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/xyz/openbmc_project/control/power_cap0",
         {{"xyz.openbmc_project.Power.Cap",
           {"xyz.openbmc_project.Control.Power.Cap"}}}}};

    bool callbackCalled = false;
    auto callback = [&callbackCalled](const boost::system::error_code& cbEc,
                                      const std::string& service,
                                      const std::string& controlPath) {
        callbackCalled = true;
        EXPECT_EQ(cbEc, boost::system::error_code{});
        EXPECT_EQ(service, "xyz.openbmc_project.Power.Cap");
        EXPECT_EQ(controlPath, "/xyz/openbmc_project/control/power_cap0");
    };

    afterGetPowerCapObject(asyncResp, callback, ec, subtree);

    EXPECT_TRUE(callbackCalled);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(AfterGetPowerCapObject, EmptySubtreeCallsCallbackWithEmptyStrings)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    const dbus::utility::MapperGetSubTreeResponse subtree;

    bool callbackCalled = false;
    afterGetPowerCapObject(
        asyncResp,
        std::bind_front(assertEmptyResult, std::ref(callbackCalled), ec), ec,
        subtree);

    EXPECT_TRUE(callbackCalled);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(AfterGetPowerCapObject, ErrorPassesThrough)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec =
        boost::system::errc::make_error_code(boost::system::errc::io_error);
    const dbus::utility::MapperGetSubTreeResponse subtree;

    bool callbackCalled = false;
    afterGetPowerCapObject(
        asyncResp,
        std::bind_front(assertEmptyResult, std::ref(callbackCalled), ec), ec,
        subtree);

    EXPECT_TRUE(callbackCalled);
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(AfterGetPowerCapObject, MultipleSubtreeObjectsSetInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    boost::system::error_code ec;
    const dbus::utility::MapperGetSubTreeResponse subtree = {
        {"/xyz/openbmc_project/control/power_cap0",
         {{"xyz.openbmc_project.Power.Cap0",
           {"xyz.openbmc_project.Control.Power.Cap"}}}},
        {"/xyz/openbmc_project/control/power_cap1",
         {{"xyz.openbmc_project.Power.Cap1",
           {"xyz.openbmc_project.Control.Power.Cap"}}}}};

    bool callbackCalled = false;
    auto callback = [&callbackCalled](const boost::system::error_code&,
                                      const std::string&, const std::string&) {
        callbackCalled = true;
    };

    afterGetPowerCapObject(asyncResp, callback, ec, subtree);

    EXPECT_FALSE(callbackCalled);
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

} // namespace
} // namespace redfish::power_utils
