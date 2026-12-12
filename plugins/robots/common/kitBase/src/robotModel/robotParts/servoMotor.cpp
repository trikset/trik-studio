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

/// @file
/// @brief Implements the kit-independent servo motor robot part.

#include "kitBase/robotModel/robotParts/servoMotor.h"

using namespace kitBase::robotModel;
using namespace robotParts;

ServoMotor::ServoMotor(const DeviceInfo &info, const PortInfo &port)
	: Motor(info, port)
{
}

int ServoMotor::minControlRange() const
{
	return mMinControlRange;
}

int ServoMotor::maxControlRange() const
{
	return mMaxControlRange;
}
