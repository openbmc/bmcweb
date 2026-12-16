// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#include "ssl_http2_alpn.hpp"

#include "logging.hpp"

extern "C"
{
#include <nghttp2/nghttp2.h>
#include <openssl/ssl.h>
#include <openssl/tls1.h>
#include <openssl/types.h>
}

#include <bit>
#include <string_view>

namespace ensuressl
{

static int nextProtoCallback(SSL* /*unused*/, const unsigned char** data,
                             unsigned int* len, void* /*unused*/)
{
    // First byte is the length.
    constexpr std::string_view h2 = "\x02h2";
    *data = std::bit_cast<const unsigned char*>(h2.data());
    *len = static_cast<unsigned int>(h2.size());
    return SSL_TLSEXT_ERR_OK;
}

static int alpnSelectProtoCallback(
    SSL* /*unused*/, const unsigned char** out, unsigned char* outlen,
    const unsigned char* in, unsigned int inlen, void* /*unused*/)
{
    int rv = nghttp2_select_alpn(out, outlen, in, inlen);
    if (rv == -1)
    {
        return SSL_TLSEXT_ERR_NOACK;
    }
    if (rv == 1)
    {
        BMCWEB_LOG_DEBUG("Selected HTTP2");
    }
    return SSL_TLSEXT_ERR_OK;
}

void enableHttp2Negotiation(SSL_CTX* ctx)
{
    SSL_CTX_set_next_protos_advertised_cb(ctx, nextProtoCallback, nullptr);

    SSL_CTX_set_alpn_select_cb(ctx, alpnSelectProtoCallback, nullptr);
}

} // namespace ensuressl
