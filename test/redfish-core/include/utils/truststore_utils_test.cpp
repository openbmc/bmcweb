// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors

#include "utils/truststore_utils.hpp"

#include <gtest/gtest.h>

namespace redfish::truststore_utils
{
namespace
{

TEST(TruststoreUtils, LockdownOnLastCaIsRefused)
{
    EXPECT_FALSE(canDeleteTruststoreCa(true, 1));
}

TEST(TruststoreUtils, LockdownOnNoCaIsRefused)
{
    EXPECT_FALSE(canDeleteTruststoreCa(true, 0));
}

TEST(TruststoreUtils, LockdownOnWithOtherCasIsAllowed)
{
    EXPECT_TRUE(canDeleteTruststoreCa(true, 2));
    EXPECT_TRUE(canDeleteTruststoreCa(true, 5));
}

TEST(TruststoreUtils, LockdownOffAlwaysAllowed)
{
    EXPECT_TRUE(canDeleteTruststoreCa(false, 0));
    EXPECT_TRUE(canDeleteTruststoreCa(false, 1));
    EXPECT_TRUE(canDeleteTruststoreCa(false, 2));
}

} // namespace
} // namespace redfish::truststore_utils
