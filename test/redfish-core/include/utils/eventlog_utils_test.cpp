// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "error_messages.hpp"
#include "utils/eventlog_utils.hpp"

#include <boost/beast/http/status.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>

#include <memory>

#include <gtest/gtest.h>

namespace redfish::eventlog_utils
{
namespace
{

TEST(EventLogUtils, AfterDBusEventLogEntryDeleteInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterDBusEventLogEntryDelete(
        asyncResp, "1",
        boost::system::errc::make_error_code(boost::system::errc::io_error));
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["code"],
              messages::internalError().at("MessageId"));
}

TEST(EventLogUtils, AfterDBusLogServiceActionsClearInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    afterDBusLogServiceActionsClear(
        asyncResp,
        boost::system::errc::make_error_code(boost::system::errc::io_error));
    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue["error"]["code"],
              messages::internalError().at("MessageId"));
}

} // namespace
} // namespace redfish::eventlog_utils
