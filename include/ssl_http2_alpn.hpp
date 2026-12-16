// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

extern "C"
{
#include <openssl/types.h>
}

namespace ensuressl
{

// Registers the callbacks needed to negotiate HTTP/2 (NPN and ALPN) on the
// given SSL context.
//
void enableHttp2Negotiation(SSL_CTX* ctx);

} // namespace ensuressl
