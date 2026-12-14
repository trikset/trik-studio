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
/// @brief Declares the 2D model servo motor implementation.

#pragma once

#include <kitBase/robotModel/robotParts/servoMotor.h>

namespace twoDModel {

namespace engine {
class TwoDModelEngineInterface;
}

namespace robotModel {
namespace parts {

/// An implementation of the servo motor for the 2D model window. A servo holds its last commanded
/// position when powered off, so unlike an ordinary motor it must not be driven to zero power.
class ServoMotor : public kitBase::robotModel::robotParts::ServoMotor
{
	Q_OBJECT

public:
	ServoMotor(const kitBase::robotModel::DeviceInfo &info, const kitBase::robotModel::PortInfo &port,
		engine::TwoDModelEngineInterface &engine);

	void on(int speed) override;
	void stop() override;
	/// Keeps the last position and re-sends the current power through the engine so that power-off is
	/// serialized with the other motor commands across threads.
	void off() override;

private:
	engine::TwoDModelEngineInterface &mEngine;
};

}
}
}
