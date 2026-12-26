/* Copyright 2013-2016 CyberTech Labs Ltd.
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

#include "twoDModel/robotModel/twoDRobotModel.h"

#include <qrkernel/exception/exception.h>

#include <kitBase/robotModel/robotParts/servoMotor.h>

#include "twoDModel/robotModel/parts/button.h"
#include "twoDModel/robotModel/parts/colorSensorFull.h"
#include "twoDModel/robotModel/parts/colorSensorPassive.h"
#include "twoDModel/robotModel/parts/colorSensorRed.h"
#include "twoDModel/robotModel/parts/colorSensorGreen.h"
#include "twoDModel/robotModel/parts/colorSensorBlue.h"
#include "twoDModel/robotModel/parts/colorSensorAmbient.h"
#include "twoDModel/robotModel/parts/colorSensorReflected.h"
#include "twoDModel/robotModel/parts/colorSensorRaw.h"
#include "twoDModel/robotModel/parts/display.h"
#include "twoDModel/robotModel/parts/encoderSensor.h"
#include "twoDModel/robotModel/parts/lightSensor.h"
#include "twoDModel/robotModel/parts/motor.h"
#include "twoDModel/robotModel/parts/servoMotor.h"
#include "twoDModel/robotModel/parts/rangeSensor.h"
#include "twoDModel/robotModel/parts/touchSensor.h"
#include "twoDModel/robotModel/parts/gyroscope.h"
#include "twoDModel/robotModel/parts/accelerometer.h"
#include "twoDModel/robotModel/parts/marker.h"
#include "twoDModel/robotModel/parts/lidar.h"

#include "twoDModel/engine/twoDModelEngineInterface.h"
#include "twoDModel/engine/model/constants.h"

const int updateInterval = 20;

using namespace twoDModel::robotModel;
using namespace kitBase::robotModel;

TwoDRobotModel::TwoDRobotModel(const RobotModelInterface &realModel)
	: CommonRobotModel(realModel.kitId(), realModel.robotId())
	, mRealModel(&realModel)
{
	for (auto &&port : realModel.availablePorts()) {
		if (!port.name().toLower().contains("gamepad")) {
			addAllowedConnection(port, realModel.allowedDevices(port));
		}
	}

	addAllowedConnection(PortInfo("MarkerPort", output), {markerInfo()});
}

TwoDRobotModel::TwoDRobotModel(const QString &robotId)
	: CommonRobotModel("", robotId)
{
}

QString TwoDRobotModel::name() const
{
	return "TwoDRobotModelFor" + mRealModel->name();
}

QString TwoDRobotModel::friendlyName() const
{
	QRegExp versionRegExp("\\(v.*\\)");
	const int pos = versionRegExp.indexIn(mRealModel->friendlyName());
	if (pos == -1) {
		return tr("2D Model");
	}

	return tr("2D Model") + " " + versionRegExp.capturedTexts().at(0);
}

bool TwoDRobotModel::needsConnection() const
{
	return false;
}

int TwoDRobotModel::updateIntervalForInterpretation() const
{
	return updateInterval;
}

utils::TimelineInterface &TwoDRobotModel::timeline()
{
	return mEngine->modelTimeline();
}

QList<PortInfo> TwoDRobotModel::configurablePorts() const
{
	return mRealModel->configurablePorts();
}

QList<DeviceInfo> TwoDRobotModel::convertibleBases() const
{
	return mRealModel->convertibleBases();
}

int TwoDRobotModel::priority() const
{
	return 10; // The highest priority in all kits.
}

twoDModel::engine::TwoDModelEngineInterface *TwoDRobotModel::engine()
{
	return mEngine;
}

void TwoDRobotModel::setEngine(engine::TwoDModelEngineInterface &engine)
{
	mEngine = &engine;
}

QPolygonF TwoDRobotModel::collidingPolygon() const
{
	return {QRectF({0, 0}, size())};
}

qreal TwoDRobotModel::restitution() const
{
	return 0.6f;
}

qreal TwoDRobotModel::linearDamping() const
{
	return 1.0f;
}

qreal TwoDRobotModel::angularDamping() const
{
	return 1.0f;
}

qreal TwoDRobotModel::wheelRestitution() const
{
	return 0.5f;
}

qreal TwoDRobotModel::wheelFriction() const
{
	return 1.0f;
}

qreal TwoDRobotModel::wheelMass() const
{
	return 0.1f;
}

QSizeF TwoDRobotModel::size() const
{
	return {50, 50};
}

QPointF TwoDRobotModel::robotCenter() const
{
	return {size().width() / 2, size().height() / 2};
}

QSizeF TwoDRobotModel::wheelSize() const
{
	return {robotWheelDiameterInPx, robotWheelDiameterInPx / 2};
}

bool TwoDRobotModel::wheelIsCapsule() const
{
	return false;
}

QPointF TwoDRobotModel::rotationCenter() const
{
	const auto &wheelsPos = wheelsPosition();
	if (wheelsPos.size() < 2) {
		return robotCenter();
	}
	return (wheelsPos[0] + wheelsPos[1]) / 2;
}

QPair<qreal, int> TwoDRobotModel::rangeSensorAngleAndDistance(const kitBase::robotModel::DeviceInfo &deviceType) const
{
	return deviceType.isA<robotParts::RangeSensor>() ? QPair<qreal, int>(20, 255) : QPair<qreal, int>(0, 0);
}

robotParts::Device *TwoDRobotModel::createDevice(const PortInfo &port, const DeviceInfo &deviceInfo)
{
	if (deviceInfo.isA<robotParts::Button>()) {
		const auto codes = buttonCodes();
		return new parts::Button(deviceInfo, port, codes[port.name() + "Button"], *mEngine);
	}

	if (deviceInfo.isA<robotParts::ServoMotor>()) {
		return new parts::ServoMotor(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::Motor>()) {
		return new parts::Motor(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::EncoderSensor>()) {
		return new parts::EncoderSensor(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::TouchSensor>()) {
		return new parts::TouchSensor(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::RangeSensor>()) {
		return new parts::RangeSensor(deviceInfo, port, *mEngine, rangeSensorAngleAndDistance(deviceInfo));
	}

	if (deviceInfo.isA<robotParts::LightSensor>()) {
		return new parts::LightSensor(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorPassive>()) {
		return new parts::ColorSensorPassive(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorFull>()) {
		return new parts::ColorSensorFull(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorRed>()) {
		return new parts::ColorSensorRed(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorGreen>()) {
		return new parts::ColorSensorGreen(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorBlue>()) {
		return new parts::ColorSensorBlue(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorAmbient>()) {
		return new parts::ColorSensorAmbient(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorReflected>()) {
		return new parts::ColorSensorReflected(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::ColorSensorRaw>()) {
		return new parts::ColorSensorRaw(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::GyroscopeSensor>()) {
		return new parts::Gyroscope(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::AccelerometerSensor>()) {
		return new parts::Accelerometer(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA(markerInfo())) {
		return new parts::Marker(deviceInfo, port, *mEngine);
	}

	if (deviceInfo.isA<robotParts::LidarSensor>()) {
		return new parts::Lidar(deviceInfo, port, *mEngine, rangeSensorAngleAndDistance(deviceInfo));
	}

	return CommonRobotModel::createDevice(port, deviceInfo);
}

DeviceInfo TwoDRobotModel::markerInfo() const
{
	return DeviceInfo::create<parts::Marker>();
}

void TwoDRobotModel::rereadSettings()
{
	Q_EMIT settingsChanged();
}
