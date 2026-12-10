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
/// @brief Declares the kit-independent servo motor robot part.

#pragma once

#include <kitBase/robotModel/robotParts/motor.h>

#include "kitBase/kitBaseDeclSpec.h"

namespace kitBase {
namespace robotModel {
namespace robotParts {

/// Base class for servo motors. A servo is still a motor, but a distinct kind: it lets arbitrary code tell
/// servo-capable ports apart from ordinary power motors.
class ROBOTS_KIT_BASE_EXPORT ServoMotor : public Motor
{
	Q_OBJECT
	Q_CLASSINFO("name", "servo")
	Q_CLASSINFO("friendlyName", tr("Servo Motor"))

	Q_PROPERTY(int minControlRange READ minControlRange)
	Q_PROPERTY(int maxControlRange READ maxControlRange)

public:
	/// Constructor.
	ServoMotor(const DeviceInfo &info, const PortInfo &port);

	/// Returns the minimal control value accepted by this servo.
	int minControlRange() const;

	/// Returns the maximal control value accepted by this servo.
	int maxControlRange() const;

private:
	int mMinControlRange = 0;
	int mMaxControlRange = 100;
};

}
}
}
