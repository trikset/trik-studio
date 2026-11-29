/* Copyright 2007-2015 QReal Research Group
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

#include "twoDModel/engine/model/robotModel.h"
#include <qmath.h>
#include <QtCore/QtMath>
#include <QtGui/QTransform>
#include <qrutils/mathUtils/math.h>
#include <kitBase/robotModel/robotParts/encoderSensor.h>
#include <kitBase/robotModel/robotParts/motor.h>
#include <kitBase/robotModel/robotParts/rangeSensor.h>
#include <kitBase/robotModel/robotParts/servoMotor.h>

#include "twoDModel/engine/model/constants.h"
#include "twoDModel/engine/model/settings.h"
#include "twoDModel/engine/model/timeline.h"
#include "twoDModel/engine/model/metricCoordinateSystem.h"
#include "twoDModel/engine/model/twoDModelRobotParameters.h"
#include "physics/physicsEngineBase.h"
#include "twoDModel/engine/model/aliasConfiguration.h"
#include "src/engine/items/startPosition.h"

using namespace twoDModel::model;
using namespace kitBase::robotModel;
using namespace kitBase::robotModel::robotParts;

const int positionStampsCount = 50;

RobotModel::RobotModel(robotModel::TwoDRobotModel &robotModel, Settings *settings,
	twoDModel::model::MetricCoordinateSystem *metricSystem, QObject *parent)
	: QObject(parent)
	, mSettings(settings)
	, mRobotModel(robotModel)
	, mRobotModelParameters(new TwoDRobotModelParameters(mRobotModel, this))
	, mAliasConfiguration(new twoDModel::model::AliasConfiguration(mRobotModel))
	, mSensorsConfiguration(new twoDModel::model::SensorsConfiguration(metricSystem, mAliasConfiguration,
		  robotModel.robotId(), parameters()->size(), this))
	, mGripperConfiguration(new twoDModel::model::GripperConfiguration(metricSystem, this))
	, mMarker(Qt::transparent)
	, mPosStamps(positionStampsCount)
	, mStartPositionMarker(new items::StartPosition(metricSystem, parameters()->size()))
	, mMetricSystem(metricSystem)
{
	connect(this, &RobotModel::sizeChanged, mStartPositionMarker, &twoDModel::items::StartPosition::onSizeUpdated);
	connect(this, &RobotModel::sizeChanged, mSensorsConfiguration,
		&twoDModel::model::SensorsConfiguration::onSizeUpdated);
	reinit();
}

RobotModel::~RobotModel() = default;

void RobotModel::reinitMotors()
{
	mMotors.clear();
	for (auto &&device : mRobotModel.configuration().devices()) {
		if (device->deviceInfo().isA<robotParts::Motor>()) {
			const auto wheelDiameter = mRobotModelParameters->wheelDiameter();
			initMotor(static_cast<int>(wheelDiameter / 2), 0, 0, device->port(), false);
		}
	}

	// The device configuration is applied only when a run starts, so a gripper that existed at design
	// time may not have seeded its command yet. Give it the design-time state once; later runs keep
	// the last commanded opening.
	for (auto const &port : mGripperConfiguration->ports()) {
		if (!mServoPower.contains(port)) {
			mServoPower[port] = static_cast<int>(qBound(0.0, mGripperConfiguration->state(port), 100.0));
		}
	}
}

void RobotModel::reinit()
{
	reinitMotors();
	mMarker = Qt::transparent;
	mBeepTime = 0;
	mDeltaDegreesOfAngle = 0;
	mAcceleration = QPointF(0, 0);
}

void RobotModel::clear()
{
	mGripperConfiguration->clear();
	mServoPower.clear();
	reinit();
	returnToStartMarker();
}

void RobotModel::returnToStartMarker()
{
	setRotation(mStartPositionMarker->rotation());
	setPosition(mStartPositionMarker->pos() - mRobotModelParameters->robotCenter());
}

RobotModel::Wheel *RobotModel::initMotor(int radius, int speed, int degrees, const PortInfo &port, bool isUsed)
{
	auto *motor = new Wheel();
	motor->radius = radius;
	motor->speed = speed;
	motor->degrees = degrees;
	motor->isUsed = isUsed;
	motor->breakMode = true;
	if (degrees == 0) {
		motor->activeTimeType = DoInf;
	} else {
		motor->activeTimeType = DoByLimit;
	}

	mMotors[port].reset(motor);

	/// @todo We need some mechanism to set correspondence between motors and encoders. In NXT motors and encoders are
	///       physically plugged into one port, so we can find corresponding port by name. But in TRIK encoders can be
	///       connected differently.
	for (auto &&device : mRobotModel.configuration().devices()) {
		if (device->deviceInfo().isA<EncoderSensor>()
			&& (device->port().name() == port.name()
				|| device->port().nameAliases().contains(port.name()))) {
			mMotorToEncoderPortMap[port] = device->port();
			mTurnoverEngines[mMotorToEncoderPortMap[port]] = 0;
		}
	}

	return motor;
}

void RobotModel::playSound(int timeInMs)
{
	mBeepTime = qMax(mBeepTime, timeInMs);
}

void RobotModel::setNewMotor(int speed, int degrees, const PortInfo &port, bool breakMode)
{
	const auto clampedSpeed = mathUtils::Math::truncateToInterval(-100, 100, speed);
	mMotors[port]->speed = clampedSpeed;
	mMotors[port]->degrees = degrees;
	mMotors[port]->isUsed = true;
	mMotors[port]->breakMode = breakMode;
	if (degrees) {
		mMotors[port]->activeTimeType = DoByLimit;
	} else {
		mMotors[port]->activeTimeType = DoInf;
	}

	if (isServoPort(port) || mServoPower.contains(port)) {
		mServoPower[port] = clampedSpeed;
	}
}

int RobotModel::motorPower(const PortInfo &port) const
{
	const auto servoPower = mServoPower.constFind(port);
	if (servoPower != mServoPower.cend()) {
		return servoPower.value();
	}

	const auto motor = mMotors.value(port);
	return motor ? motor->speed : 0;
}

void RobotModel::setMotorPower(const PortInfo &port, int power)
{
	const auto clampedPower = mathUtils::Math::truncateToInterval(-100, 100, power);
	if (isServoPort(port) || mServoPower.contains(port)) {
		mServoPower[port] = clampedPower;
	}

	if (const auto motor = mMotors.value(port)) {
		motor->speed = clampedPower;
	}
}

void RobotModel::countMotorTurnover()
{
	for (auto &&motor : mMotors) {
		const PortInfo &port = mMotors.key(motor);
		if (!mMotorToEncoderPortMap.contains(port)) {
			// Motors without an encoder (for example servos) have no turnover to count.
			continue;
		}

		const qreal degrees = Timeline::timeInterval * motor->spoiledSpeed
		                      * mRobotModelParameters->onePercentAngularVelocity();
		const qreal actualDegrees = mPhysicsEngine->isRobotStuck() ? -degrees : degrees;
		mTurnoverEngines[mMotorToEncoderPortMap[port]] += actualDegrees;
		if (motor->isUsed && (motor->activeTimeType == DoByLimit)
			&& (mTurnoverEngines[mMotorToEncoderPortMap[port]] >= motor->degrees)) {
			motor->speed = 0;
			motor->activeTimeType = End;
		}
	}
}

int RobotModel::readEncoder(const PortInfo &port) const
{
	return static_cast<int>(mTurnoverEngines[port]);
}

void RobotModel::resetEncoder(const PortInfo &port)
{
	mTurnoverEngines[port] = 0;
}

QSharedPointer<AliasConfiguration> RobotModel::aliasConfiguration()
{
	return mAliasConfiguration;
}

SensorsConfiguration &RobotModel::configuration()
{
	return *mSensorsConfiguration;
}

GripperConfiguration &RobotModel::gripperConfiguration()
{
	return *mGripperConfiguration;
}

const RobotModel::Wheel &RobotModel::leftWheel() const
{
	return *mMotors[mWheelsToMotorPortsMap[left]];
}

const RobotModel::Wheel &RobotModel::rightWheel() const
{
	return *mMotors[mWheelsToMotorPortsMap[right]];
}

twoDModel::robotModel::TwoDRobotModel &RobotModel::info() const
{
	return mRobotModel;
}

QPointer<twoDModel::model::TwoDRobotModelParameters> RobotModel::parameters() const
{
	return mRobotModelParameters;
}

void RobotModel::stopRobot()
{
	mBeepTime = 0;
	mRobotModel.displayWidget()->reset();
	mIsFirstAngleStamp = true;
	mPosStamps.clear();
	Q_EMIT playingSoundChanged(false);
	for (auto &&engine : mMotors) {
		engine->speed = 0;
		engine->breakMode = true;
	}
}

void RobotModel::countBeep()
{
	if (mBeepTime > 0) {
		Q_EMIT playingSoundChanged(true);
		mBeepTime -= Timeline::timeInterval;
	} else {
		Q_EMIT playingSoundChanged(false);
	}
}

void RobotModel::countSpeedAndAcceleration()
{
	if (mIsFirstAngleStamp) {
		mAngleStampPrevious = mAngle;
		mIsFirstAngleStamp = false;
	} else {
		// Convert to millidegress per second
		mDeltaDegreesOfAngle = (mAngle - mAngleStampPrevious) * 1000 / Timeline::timeInterval;
		mAngleStampPrevious = mAngle;
	}

	if (mPosStamps.size() >= positionStampsCount) {
		mPosStamps.dequeue();
	}

	mPosStamps.enqueue(mPos);
	mAcceleration = averageAcceleration();
}

QPointF RobotModel::averageAcceleration() const
{
	/// Some arcane formula that produces natural-looking results for some reason (with correct accelerometerConstant,
	/// since mPosStamps.size() as a divisor is obviously wrong here).
	/// Maybe it will be better to actually count average.

	return mPosStamps.size() < 2
	               ? QPointF()
	               : (mPosStamps.size() < 4 ? (mPosStamps.tail() - mPosStamps.head()) / mPosStamps.size()
						: (mPosStamps.tail() - mPosStamps.nthFromTail(1)
							  - mPosStamps.nthFromHead(1) + mPosStamps.head())
							  / mPosStamps.size());
}

QPointF RobotModel::robotCenter() const
{
	return mPos + mRobotModelParameters->robotCenter();
}

QTransform RobotModel::robotsTransform() const
{
	const QRectF boundingRect(QPointF(), mRobotModelParameters->size());
	const QPointF realRotatePoint = QPointF(boundingRect.width() / 2, boundingRect.height() / 2);
	const QPointF translationToZero = -realRotatePoint - boundingRect.topLeft();
	const QPointF finalTranslation = mPos + realRotatePoint + boundingRect.topLeft();
	return QTransform()
	        .translate(finalTranslation.x(), finalTranslation.y())
	        .rotate(mAngle)
	        .translate(translationToZero.x(), translationToZero.y());
}

QPainterPath RobotModel::sensorBoundingPath(const PortInfo &port) const
{
	if (mSensorsConfiguration->type(port).isNull() || !mSensorsConfiguration->type(port).simulated()) {
		return {};
	}
	const QPointF sensorPos = mSensorsConfiguration->position(port);
	QPainterPath tempSensorPath;
	tempSensorPath.addRect(sensorRect(port, sensorPos));
	const QTransform transformSensor =
		QTransform()
			.translate(sensorPos.x(), sensorPos.y()) // /\  And going back again
			.rotate(mSensorsConfiguration->direction(port)) // ||  Then rotating
			.translate(-sensorPos.x(), -sensorPos.y()); // ||  First translating to zero
	return transformSensor.map(tempSensorPath);
}

QPainterPath RobotModel::robotBoundingPath(const bool withSensors) const
{
	QPainterPath path;
	const QRectF boundingRect(QPointF(), mRobotModelParameters->size());
	path.addRect(boundingRect);

	if (withSensors) {
		for (auto &&port : mRobotModel.configurablePorts()) {
			path.addPath(sensorBoundingPath(port));
		}
	}

	return robotsTransform().map(path);
}

void RobotModel::setPhysicalEngine(physics::PhysicsEngineBase &engine)
{
	mPhysicsEngine = &engine;
}

QRectF RobotModel::sensorRect(const PortInfo &port, const QPointF sensorPos) const
{
	if (!mSensorsConfiguration->type(port).isNull()) {
		auto device = mSensorsConfiguration->type(port);
		const QSizeF size = mRobotModel.sensorImageRect(mSensorsConfiguration->type(port)).size();
		// We don't need part with radiating waves from range sensor in bounding rect of sensor
		if (device.isA<robotParts::RangeSensor>()) {
			return {sensorPos.x() - size.width() / 2, sensorPos.y() - size.height() / 2, size.width() / 2,
				size.height()};
		}
		return {sensorPos - QPointF(size.width() / 2, size.height() / 2), size};
	}

	return {};
}

QColor RobotModel::markerColor() const
{
	return mMarker;
}

void RobotModel::markerDown(const QColor &color)
{
	mMarker = color;
}

void RobotModel::markerUp()
{
	mMarker = Qt::transparent;
}

QVector<int> RobotModel::accelerometerReading() const
{
	return {static_cast<int>(mAcceleration.x() * accelerometerConstant),
		static_cast<int>(mAcceleration.y() * accelerometerConstant), g};
}

QVector<int> RobotModel::gyroscopeReading() const
{
	return {static_cast<int>(mDeltaDegreesOfAngle * 1000), static_cast<int>((mAngle - mGyroAngle) * 1000)};
}

QVector<int> RobotModel::gyroscopeCalibrate()
{
	mGyroAngle = mAngle;
	return gyroscopeReading();
}

void RobotModel::nextStep()
{
	// Changing position quietly, they must not be caught by UI here.
	mPos += mPhysicsEngine->positionShift(*this).toPointF();
	mAngle += mPhysicsEngine->rotation(*this);
	Q_EMIT positionRecalculated(mPos, mAngle);
}

void RobotModel::recalculateParams()
{
	// Do nothing until robot gets back on the ground
	if (!mIsOnTheGround || !mPhysicsEngine) {
		return;
	}

	auto calculateMotorOutput = [&](WheelEnum wheel) {
		const PortInfo &port = mWheelsToMotorPortsMap.value(wheel, PortInfo());
		if (!port.isValid() || port.name() == "None") {
			return;
		}

		auto &engine = mMotors.value(port);
		if (!engine) {
			return;
		}

		engine->spoiledSpeed = mSettings->realisticMotors() ? varySpeed(engine->speed) : engine->speed;
	};

	calculateMotorOutput(left);
	calculateMotorOutput(right);

	nextStep();
	countSpeedAndAcceleration();
	countMotorTurnover();
	countBeep();
}

void RobotModel::nextFragment()
{
	if (!mIsOnTheGround) {
		return;
	}

	Q_EMIT robotRided(mPos, mAngle);
}

QPointF RobotModel::position() const
{
	return mPos;
}

void RobotModel::setPosition(QPointF newPos)
{
	if (newPos != mPos) {
		mPos = newPos;
		Q_EMIT positionChanged(newPos);
	}
}

qreal RobotModel::rotation() const
{
	return mAngle;
}

void RobotModel::setRotation(qreal angle)
{
	if (!mathUtils::Math::eq(mAngle, angle)) {
		mAngle = angle;
		Q_EMIT rotationChanged(angle);
	}
}

qreal RobotModel::x() const
{
	return mPos.x();
}

qreal RobotModel::y() const
{
	return mPos.y();
}

bool RobotModel::onTheGround() const
{
	return mIsOnTheGround;
}

void RobotModel::serialize(QDomElement &parent) const
{
	QDomElement curRobot = parent.ownerDocument().createElement("robot");
	curRobot.setAttribute("id", mRobotModel.robotId());
	mAliasConfiguration->serialize(curRobot);
	mSensorsConfiguration->serialize(curRobot);
	mGripperConfiguration->serialize(curRobot);
	serializeWheels(curRobot);

	bool replaced = false;
	for (QDomElement robot = parent.firstChildElement("robot"); !robot.isNull();
		robot = robot.nextSiblingElement("robot")) {
		if (robot.attribute("id") == mRobotModel.robotId()) {
			parent.replaceChild(curRobot, robot);
			replaced = true;
			break;
		}
	}
	if (!replaced)
		parent.appendChild(curRobot);
}

void RobotModel::serializeWorldModel(QDomElement &parent) const
{
	QDomElement world = parent.firstChildElement("world");
	if (world.isNull()) {
		world = parent.ownerDocument().createElement("world");
		parent.appendChild(world);
	}

	QDomElement robot = world.ownerDocument().createElement("robot");
	robot.setAttribute("position", QString::number(mMetricSystem->toUnit(mPos.x())) + ":"
					       + QString::number(mMetricSystem->toUnit(mPos.y())));
	robot.setAttribute("direction", QString::number(mAngle));
	if (mRobotModelParameters->propertyChanged("size")) {
		const auto size = mRobotModelParameters->size();
		robot.setAttribute("width", QString::number(mMetricSystem->toUnit(size.width())));
		robot.setAttribute("height", QString::number(mMetricSystem->toUnit(size.height())));
	}
	if (mRobotModelParameters->propertyChanged("mass")) {
		robot.setAttribute("mass", QString::number(mRobotModelParameters->mass()));
	}
	if (mRobotModelParameters->propertyChanged("friction")) {
		robot.setAttribute("friction", QString::number(mRobotModelParameters->friction()));
	}
	if (mRobotModelParameters->propertyChanged("restitution")) {
		robot.setAttribute("restitution", QString::number(mRobotModelParameters->restitution()));
	}
	if (mRobotModelParameters->propertyChanged("angularDamping")) {
		robot.setAttribute("angularDamping", QString::number(mRobotModelParameters->angularDamping()));
	}
	if (mRobotModelParameters->propertyChanged("linearDamping")) {
		robot.setAttribute("linearDamping", QString::number(mRobotModelParameters->linearDamping()));
	}
	mStartPositionMarker->serialize(robot);
	world.appendChild(robot);
	QDomElement wheel = world.ownerDocument().createElement("wheels");
	if (mRobotModelParameters->propertyChanged("wheelFriction")) {
		wheel.setAttribute("friction", QString::number(mRobotModelParameters->wheelFriction()));
	}
	if (mRobotModelParameters->propertyChanged("wheelRestitution")) {
		wheel.setAttribute("restitution", QString::number(mRobotModelParameters->wheelRestitution()));
	}
	if (mRobotModelParameters->propertyChanged("wheelMass")) {
		wheel.setAttribute("mass", QString::number(mRobotModelParameters->wheelMass()));
	}
	world.appendChild(wheel);
}

void RobotModel::deserializeWorldModel(const QDomElement &world)
{
	mRobotModelParameters->reinit();
	QDomElement robotElement = world.firstChildElement("robot");
	if (robotElement.isNull()) {
		robotElement.setTagName("robot");
		robotElement.setAttribute("position", "0:0");
		robotElement.setAttribute("direction", "0");
	}

	const QString positionStr = robotElement.attribute("position", "0:0");
	const QStringList splittedStr = positionStr.split(":");
	const auto x = static_cast<qreal>(splittedStr[0].toDouble());
	const auto y = static_cast<qreal>(splittedStr[1].toDouble());
	onRobotReturnedOnGround();
	setPosition(mMetricSystem->toPx({x, y}));
	setRotation(robotElement.attribute("direction", "0").toDouble());
	if (robotElement.hasAttribute("width") && robotElement.hasAttribute("height")) {
		const auto width = mMetricSystem->toPx(robotElement.attribute("width").toDouble());
		const auto height = mMetricSystem->toPx(robotElement.attribute("height").toDouble());
		mRobotModelParameters->setSize({width, height});
	}
	Q_EMIT sizeChanged(mRobotModelParameters->size());
	mStartPositionMarker->deserializeCompatibly(robotElement);
	if (robotElement.hasAttribute("mass")) {
		const auto mass = robotElement.attribute("mass").toDouble();
		mRobotModelParameters->setMass(mass);
	}
	if (robotElement.hasAttribute("friction")) {
		const auto friction = robotElement.attribute("friction").toDouble();
		mRobotModelParameters->setFriction(friction);
	}
	if (robotElement.hasAttribute("restitution")) {
		const auto friction = robotElement.attribute("restitution").toDouble();
		mRobotModelParameters->setRestitution(friction);
	}
	if (robotElement.hasAttribute("angularDamping")) {
		const auto angularDamping = robotElement.attribute("angularDamping").toDouble();
		mRobotModelParameters->setAngularDamping(angularDamping);
	}
	if (robotElement.hasAttribute("linearDamping")) {
		const auto linearDamping = robotElement.attribute("linearDamping").toDouble();
		mRobotModelParameters->setLinearDamping(linearDamping);
	}
	reinitMotors();
	QDomElement wheelElement = world.firstChildElement("wheels");
	if (wheelElement.hasAttribute("friction")) {
		mRobotModelParameters->setWheelFriction(wheelElement.attribute("friction").toDouble());
	}
	if (wheelElement.hasAttribute("restitution")) {
		mRobotModelParameters->setWheelRestitution(wheelElement.attribute("restitution").toDouble());
	}
	if (wheelElement.hasAttribute("mass")) {
		mRobotModelParameters->setWheelMass(wheelElement.attribute("mass").toDouble());
	}
	Q_EMIT deserialized(QPointF(mPos.x(), mPos.y()), mAngle);
}

void RobotModel::deserialize(const QDomElement &robotElement)
{
	mServoPower.clear();
	mAliasConfiguration->deserialize(robotElement);
	deserializeWheels(robotElement);
	configuration().deserialize(robotElement);
	mGripperConfiguration->deserialize(robotElement);
	nextFragment();
}

void RobotModel::onRobotLiftedFromGround()
{
	mIsOnTheGround = false;
}

void RobotModel::onRobotReturnedOnGround()
{
	mIsOnTheGround = true;
}

bool RobotModel::isRiding() const
{
	for (auto const wheel : {left, right}) {
		const auto motor = mMotors.value(mWheelsToMotorPortsMap.value(wheel));
		if (motor && motor->isUsed && motor->speed != 0) {
			return true;
		}
	}

	return false;
}

void RobotModel::setMotorPortOnWheel(WheelEnum wheel, const kitBase::robotModel::PortInfo &port)
{
	const auto equals = mWheelsToMotorPortsMap[wheel] == port;
	// Store information with an alias for further serialization
	mWheelsToMotorPortsMap[wheel] = mAliasConfiguration->createFromPort(port);
	if (!equals) {
		Q_EMIT wheelOnPortChanged(wheel, port);
	}
}

kitBase::robotModel::PortInfo RobotModel::getPortInfoOnWheel(WheelEnum wheel) const
{
	return mWheelsToMotorPortsMap[wheel];
}

int RobotModel::varySpeed(const int speed) const
{
	const qreal ran = mathUtils::Math::gaussianNoise(varySpeedDispersion);
	return mathUtils::Math::truncateToInterval(-100, 100, static_cast<int>(round(speed * (1 + ran))));
}

bool RobotModel::isServoPort(const PortInfo &port) const
{
	const auto *device = mRobotModel.configuration().device(port);
	return device && device->deviceInfo().isA<ServoMotor>();
}

void RobotModel::serializeWheels(QDomElement &robotElement) const
{
	QDomElement wheels = robotElement.ownerDocument().createElement("wheels");
	wheels.setAttribute("left", mWheelsToMotorPortsMap[WheelEnum::left].toString());
	wheels.setAttribute("right", mWheelsToMotorPortsMap[WheelEnum::right].toString());
	robotElement.appendChild(wheels);
}

void RobotModel::deserializeWheels(const QDomElement &robotElement)
{
	const QDomElement wheels = robotElement.firstChildElement("wheels");
	if (wheels.isNull()) {
		return;
	}
	const auto &leftPortInfo = PortInfo::fromString(wheels.attribute("left"));
	const auto &rightPortInfo = PortInfo::fromString(wheels.attribute("right"));
	mAliasConfiguration->addAliases(leftPortInfo);
	mAliasConfiguration->addAliases(rightPortInfo);
	setMotorPortOnWheel(WheelEnum::left, leftPortInfo);
	setMotorPortOnWheel(WheelEnum::right, rightPortInfo);
}

twoDModel::items::StartPosition *RobotModel::startPositionMarker()
{
	return mStartPositionMarker;
}
