// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include <cstddef>

namespace redfish::truststore_utils
{

/**
 * @brief Decide whether a Truststore CA certificate may be deleted.
 *
 * While mTLS lockdown (tlsStrict) is on, bmcweb refuses every client that
 * cannot present a certificate chaining to a Truststore CA. Deleting the
 * last CA would therefore lock out all clients.
 *
 * @param[in] lockdown  true when tlsStrict is enabled
 * @param[in] caCount   number of CA certificates currently in the Truststore
 * @return true if the delete is safe to perform
 */
constexpr bool canDeleteTruststoreCa(bool lockdown, size_t caCount)
{
    return !lockdown || caCount > 1;
}

} // namespace redfish::truststore_utils
