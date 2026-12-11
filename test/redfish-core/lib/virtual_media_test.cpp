// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "generated/enums/virtual_media.hpp"
#include "virtual_media.hpp"

#include <boost/system/result.hpp>
#include <boost/url/parse.hpp>
#include <boost/url/url_view.hpp>
#include <sdbusplus/message/native_types.hpp>

#include <optional>
#include <string>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

TEST(ParseObjectPathAndGetMode, LegacyPathReturnsLegacy)
{
    sdbusplus::object_path path(
        "/xyz/openbmc_project/VirtualMedia/Legacy/Slot_0");

    EXPECT_EQ(parseObjectPathAndGetMode(path, "Slot_0"), VmMode::Legacy);
}

TEST(ParseObjectPathAndGetMode, ProxyPathReturnsProxy)
{
    sdbusplus::object_path path(
        "/xyz/openbmc_project/VirtualMedia/Proxy/Slot_1");

    EXPECT_EQ(parseObjectPathAndGetMode(path, "Slot_1"), VmMode::Proxy);
}

TEST(ParseObjectPathAndGetMode, ResourceNameMismatchReturnsInvalid)
{
    sdbusplus::object_path path(
        "/xyz/openbmc_project/VirtualMedia/Legacy/Slot_0");

    EXPECT_EQ(parseObjectPathAndGetMode(path, "Slot_1"), VmMode::Invalid);
}

TEST(ParseObjectPathAndGetMode, UnknownModeReturnsInvalid)
{
    sdbusplus::object_path path(
        "/xyz/openbmc_project/VirtualMedia/Other/Slot_0");

    EXPECT_EQ(parseObjectPathAndGetMode(path, "Slot_0"), VmMode::Invalid);
}

TEST(ParseObjectPathAndGetMode, NonVirtualMediaParentReturnsInvalid)
{
    sdbusplus::object_path path("/xyz/openbmc_project/Inventory/Legacy/Slot_0");

    EXPECT_EQ(parseObjectPathAndGetMode(path, "Slot_0"), VmMode::Invalid);
}

TEST(ParseObjectPathAndGetMode, EmptyFilenameReturnsInvalid)
{
    sdbusplus::object_path path("/xyz/openbmc_project/VirtualMedia/Legacy/");

    EXPECT_EQ(parseObjectPathAndGetMode(path, ""), VmMode::Invalid);
}

TEST(ParseObjectPathAndGetMode, MissingTypeSegmentReturnsInvalid)
{
    sdbusplus::object_path path("/Legacy/Slot_0");

    EXPECT_EQ(parseObjectPathAndGetMode(path, "Slot_0"), VmMode::Invalid);
}

TEST(GetTransferProtocolTypeFromUri, SupportedSchemesAreMapped)
{
    EXPECT_EQ(getTransferProtocolTypeFromUri("smb://192.168.1.1/share/a.iso"),
              virtual_media::TransferProtocolType::CIFS);
    EXPECT_EQ(getTransferProtocolTypeFromUri("https://192.168.1.1/a.iso"),
              virtual_media::TransferProtocolType::HTTPS);
}

TEST(GetTransferProtocolTypeFromUri, UnsupportedOrInvalidUriReturnsInvalid)
{
    EXPECT_EQ(getTransferProtocolTypeFromUri("http://192.168.1.1/a.iso"),
              virtual_media::TransferProtocolType::Invalid);
    EXPECT_EQ(getTransferProtocolTypeFromUri("nfs://192.168.1.1/a.iso"),
              virtual_media::TransferProtocolType::Invalid);
    EXPECT_EQ(getTransferProtocolTypeFromUri("192.168.1.1/a.iso"),
              virtual_media::TransferProtocolType::Invalid);
    EXPECT_EQ(getTransferProtocolTypeFromUri(""),
              virtual_media::TransferProtocolType::Invalid);
    EXPECT_EQ(getTransferProtocolTypeFromUri("https://[invalid"),
              virtual_media::TransferProtocolType::Invalid);
    EXPECT_EQ(getTransferProtocolTypeFromUri("smb://example.com/%ZZ"),
              virtual_media::TransferProtocolType::Invalid);
}

std::optional<TransferProtocol> protocolFromUri(const std::string& uri)
{
    boost::system::result<boost::urls::url_view> url =
        boost::urls::parse_uri_reference(uri);
    if (!url)
    {
        ADD_FAILURE() << "Failed to parse URI fixture: " << url.error();
        return std::nullopt;
    }
    return getTransferProtocolFromUri(*url);
}

TEST(GetTransferProtocolFromUri, SupportedSchemesAreMapped)
{
    EXPECT_EQ(protocolFromUri("smb://192.168.1.1/share/a.iso"),
              TransferProtocol::smb);
    EXPECT_EQ(protocolFromUri("https://192.168.1.1/a.iso"),
              TransferProtocol::https);
}

TEST(GetTransferProtocolFromUri, UnsupportedSchemeReturnsInvalid)
{
    EXPECT_EQ(protocolFromUri("http://192.168.1.1/a.iso"),
              TransferProtocol::invalid);
    EXPECT_EQ(protocolFromUri("nfs://192.168.1.1/a.iso"),
              TransferProtocol::invalid);
}

TEST(GetTransferProtocolFromUri, MissingSchemeReturnsNullopt)
{
    EXPECT_EQ(protocolFromUri("192.168.1.1/a.iso"), std::nullopt);
    EXPECT_EQ(protocolFromUri("//192.168.1.1/a.iso"), std::nullopt);
}

TEST(GetTransferProtocolFromParam, NulloptReturnsNullopt)
{
    EXPECT_EQ(getTransferProtocolFromParam(std::nullopt), std::nullopt);
}

TEST(GetTransferProtocolFromParam, SupportedValuesAreMapped)
{
    EXPECT_EQ(getTransferProtocolFromParam("CIFS"), TransferProtocol::smb);
    EXPECT_EQ(getTransferProtocolFromParam("HTTPS"), TransferProtocol::https);
}

TEST(GetTransferProtocolFromParam, UnsupportedValuesReturnInvalid)
{
    EXPECT_EQ(getTransferProtocolFromParam("NFS"), TransferProtocol::invalid);
    EXPECT_EQ(getTransferProtocolFromParam("https"), TransferProtocol::invalid);
    EXPECT_EQ(getTransferProtocolFromParam(""), TransferProtocol::invalid);
}

TEST(GetUriWithTransferProtocol, PrependsSchemeForSupportedProtocols)
{
    EXPECT_EQ(getUriWithTransferProtocol("192.168.1.1/share/a.iso",
                                         TransferProtocol::smb),
              "smb://192.168.1.1/share/a.iso");
    EXPECT_EQ(getUriWithTransferProtocol("192.168.1.1/a.iso",
                                         TransferProtocol::https),
              "https://192.168.1.1/a.iso");
}

TEST(GetUriWithTransferProtocol, InvalidProtocolLeavesUriUnchanged)
{
    EXPECT_EQ(getUriWithTransferProtocol("192.168.1.1/a.iso",
                                         TransferProtocol::invalid),
              "192.168.1.1/a.iso");
}

} // namespace
} // namespace redfish
