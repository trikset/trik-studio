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
/// @brief Implements the 2D model servo motor.

#include "twoDModel/robotModel/parts/servoMotor.h"

#include "twoDModel/engine/twoDModelEngineInterface.h"

using namespace twoDModel::robotModel::parts;

ServoMotor::ServoMotor(const kitBase::robotModel::DeviceInfo &info, const kitBase::robotModel::PortInfo &port,
	engine::TwoDModelEngineInterface &engine)
	: kitBase::robotModel::robotParts::ServoMotor(info, port)
	, mEngine(engine)
{
}

void ServoMotor::on(int speed)
{
	kitBase::robotModel::robotParts::ServoMotor::on(speed);
	mEngine.setServoPower(port(), speed);
}

void ServoMotor::stop()
{
	on(0);
}

void ServoMotor::off()
{
	// A servo keeps its last position when powered off, so the commanded power does not change; re-send the
	// model's current power through the engine so power-off is serialized with ordinary motor commands
	// across threads without overwriting the design-time state with the part's stale power.
	mEngine.setServoPower(port(), mEngine.servoPower(port()));
}
