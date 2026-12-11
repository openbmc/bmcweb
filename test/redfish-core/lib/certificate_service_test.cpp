// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "async_resp.hpp"
#include "certificate_service.hpp"
#include "error_messages.hpp"
#include "error_messages_test_utils.hpp"
#include "http_request.hpp"
#include "http_response.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/status.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>

#include <gtest/gtest.h>

namespace redfish
{
namespace
{

crow::Request jsonRequest(std::string_view body)
{
    std::error_code ec;
    crow::Request req(body, ec);
    req.addHeader(boost::beast::http::field::content_type, "application/json");
    return req;
}

TEST(GetCertificateFromReqBody, NonJsonBodyIsReturnedAsIs)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    std::error_code ec;
    crow::Request req("-----BEGIN CERTIFICATE-----", ec);
    req.addHeader(boost::beast::http::field::content_type,
                  "application/octet-stream");

    EXPECT_EQ(getCertificateFromReqBody(asyncResp, req),
              "-----BEGIN CERTIFICATE-----");
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(GetCertificateFromReqBody, PemJsonReturnsCertificateString)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    crow::Request req = jsonRequest(
        R"({"CertificateString": "cert", "CertificateType": "PEM"})");

    EXPECT_EQ(getCertificateFromReqBody(asyncResp, req), "cert");
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(GetCertificateFromReqBody, CertificateTypeDefaultsToPem)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    crow::Request req = jsonRequest(R"({"CertificateString": "cert"})");

    EXPECT_EQ(getCertificateFromReqBody(asyncResp, req), "cert");
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::ok);
}

TEST(GetCertificateFromReqBody, NonPemTypeSetsPropertyValueNotInList)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    crow::Request req = jsonRequest(
        R"({"CertificateString": "cert", "CertificateType": "PKCS7"})");
    crow::Response expected;
    messages::propertyValueNotInList(expected, "PKCS7", "CertificateType");

    EXPECT_EQ(getCertificateFromReqBody(asyncResp, req), "");
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(asyncResp->res.jsonValue, expected.jsonValue);
}

TEST(GetCertificateFromReqBody, MissingCertificateStringSetsPropertyMissing)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    crow::Request req = jsonRequest(R"({"CertificateType": "PEM"})");
    crow::Response expected;
    messages::propertyMissing(expected, "CertificateString");

    EXPECT_EQ(getCertificateFromReqBody(asyncResp, req), "");
    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(asyncResp->res.jsonValue, expected.jsonValue);
}

TEST(UpdateCertIssuerOrSubject, KnownKeysAreMapped)
{
    nlohmann::json out = nlohmann::json::object();

    updateCertIssuerOrSubject(
        out, "C=US,ST=Oregon,L=Portland,O=OpenBMC,OU=Firmware,CN=localhost");

    EXPECT_EQ(out, R"({
        "Country": "US",
        "State": "Oregon",
        "City": "Portland",
        "Organization": "OpenBMC",
        "OrganizationalUnit": "Firmware",
        "CommonName": "localhost"
    })"_json);
}

TEST(UpdateCertIssuerOrSubject, UnknownKeysAreSkipped)
{
    nlohmann::json out = nlohmann::json::object();

    updateCertIssuerOrSubject(out, "emailAddress=a@b.c,CN=localhost,DC=com");

    EXPECT_EQ(out, R"({"CommonName": "localhost"})"_json);
}

TEST(UpdateCertIssuerOrSubject, EmptyValueIsKept)
{
    nlohmann::json out = nlohmann::json::object();

    updateCertIssuerOrSubject(out, "O=,CN=localhost");

    EXPECT_EQ(out, R"({"Organization": "", "CommonName": "localhost"})"_json);
}

TEST(UpdateCertIssuerOrSubject, MalformedInputStopsParsing)
{
    nlohmann::json out = nlohmann::json::object();

    updateCertIssuerOrSubject(out, "CN=localhost,garbage");
    EXPECT_EQ(out, R"({"CommonName": "localhost"})"_json);

    out = nlohmann::json::object();
    updateCertIssuerOrSubject(out, "");
    EXPECT_EQ(out, nlohmann::json::object());
}

TEST(CertificateFile, WritesCertificateAndRemovesItOnDestruction)
{
    std::filesystem::path certPath;
    {
        CertificateFile certFile("cert data");
        certPath = certFile.getCertFilePath();

        ASSERT_TRUE(std::filesystem::exists(certPath));
        EXPECT_EQ(certPath.filename(), "cert.pem");
        std::ifstream in(certPath);
        std::string contents{std::istreambuf_iterator<char>(in),
                             std::istreambuf_iterator<char>()};
        EXPECT_EQ(contents, "cert data");
    }

    EXPECT_FALSE(std::filesystem::exists(certPath.parent_path()));
}

TEST(HandleError, UnknownObjectSetsResourceNotFound)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    crow::Response expected;
    messages::resourceNotFound(expected, "Certificate", "1");

    handleError("org.freedesktop.DBus.Error.UnknownObject", "1", "cert",
                asyncResp);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::not_found);
    EXPECT_EQ(asyncResp->res.jsonValue, expected.jsonValue);
}

TEST(HandleError, InvalidCertificateSetsPropertyValueIncorrect)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();
    crow::Response expected;
    messages::propertyValueIncorrect(expected, "CertificateString", "cert");

    handleError("xyz.openbmc_project.Certs.Error.InvalidCertificate", "1",
                "cert", asyncResp);

    EXPECT_EQ(asyncResp->res.result(), boost::beast::http::status::bad_request);
    EXPECT_EQ(asyncResp->res.jsonValue, expected.jsonValue);
}

TEST(HandleError, OtherErrorSetsInternalError)
{
    auto asyncResp = std::make_shared<bmcweb::AsyncResp>();

    handleError("org.freedesktop.DBus.Error.Failed", "1", "cert", asyncResp);

    EXPECT_EQ(asyncResp->res.result(),
              boost::beast::http::status::internal_server_error);
    EXPECT_EQ(asyncResp->res.jsonValue, internalErrorJson());
}

} // namespace
} // namespace redfish
