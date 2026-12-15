/* Copyright 2026 CyberTech Labs Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License. */

#include "trikKitInterpreterCommon/trikEmulation/trikbatteryemu.h"

static constexpr float chargedVoltageVolts = 12.1f;
static constexpr float adcReferenceVolts = 3.3f;
static constexpr float dividerUpperResistor = 7.15f;
static constexpr float dividerLowerResistor = 2.37f;
static constexpr float adcMaxValue = 1023.0f;

float trik::TrikBatteryEmu::readVoltage()
{
	return chargedVoltageVolts;
}

float trik::TrikBatteryEmu::readRawDataVoltage()
{
	// Inverse of the conversion in trikControl::Battery::readVoltage() on the robot.
	return chargedVoltageVolts
			/ (adcReferenceVolts * (dividerUpperResistor + dividerLowerResistor) / dividerLowerResistor)
			* adcMaxValue;
}
