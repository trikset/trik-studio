/* Copyright 2016-2017 CyberTech Labs Ltd.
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

#pragma once

#include <trikControl/motorInterface.h>

#include <kitBase/robotModel/robotParts/motor.h>

namespace trik {

class TrikMotorEmu : public trikControl::MotorInterface
{
	Q_OBJECT

	// DeviceInterface interface
public:
	explicit TrikMotorEmu(kitBase::robotModel::robotParts::Motor *motor);

	Status status() const override
	{
		return Status::ready;
	}

	// MotorInterface interface
public:
	int minControl() const override
	{
		return -100;
	}
	int maxControl() const override
	{
		return 100;
	}

	Q_INVOKABLE int power() const override;

	Q_INVOKABLE int period() const;

public Q_SLOTS:
	void setPower(int power, bool constrain) override;
	void powerOff() override;
	void brake(int durationMs = 500) override; // NOLINT(google-default-arguments)
	void setPeriod(int uSec = 20000) override; // NOLINT(google-default-arguments)

private:
	kitBase::robotModel::robotParts::Motor *mMotor;
};

}
