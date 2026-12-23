// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once

#include "http_response.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <ratio>
#include <string>
#include <string_view>
#include <utility>

namespace redfish
{

namespace time_utils
{

/**
 * @brief Convert string that represents value in Duration Format to its numeric
 *        equivalent.
 */
std::optional<std::chrono::milliseconds> fromDurationString(std::string_view v);

/**
 * @brief Convert time value into duration format that is based on ISO 8601.
 *        Example output: "P12DT1M5.5S"
 *        Ref: Redfish Specification, Section 9.4.4. Duration values
 */
std::string toDurationString(std::chrono::milliseconds ms);

std::optional<std::string> toDurationStringFromUint(uint64_t timeMs);

// Returns the formatted date time string.
// Note that the maximum supported date is 9999-12-31T23:59:59+00:00, if
// the given |secondsSinceEpoch| is too large, this call returns the maximum
// supported date.  timezoneName allows selecting a specific time zone by the
// tzdb name, for example "UTC" or "America/New_York".
std::string getDateTimeUint(uint64_t secondsSinceEpoch,
                            std::string_view timezoneName = "");

// Looks up a time zone once for reuse across repeated formatting calls.
// An empty timezoneName resolves the current local time zone.
// Returns nullptr if the time zone cannot be resolved.
const std::chrono::time_zone* getTimeZone(std::string_view timezoneName = "");

// Returns the tz-aware formatted date time string with millisecond precision
// Note that the maximum supported date is 9999-12-31T23:59:59+00:00, if
// the given |secondsSinceEpoch| is too large, we return the maximum supported
// date.
std::string getDateTimeUintMs(uint64_t milliSecondsSinceEpoch,
                              std::string_view timezoneName = "");

// Same as above using a pre-resolved time zone pointer (returns "" if null).
std::string getDateTimeUintMsInZone(uint64_t milliSecondsSinceEpoch,
                                    const std::chrono::time_zone* tz);

// Returns the tz-aware formatted date time string with microsecond precision
std::string getDateTimeUintUs(uint64_t microSecondsSinceEpoch,
                              std::string_view timezoneName = "");
std::string getDateTimeStdtime(std::chrono::system_clock::time_point timePoint,
                               std::string_view timezoneName = "");

/**
 * Returns the current Date, Time & the local Time Offset
 * information in a pair
 *
 * @param[in] bool - true if the time is to be returned in local time, false if
 * in UTC time
 *
 * @return std::pair<std::string, std::string>, which consist
 * of current DateTime & the TimeOffset strings respectively.
 */
std::pair<std::string, std::string> getDateTimeOffsetNow();

using usSinceEpoch = std::chrono::duration<int64_t, std::micro>;
std::optional<usSinceEpoch> dateStringToEpoch(std::string_view datetime);

/**
 * @brief Returns the datetime in ISO 8601 format
 *
 * @param[in] std::string_view the date of item manufacture in ISO 8601 format,
 *            either as YYYYMMDD or YYYYMMDDThhmmssZ
 * Ref: https://github.com/openbmc/phosphor-dbus-interfaces/blob/master/yaml/
 *      xyz/openbmc_project/Inventory/Decorator/Asset.interface.yaml#L16
 *
 * @return std::string which consist the datetime
 */
std::optional<std::string> getDateTimeIso8601(std::string_view datetime);

/**
 * @brief ProductionDate report
 */
void productionDateReport(crow::Response& res, const std::string& buildDate);

} // namespace time_utils
} // namespace redfish
