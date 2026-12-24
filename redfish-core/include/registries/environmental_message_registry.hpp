// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright OpenBMC Authors
#pragma once
/****************************************************************
 *                 READ THIS WARNING FIRST
 * This is an auto-generated header which contains definitions
 * for Redfish DMTF defined messages.
 * DO NOT modify this registry outside of running the
 * parse_registries.py script.  The definitions contained within
 * this file are owned by DMTF.  Any modifications to these files
 * should be first pushed to the relevant registry in the DMTF
 * github organization.
 ***************************************************************/
#include "registries.hpp"

#include <array>

// clang-format off

namespace redfish::registries
{
struct Environmental
{
static constexpr Header header = {
    "Copyright 2024-2026 DMTF. All rights reserved.",
    "#MessageRegistry.v1_9_0.MessageRegistry",
    1,
    5,
    1,
    "Environmental Message Registry",
    "en",
    "This registry defines messages related to environmental sensors, heating and cooling equipment, or other environmental conditions.",
    "Environmental",
    "DMTF",
};

static constexpr const char* url =
    "https://redfish.dmtf.org/registries/Environmental.1.5.1.json";

static constexpr std::array registry =
{
    MessageEntry{
        "CoolantConnectionPairReversed",
        {
            "Indicates that a supply and return pair of coolant connections are reversed.",
            "Coolant connector pair '%1' connections are reversed.",
            "Critical",
            1,
            {
                "string",
            },
            "Correct the reversed supply and return coolant connections.",
        }},
    MessageEntry{
        "CoolantConnectionsCorrected",
        {
            "Indicates that reversed coolant connections were corrected.",
            "Coolant connections '%1' were corrected.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "CoolantConnectionsReversed",
        {
            "Indicates that a supply and a return coolant connections are reversed.",
            "Coolant supply '%1' and return '%2' connections are reversed.",
            "Critical",
            2,
            {
                "string",
                "string",
            },
            "Correct the reversed supply and return coolant connections.",
        }},
    MessageEntry{
        "CoolingUnitGroupCritical",
        {
            "Indicates that a cooling unit group has a critical status.",
            "Cooling unit group '%1' is in a critical state.",
            "Critical",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "CoolingUnitGroupNormal",
        {
            "Indicates that a cooling unit group has returned to normal operations.",
            "Cooling unit group '%1' is operating normally.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "CoolingUnitGroupWarning",
        {
            "Indicates that a cooling unit group has a warning status.",
            "Cooling unit group '%1' is in a warning state.",
            "Warning",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "DewPointProximityCaution",
        {
            "Indicates that a temperature reading is below the lower caution dew point proximity threshold.",
            "Dew point proximity of %1 '%2' temperature of %3 degrees (C) is below the %4 degree caution threshold.",
            "Warning",
            4,
            {
                "string",
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "DewPointProximityCritical",
        {
            "Indicates that a temperature reading is below the lower critical dew point proximity threshold.",
            "Dew point proximity of %1 '%2' temperature of %3 degrees (C) is below the %4 degrees critical threshold.",
            "Critical",
            4,
            {
                "string",
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "DewPointProximityNoLongerCritical",
        {
            "Indicates that a temperature reading is no longer below the critical dew point proximity threshold, but remains below the caution threshold.",
            "Dew point proximity of %1 '%2' temperature of %3 degrees (C) no longer exceeds the critical level.",
            "OK",
            3,
            {
                "string",
                "number",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "DewPointProximityNormal",
        {
            "Indicates that a dew point proximity temperature reading is now within normal operating range.",
            "Dew point proximity of %1 '%2' temperature of %3 degrees (C) is normal.",
            "OK",
            3,
            {
                "string",
                "number",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "FanFailed",
        {
            "Indicates that a fan has failed.",
            "Fan '%1' has failed.",
            "Critical",
            1,
            {
                "string",
            },
            "Check the fan hardware and replace any faulty component.",
        }},
    MessageEntry{
        "FanGroupCritical",
        {
            "Indicates that a fan group has a critical status.",
            "Fan group '%1' is in a critical state.",
            "Critical",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FanGroupNormal",
        {
            "Indicates that a fan group has returned to normal operations.",
            "Fan group '%1' is operating normally.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FanGroupWarning",
        {
            "Indicates that a fan group has a warning status.",
            "Fan group '%1' is in a warning state.",
            "Warning",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FanInserted",
        {
            "Indicates that a fan was inserted or installed.",
            "Fan '%1' was inserted.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FanRemoved",
        {
            "Indicates that a fan was removed.",
            "Fan '%1' was removed.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FanRestored",
        {
            "Indicates that a fan was repaired or restored to normal operation.",
            "Fan '%1' was restored.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FanWarning",
        {
            "Indicates that a fan has a warning condition.",
            "Fan '%1' has a warning condition.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the fan hardware and replace any faulty component.",
        }},
    MessageEntry{
        "FilterInserted",
        {
            "Indicates that a filter was inserted or installed.",
            "Filter '%1' was inserted.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FilterRemoved",
        {
            "Indicates that a filter was removed.",
            "Filter '%1' was removed.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FilterRequiresService",
        {
            "Indicates that a filter requires service.",
            "Filter '%1' requires service.",
            "Warning",
            1,
            {
                "string",
            },
            "Replace the filter or filter media.",
        }},
    MessageEntry{
        "FilterRestored",
        {
            "Indicates that a filter was repaired or restored to normal operation.",
            "Filter '%1' was restored.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FilterSubsystemHealth",
        {
            "Indicates the health of the filter subsystem for the equipment.",
            "The filter subsystem health is %1.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FlowRateAboveLowerCriticalThreshold",
        {
            "Indicates that a flow rate reading is no longer below the lower critical threshold but is still outside of normal operating range.",
            "Flow rate '%1' reading of %2 L/min is now above the %3 lower critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateAboveLowerFatalThreshold",
        {
            "Indicates that a flow rate reading is no longer below the lower fatal threshold but is still outside of normal operating range.",
            "Flow rate '%1' reading of %2 L/min is now above the %3 lower fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateAboveUpperCautionThreshold",
        {
            "Indicates that a flow rate reading is above the upper caution threshold.",
            "Flow rate '%1' reading of %2 L/min is above the %3 upper caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateAboveUpperCriticalThreshold",
        {
            "Indicates that a flow rate reading is above the upper critical threshold.",
            "Flow rate '%1' reading of %2 L/min is above the %3 upper critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateAboveUpperFatalThreshold",
        {
            "Indicates that a flow rate reading is above the upper fatal threshold.",
            "Flow rate '%1' reading of %2 L/min is above the %3 upper fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateBelowLowerCautionThreshold",
        {
            "Indicates that a flow rate reading is below the lower caution threshold.",
            "Flow rate '%1' reading of %2 L/min is below the %3 lower caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateBelowLowerCriticalThreshold",
        {
            "Indicates that a flow rate reading is below the lower critical threshold.",
            "Flow rate '%1' reading of %2 L/min is below the %3 lower critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateBelowLowerFatalThreshold",
        {
            "Indicates that a flow rate reading is below the lower fatal threshold.",
            "Flow rate '%1' reading of %2 L/min is below the %3 lower fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateBelowUpperCriticalThreshold",
        {
            "Indicates that a flow rate reading is no longer above the upper critical threshold but is still outside of normal operating range.",
            "Flow rate '%1' reading of %2 L/min is now below the %3 upper critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateBelowUpperFatalThreshold",
        {
            "Indicates that a flow rate reading is no longer above the upper fatal threshold but is still outside of normal operating range.",
            "Flow rate '%1' reading of %2 L/min is now below the %3 upper fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateCritical",
        {
            "Indicates that a flow rate reading exceeds an internal critical level.",
            "Flow rate '%1' reading of %2 L/min exceeds the critical level.",
            "Critical",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateFatal",
        {
            "Indicates that a flow rate reading exceeds an internal fatal level or flow rate reading is zero (0).",
            "Flow rate '%1' reading of %2 L/min exceeds the fatal level.",
            "Critical",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateNoLongerCritical",
        {
            "Indicates that a flow rate reading no longer exceeds an internal critical level but still exceeds an internal warning level.",
            "Flow rate '%1' reading of %2 L/min no longer exceeds the critical level.",
            "Warning",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateNoLongerFatal",
        {
            "Indicates that a flow rate reading is no longer exceeds an internal fatal level but is still exceeds an internal critical level.",
            "Flow rate '%1' reading of %2 L/min no longer exceeds the fatal level.",
            "Critical",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FlowRateNormal",
        {
            "Indicates that a flow rate reading is now within normal operating range.",
            "Flow rate '%1' reading of %2 L/min is within normal operating range.",
            "OK",
            2,
            {
                "string",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "FlowRateWarning",
        {
            "Indicates that a flow rate reading exceeds an internal warning level.",
            "Flow rate '%1' reading of %2 L/min exceeds the warning level.",
            "Warning",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelAboveLowerCriticalThreshold",
        {
            "Indicates that a fluid level reading is no longer below the lower critical threshold but is still outside of normal operating range.",
            "Fluid level '%1' reading of %2 percent is now above the %3 lower critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelAboveLowerFatalThreshold",
        {
            "Indicates that a fluid level reading is no longer below the lower fatal threshold but is still outside of normal operating range.",
            "Fluid level '%1' reading of %2 percent is now above the %3 lower fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelAboveUpperCautionThreshold",
        {
            "Indicates that a fluid level reading is above the upper caution threshold.",
            "Fluid level '%1' reading of %2 percent is above the %3 upper caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelAboveUpperCriticalThreshold",
        {
            "Indicates that a fluid level reading is above the upper critical threshold.",
            "Fluid level '%1' reading of %2 percent is above the %3 upper critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelAboveUpperFatalThreshold",
        {
            "Indicates that a fluid level reading is above the upper fatal threshold.",
            "Fluid level '%1' reading of %2 percent is above the %3 upper fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelBelowLowerCautionThreshold",
        {
            "Indicates that a fluid level reading is below the lower caution threshold.",
            "Fluid level '%1' reading of %2 percent is below the %3 lower caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelBelowLowerCriticalThreshold",
        {
            "Indicates that a fluid level reading is below the lower critical threshold.",
            "Fluid level '%1' reading of %2 percent is below the %3 lower critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelBelowLowerFatalThreshold",
        {
            "Indicates that a fluid level reading is below the lower fatal threshold.",
            "Fluid level '%1' reading of %2 percent is below the %3 lower fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelBelowUpperCriticalThreshold",
        {
            "Indicates that a fluid level reading is no longer above the upper critical threshold but is still outside of normal operating range.",
            "Fluid level '%1' reading of %2 percent is now below the %3 upper critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelBelowUpperFatalThreshold",
        {
            "Indicates that a fluid level reading is no longer above the upper fatal threshold but is still outside of normal operating range.",
            "Fluid level '%1' reading of %2 percent is now below the %3 upper fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelCritical",
        {
            "Indicates that a fluid level reading violates an internal critical level.",
            "Fluid level '%1' reading violates the critical level.",
            "Critical",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelNoLongerCritical",
        {
            "Indicates that a fluid level reading no longer violates an internal critical level but still violates an internal warning level.",
            "Fluid level '%1' reading no longer violates the critical level.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidLevelNormal",
        {
            "Indicates that a fluid level reading is now within normal operating range.",
            "Fluid level '%1' reading is within normal operating range.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FluidLevelWarning",
        {
            "Indicates that a fluid level reading violates an internal warning level.",
            "Fluid level '%1' reading violates the warning level.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidQualityCritical",
        {
            "Indicates that a fluid quality reading exceeds an internal critical level.",
            "Fluid quality '%1' reading exceeds the critical level.",
            "Critical",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidQualityNoLongerCritical",
        {
            "Indicates that a fluid quality reading no longer exceeds an internal critical level but still exceeds an internal warning level.",
            "Fluid quality '%1' reading no longer exceeds the critical level.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "FluidQualityNormal",
        {
            "Indicates that a fluid quality reading is now within normal operating range.",
            "Fluid quality '%1' reading is within normal operating range.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "FluidQualityWarning",
        {
            "Indicates that a fluid quality reading exceeds an internal warning level.",
            "Fluid quality '%1' reading exceeds the warning level.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityAboveLowerCriticalThreshold",
        {
            "Indicates that a humidity reading is no longer below the lower critical threshold but is still outside of normal operating range.",
            "Humidity '%1' reading of %2 percent is now above the %3 lower critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityAboveUpperCautionThreshold",
        {
            "Indicates that a humidity reading is above the upper caution threshold.",
            "Humidity '%1' reading of %2 percent is above the %3 upper caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityAboveUpperCriticalThreshold",
        {
            "Indicates that a humidity reading is above the upper critical threshold.",
            "Humidity '%1' reading of %2 percent is above the %3 upper critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityBelowLowerCautionThreshold",
        {
            "Indicates that a humidity reading is below the lower caution threshold.",
            "Humidity '%1' reading of %2 percent is below the %3 lower caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityBelowLowerCriticalThreshold",
        {
            "Indicates that a humidity reading is below the lower critical threshold.",
            "Humidity '%1' reading of %2 percent is below the %3 lower critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityBelowUpperCriticalThreshold",
        {
            "Indicates that a humidity reading is no longer above the upper critical threshold but is still outside of normal operating range.",
            "Humidity '%1' reading of %2 percent is now below the %3 upper critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "HumidityNormal",
        {
            "Indicates that a humidity reading is now within normal operating range.",
            "Humidity '%1' reading of %2 percent is within normal operating range.",
            "OK",
            2,
            {
                "string",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "LeakDetectedCritical",
        {
            "Indicates that a leak detector is in a critical state.",
            "Leak detector '%1' reports a critical level leak.",
            "Critical",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "LeakDetectedNormal",
        {
            "Indicates that a leak detector is within normal operating range.",
            "Leak detector '%1' has returned to normal.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "LeakDetectedWarning",
        {
            "Indicates that a leak detector is in a warning state.",
            "Leak detector '%1' reports a warning level leak.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "LeakDetectorConnected",
        {
            "Indicates that an external leak detector was connected.",
            "Leak detector '%1' was connected.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "LeakDetectorDisconnected",
        {
            "Indicates that an external leak detector was disconnected.",
            "Leak detector '%1' was disconnected.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the leak detector connection or re-connect the leak detector.",
        }},
    MessageEntry{
        "LeakDetectorFailure",
        {
            "Indicates that the service cannot communicate with a leak detector or detected a failure.",
            "Leak detector '%1' failed.",
            "Warning",
            1,
            {
                "string",
            },
            "Check the leak detector hardware or connection.",
        }},
    MessageEntry{
        "LeakDetectorRestored",
        {
            "Indicates that a leak detector was repaired or communications were restored.",
            "Leak detector '%1' was restored.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "PressureAboveLowerCriticalThreshold",
        {
            "Indicates that a pressure reading is no longer below the lower critical threshold but is still outside of normal operating range.",
            "Pressure '%1' reading of %2 kPa is now above the %3 lower critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureAboveLowerFatalThreshold",
        {
            "Indicates that a pressure reading is no longer below the lower fatal threshold but is still outside of normal operating range.",
            "Pressure '%1' reading of %2 kPa is now above the %3 lower fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureAboveUpperCautionThreshold",
        {
            "Indicates that a pressure reading is above the upper caution threshold.",
            "Pressure '%1' reading of %2 kPa is above the %3 upper caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureAboveUpperCriticalThreshold",
        {
            "Indicates that a pressure reading is above the upper critical threshold.",
            "Pressure '%1' reading of %2 kPa is above the %3 upper critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureAboveUpperFatalThreshold",
        {
            "Indicates that a pressure reading is above the upper fatal threshold.",
            "Pressure '%1' reading of %2 kPa is above the %3 upper fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureBelowLowerCautionThreshold",
        {
            "Indicates that a pressure reading is below the lower caution threshold.",
            "Pressure '%1' reading of %2 kPa is below the %3 lower caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureBelowLowerCriticalThreshold",
        {
            "Indicates that a pressure reading is below the lower critical threshold.",
            "Pressure '%1' reading of %2 kPa is below the %3 lower critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureBelowLowerFatalThreshold",
        {
            "Indicates that a pressure reading is below the lower fatal threshold.",
            "Pressure '%1' reading of %2 kPa is below the %3 lower fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureBelowUpperCriticalThreshold",
        {
            "Indicates that a pressure reading is no longer above the upper critical threshold but is still outside of normal operating range.",
            "Pressure '%1' reading of %2 kPa is now below the %3 upper critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureBelowUpperFatalThreshold",
        {
            "Indicates that a pressure reading is no longer above the upper fatal threshold but is still outside of normal operating range.",
            "Pressure '%1' reading of %2 kPa is now below the %3 upper fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureCritical",
        {
            "Indicates that a pressure reading exceeds an internal critical level.",
            "Pressure '%1' reading of %2 kPa exceeds the critical level.",
            "Critical",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureNoLongerCritical",
        {
            "Indicates that a pressure reading no longer violates an internal critical level but still violates an internal warning level.",
            "Pressure '%1' reading of %2 kPa no longer violates the critical level.",
            "Warning",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PressureNormal",
        {
            "Indicates that a pressure reading is now within normal operating range.",
            "Pressure '%1' reading of %2 kPa is within normal operating range.",
            "OK",
            2,
            {
                "string",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "PressureWarning",
        {
            "Indicates that a pressure reading exceeds an internal warning level.",
            "Pressure '%1' reading of %2 kPa exceeds the warning level.",
            "Warning",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "PrimaryCoolantConnectorSubsystemHealth",
        {
            "Indicates the health of the primary coolant connector subsystem for the equipment.",
            "The primary coolant connector subsystem health is %1.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "PumpFailed",
        {
            "Indicates that a pump has failed.",
            "Pump '%1' has failed.",
            "Critical",
            1,
            {
                "string",
            },
            "Check the pump hardware and replace any faulty component.",
        }},
    MessageEntry{
        "PumpInserted",
        {
            "Indicates that a pump was inserted or installed.",
            "Pump '%1' was inserted.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "PumpRemoved",
        {
            "Indicates that a pump was removed.",
            "Pump '%1' was removed.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "PumpRestored",
        {
            "Indicates that a pump was repaired or restored to normal operation.",
            "Pump '%1' was restored.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "PumpSubsystemHealth",
        {
            "Indicates the health of the pump subsystem for the equipment.",
            "The pump subsystem health is %1.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "ReservoirSubsystemHealth",
        {
            "Indicates the health of the reservoir subsystem for the equipment.",
            "The reservoir subsystem health is %1.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "SecondaryCoolantConnectorSubsystemHealth",
        {
            "Indicates the health of the secondary coolant connector subsystem for the equipment.",
            "The secondary coolant connector subsystem health is %1.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "TemperatureAboveLowerCriticalThreshold",
        {
            "Indicates that a temperature reading is no longer below the lower critical threshold but is still outside of normal operating range.",
            "Temperature '%1' reading of %2 degrees (C) is now above the %3 lower critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureAboveLowerFatalThreshold",
        {
            "Indicates that a temperature reading is no longer below the lower fatal threshold but is still outside of normal operating range.",
            "Temperature '%1' reading of %2 degrees (C) is now above the %3 lower fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureAboveUpperCautionThreshold",
        {
            "Indicates that a temperature reading is above the upper caution threshold.",
            "Temperature '%1' reading of %2 degrees (C) is above the %3 upper caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureAboveUpperCriticalThreshold",
        {
            "Indicates that a temperature reading is above the upper critical threshold.",
            "Temperature '%1' reading of %2 degrees (C) is above the %3 upper critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureAboveUpperFatalThreshold",
        {
            "Indicates that a temperature reading is above the upper fatal threshold.",
            "Temperature '%1' reading of %2 degrees (C) is above the %3 upper fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureBelowLowerCautionThreshold",
        {
            "Indicates that a temperature reading is below the lower caution threshold.",
            "Temperature '%1' reading of %2 degrees (C) is below the %3 lower caution threshold.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureBelowLowerCriticalThreshold",
        {
            "Indicates that a temperature reading is below the lower critical threshold.",
            "Temperature '%1' reading of %2 degrees (C) is below the %3 lower critical threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureBelowLowerFatalThreshold",
        {
            "Indicates that a temperature reading is below the lower fatal threshold.",
            "Temperature '%1' reading of %2 degrees (C) is below the %3 lower fatal threshold.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureBelowUpperCriticalThreshold",
        {
            "Indicates that a temperature reading is no longer above the upper critical threshold but is still outside of normal operating range.",
            "Temperature '%1' reading of %2 degrees (C) is now below the %3 upper critical threshold but remains outside of normal range.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureBelowUpperFatalThreshold",
        {
            "Indicates that a temperature reading is no longer above the upper fatal threshold but is still outside of normal operating range.",
            "Temperature '%1' reading of %2 degrees (C) is now below the %3 upper fatal threshold but remains outside of normal range.",
            "Critical",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureCritical",
        {
            "Indicates that a temperature reading exceeds an internal critical level.",
            "Temperature '%1' reading of %2 degrees (C) exceeds the critical level.",
            "Critical",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureNoLongerCritical",
        {
            "Indicates that a temperature reading no longer exceeds an internal critical level but still exceeds an internal warning level.",
            "Temperature '%1' reading of %2 degrees (C) no longer exceeds the critical level.",
            "Warning",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "TemperatureNormal",
        {
            "Indicates that a temperature reading is now within normal operating range.",
            "Temperature '%1' reading of %2 degrees (C) is within normal operating range.",
            "OK",
            2,
            {
                "string",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "TemperatureWarning",
        {
            "Indicates that a temperature reading exceeds an internal warning level.",
            "Temperature '%1' reading of %2 degrees (C) exceeds the warning level.",
            "Warning",
            2,
            {
                "string",
                "number",
            },
            "Check the condition of the resource listed in OriginOfCondition.",
        }},
    MessageEntry{
        "ValveClosed",
        {
            "Indicates that a valve was closed.",
            "Valve '%1' was closed.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "ValveOpened",
        {
            "Indicates that a valve was opened.",
            "Valve '%1' was opened.",
            "OK",
            1,
            {
                "string",
            },
            "None.",
        }},
    MessageEntry{
        "ValvePositionChanged",
        {
            "Indicates that the position of a valve was changed.",
            "Valve '%1' was changed to %1 percent open.",
            "OK",
            2,
            {
                "string",
                "number",
            },
            "None.",
        }},
    MessageEntry{
        "ValveUnableToReachSetPoint",
        {
            "Indicates that a valve is stuck or otherwise unable to reach the desired position.",
            "Valve '%1' is unable to reach the desired set point.",
            "Warning",
            1,
            {
                "string",
            },
            "Cycle the valve to a different position.  Inspect the valve, control unit, motor, or other components.",
        }},
    MessageEntry{
        "ValveUnableToReachSetPointPercent",
        {
            "Indicates that a valve is stuck or otherwise unable to reach the desired percent open position.",
            "Valve '%1' is unable to reach the desired %2 percent open set point and is currently at %3 percent open.",
            "Warning",
            3,
            {
                "string",
                "number",
                "number",
            },
            "Cycle the valve to a different position.  Inspect the valve, control unit, motor, or other components.",
        }},

};

enum class Index
{
    coolantConnectionPairReversed = 0,
    coolantConnectionsCorrected = 1,
    coolantConnectionsReversed = 2,
    coolingUnitGroupCritical = 3,
    coolingUnitGroupNormal = 4,
    coolingUnitGroupWarning = 5,
    dewPointProximityCaution = 6,
    dewPointProximityCritical = 7,
    dewPointProximityNoLongerCritical = 8,
    dewPointProximityNormal = 9,
    fanFailed = 10,
    fanGroupCritical = 11,
    fanGroupNormal = 12,
    fanGroupWarning = 13,
    fanInserted = 14,
    fanRemoved = 15,
    fanRestored = 16,
    fanWarning = 17,
    filterInserted = 18,
    filterRemoved = 19,
    filterRequiresService = 20,
    filterRestored = 21,
    filterSubsystemHealth = 22,
    flowRateAboveLowerCriticalThreshold = 23,
    flowRateAboveLowerFatalThreshold = 24,
    flowRateAboveUpperCautionThreshold = 25,
    flowRateAboveUpperCriticalThreshold = 26,
    flowRateAboveUpperFatalThreshold = 27,
    flowRateBelowLowerCautionThreshold = 28,
    flowRateBelowLowerCriticalThreshold = 29,
    flowRateBelowLowerFatalThreshold = 30,
    flowRateBelowUpperCriticalThreshold = 31,
    flowRateBelowUpperFatalThreshold = 32,
    flowRateCritical = 33,
    flowRateFatal = 34,
    flowRateNoLongerCritical = 35,
    flowRateNoLongerFatal = 36,
    flowRateNormal = 37,
    flowRateWarning = 38,
    fluidLevelAboveLowerCriticalThreshold = 39,
    fluidLevelAboveLowerFatalThreshold = 40,
    fluidLevelAboveUpperCautionThreshold = 41,
    fluidLevelAboveUpperCriticalThreshold = 42,
    fluidLevelAboveUpperFatalThreshold = 43,
    fluidLevelBelowLowerCautionThreshold = 44,
    fluidLevelBelowLowerCriticalThreshold = 45,
    fluidLevelBelowLowerFatalThreshold = 46,
    fluidLevelBelowUpperCriticalThreshold = 47,
    fluidLevelBelowUpperFatalThreshold = 48,
    fluidLevelCritical = 49,
    fluidLevelNoLongerCritical = 50,
    fluidLevelNormal = 51,
    fluidLevelWarning = 52,
    fluidQualityCritical = 53,
    fluidQualityNoLongerCritical = 54,
    fluidQualityNormal = 55,
    fluidQualityWarning = 56,
    humidityAboveLowerCriticalThreshold = 57,
    humidityAboveUpperCautionThreshold = 58,
    humidityAboveUpperCriticalThreshold = 59,
    humidityBelowLowerCautionThreshold = 60,
    humidityBelowLowerCriticalThreshold = 61,
    humidityBelowUpperCriticalThreshold = 62,
    humidityNormal = 63,
    leakDetectedCritical = 64,
    leakDetectedNormal = 65,
    leakDetectedWarning = 66,
    leakDetectorConnected = 67,
    leakDetectorDisconnected = 68,
    leakDetectorFailure = 69,
    leakDetectorRestored = 70,
    pressureAboveLowerCriticalThreshold = 71,
    pressureAboveLowerFatalThreshold = 72,
    pressureAboveUpperCautionThreshold = 73,
    pressureAboveUpperCriticalThreshold = 74,
    pressureAboveUpperFatalThreshold = 75,
    pressureBelowLowerCautionThreshold = 76,
    pressureBelowLowerCriticalThreshold = 77,
    pressureBelowLowerFatalThreshold = 78,
    pressureBelowUpperCriticalThreshold = 79,
    pressureBelowUpperFatalThreshold = 80,
    pressureCritical = 81,
    pressureNoLongerCritical = 82,
    pressureNormal = 83,
    pressureWarning = 84,
    primaryCoolantConnectorSubsystemHealth = 85,
    pumpFailed = 86,
    pumpInserted = 87,
    pumpRemoved = 88,
    pumpRestored = 89,
    pumpSubsystemHealth = 90,
    reservoirSubsystemHealth = 91,
    secondaryCoolantConnectorSubsystemHealth = 92,
    temperatureAboveLowerCriticalThreshold = 93,
    temperatureAboveLowerFatalThreshold = 94,
    temperatureAboveUpperCautionThreshold = 95,
    temperatureAboveUpperCriticalThreshold = 96,
    temperatureAboveUpperFatalThreshold = 97,
    temperatureBelowLowerCautionThreshold = 98,
    temperatureBelowLowerCriticalThreshold = 99,
    temperatureBelowLowerFatalThreshold = 100,
    temperatureBelowUpperCriticalThreshold = 101,
    temperatureBelowUpperFatalThreshold = 102,
    temperatureCritical = 103,
    temperatureNoLongerCritical = 104,
    temperatureNormal = 105,
    temperatureWarning = 106,
    valveClosed = 107,
    valveOpened = 108,
    valvePositionChanged = 109,
    valveUnableToReachSetPoint = 110,
    valveUnableToReachSetPointPercent = 111,
};
}; // struct environmental

[[gnu::constructor]] inline void registerEnvironmental()
{ registerRegistry<Environmental>(); }

} // namespace redfish::registries
