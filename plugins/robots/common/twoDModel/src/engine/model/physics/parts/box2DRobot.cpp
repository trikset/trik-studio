/* Copyright 2017-2018 Dmitry Mordvinov, Gleb Zakharov, CyberTech Labs Ltd.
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
#include "box2DRobot.h"

#include <cmath>

#include <box2d/box2d.h>
#include <QtGui/QTransform>
#include <QtCore/QtMath>
#include "src/engine/model/physics/box2DPhysicsEngine.h"
#include "src/engine/view/scene/rangeSensorItem.h"
#include "twoDModel/engine/model/robotModel.h"
#include "twoDModel/engine/model/constants.h"
#include "twoDModel/engine/model/twoDModelRobotParameters.h"
#include "box2DWheel.h"
#include "box2DItem.h"
#include "box2DGripper.h"
#include "src/engine/view/scene/gripperItem.h"

using namespace twoDModel::model::physics;
using namespace parts;

Box2DRobot::Box2DRobot(Box2DPhysicsEngine *engine, twoDModel::model::RobotModel *const robotModel, b2Vec2 pos,
	float angle)
	: mModel(robotModel)
	, mEngine(engine)
	, mWorldId(engine->box2DWorldId())
{
	b2BodyDef bodyDef = b2DefaultBodyDef();
	bodyDef.type = b2_dynamicBody;
	bodyDef.position = pos;
	bodyDef.rotation = b2MakeRot(angle);
	bodyDef.angularDamping = static_cast<float>(mModel->parameters()->angularDamping());
	bodyDef.linearDamping = static_cast<float>(mModel->parameters()->linearDamping());
	mBodyId = b2CreateBody(engine->box2DWorldId(), &bodyDef);
	b2ShapeDef fixtureDef = b2DefaultShapeDef();
	fixtureDef.material.restitution = static_cast<float>(mModel->parameters()->restitution());
	fixtureDef.material.friction = static_cast<float>(mModel->parameters()->friction());
	QPolygonF collidingPolygon = mModel->parameters()->collidingPolygon();
	QPointF localCenter = collidingPolygon.boundingRect().center();
	mPolygon = std::make_unique<b2Vec2[]>(collidingPolygon.size());
	for (int i = 0; i < collidingPolygon.size(); ++i) {
		mPolygon[i] = engine->positionToBox2D(collidingPolygon.at(i) - localCenter);
	}
	fixtureDef.density = static_cast<float>(engine->computeDensity(collidingPolygon, mModel->parameters()->mass()));
	b2Hull hull = b2ComputeHull(mPolygon.get(), collidingPolygon.size());
	b2Polygon polygon = b2MakePolygon(&hull, 0.0f);
	b2ShapeId polygonShapeId = b2CreatePolygonShape(mBodyId, &fixtureDef, &polygon);
	b2Body_SetUserData(mBodyId, this);
	connectWheels();
	auto finalPolygon = b2Shape_GetPolygon(polygonShapeId);

	for (int i = 0; i < finalPolygon.count; ++i) {
		auto position = b2Body_GetPosition(mBodyId);
		mDebuggingDrawPolygon.append(engine->positionToScene(finalPolygon.vertices[i] + position));
	}

	if (!mDebuggingDrawPolygon.isEmpty() && !mDebuggingDrawPolygon.isClosed()) {
		mDebuggingDrawPolygon.append(mDebuggingDrawPolygon.first());
	}
}

static void filterJointFactory(b2WorldId worldId, b2BodyId firstBodyId, b2BodyId secondBodyId)
{
	b2FilterJointDef filterJoint = b2DefaultFilterJointDef();
	filterJoint.base.bodyIdA = firstBodyId;
	filterJoint.base.bodyIdB = secondBodyId;
	b2CreateFilterJoint(worldId, &filterJoint);
}

void Box2DRobot::turnOffCollisionsBetweenWheelAndSensor(b2BodyId sensorId)
{
	for (auto &&wheel : mWheels) {
		filterJointFactory(mWorldId, sensorId, wheel->getBodyId());
	}
	for (auto &&sensor : mSensors) {
		filterJointFactory(mWorldId, sensorId, sensor.second->getBodyId());
	}
}

Box2DRobot::~Box2DRobot()
{
	b2DestroyBody(mBodyId);
	mBodyId = b2_nullBodyId;
}

void Box2DRobot::stop()
{
	b2Body_SetLinearVelocity(mBodyId, b2Vec2 {0, 0});
	b2Body_SetAngularVelocity(mBodyId, 0);

	for (auto &&wheel : mWheels) {
		wheel->stop();
	}
}

void Box2DRobot::startStopping()
{
	mIsStopping = true;
}

void Box2DRobot::finishStopping()
{
	mIsStopping = false;
}

bool Box2DRobot::isStopping() const
{
	return mIsStopping;
}

void Box2DRobot::addSensor(const twoDModel::view::SensorItem *sensor)
{
	auto box2DSensorItem = std::make_unique<Box2DItem>(mEngine, sensor, b2Vec2 {0, 0}, 0.0f);
	turnOffCollisionsBetweenWheelAndSensor(box2DSensorItem->getBodyId());
	mSensors.emplace(sensor, std::move(box2DSensorItem));
	reinitSensor(sensor);
}

void Box2DRobot::removeSensor(const twoDModel::view::SensorItem *sensor)
{
	mSensors.erase(sensor);
}

void Box2DRobot::addGripper(view::GripperItem *gripper)
{
	if (!gripper || mGrippers.count(gripper)) {
		return;
	}

	// Seed the runtime command from the stored design-time state so the physics starts there.
	const auto initialPower =
		static_cast<int>(qBound(-100.0, mModel->gripperConfiguration().state(gripper->port()), 100.0));
	mModel->setMotorPower(gripper->port(), initialPower);

	const QPointF robotCenter = mModel->parameters()->robotCenter();
	const kitBase::robotModel::PortInfo port = gripper->port();
	const QPointF localPos = mModel->gripperConfiguration().position(port) - robotCenter;
	const auto localRotationDeg = mModel->gripperConfiguration().direction(port);

	auto box2dGripper = std::make_unique<Box2DGripper>(mEngine, gripper->baseCollidingPolygon(),
		gripper->gripperParameters(), mBodyId, localPos, localRotationDeg, initialPower);
	const b2BodyId gripperBodies[] = {box2dGripper->baseBody(), box2dGripper->upperJawBody(),
		box2dGripper->lowerJawBody()};
	for (const b2BodyId bodyId : gripperBodies) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		filterJointFactory(mWorldId, bodyId, mBodyId);
		for (auto &&wheel : mWheels) {
			filterJointFactory(mWorldId, bodyId, wheel->getBodyId());
		}
		for (auto &&sensor : mSensors) {
			filterJointFactory(mWorldId, bodyId, sensor.second->getBodyId());
		}
	}
	filterJointFactory(mWorldId, box2dGripper->upperJawBody(), box2dGripper->lowerJawBody());

	mGrippers.emplace(gripper, std::move(box2dGripper));
}

void Box2DRobot::removeGripper(view::GripperItem *gripper)
{
	// The unique_ptr destructor destroys the Box2D bodies and joints. It does not touch the (already
	// deleted) view item, so this is safe to call after the item was removed.
	mGrippers.erase(gripper);
}

void Box2DRobot::prepareGrippers(qreal secondsInterval)
{
	for (auto &&gripper : mGrippers) {
		if (gripper.second) {
			const kitBase::robotModel::PortInfo port = gripper.first->port();
			gripper.second->prepareStep(secondsInterval, mModel->motorPower(port));
		}
	}
}

bool Box2DRobot::hasGrippers() const
{
	return !mGrippers.empty();
}

void Box2DRobot::synchronizeGrippers(float substepSeconds)
{
	for (auto &&gripper : mGrippers) {
		if (gripper.second) {
			gripper.second->synchronizeJaws(substepSeconds);
		}
	}
}

void Box2DRobot::readbackGrippers()
{
	for (auto &&gripper : mGrippers) {
		if (gripper.second) {
			gripper.second->readback();
		}
	}
}

void Box2DRobot::syncGripperItems()
{
	for (auto &&gripper : mGrippers) {
		if (gripper.second) {
			gripper.first->setRenderAngles(gripper.second->renderUpperDegrees(),
				gripper.second->renderLowerDegrees());
		}
	}
}

void Box2DRobot::moveToPoint(b2Vec2 destination)
{
	// it is just a parallel transport, there is no need to reinit joints and etc
	const auto oldPosition = b2Body_GetPosition(mBodyId);
	if (oldPosition == destination) {
		return;
	}

	auto rotation = b2Body_GetRotation(mBodyId);
	b2Body_SetTransform(mBodyId, destination, rotation);
	const auto shift = destination - oldPosition;

	for (auto &&wheel : mWheels) {
		b2BodyId wheelBodyID = wheel->getBodyId();
		auto position = b2Body_GetPosition(wheelBodyID);
		auto wheelRotation = b2Body_GetRotation(wheelBodyID);
		b2Body_SetTransform(wheelBodyID, position + shift, wheelRotation);
	}

	for (auto &&sensor : mSensors) {
		b2BodyId sensorBody = sensor.second->getBodyId();
		b2Body_SetTransform(sensorBody, b2Body_GetPosition(sensorBody) + shift, b2Body_GetRotation(sensorBody));
	}

	for (auto &&gripper : mGrippers) {
		if (gripper.second) {
			gripper.second->translate(shift);
		}
	}
}

void Box2DRobot::keepConstantSpeed(float speed1, float speed2) const
{
	getWheelAt(0)->keepConstantSpeed(speed1);
	getWheelAt(1)->keepConstantSpeed(speed2);
}

void Box2DRobot::setRotation(float angle)
{
	const auto previousAngle = b2Rot_GetAngle(b2Body_GetRotation(mBodyId));
	auto rotation = b2MakeRot(angle);
	b2Body_SetTransform(mBodyId, b2Body_GetPosition(mBodyId), rotation);

	for (auto &&wheel : mWheels) {
		b2BodyId wheelBodyId = wheel->getBodyId();

		const auto totalJoints = b2Body_GetJointCount(wheelBodyId);
		std::vector<b2JointId> joints(totalJoints);
		const auto retrieved = b2Body_GetJoints(wheelBodyId, joints.data(), totalJoints);

		std::for_each(joints.begin(), joints.begin() + retrieved,
			[this, wheelBodyId, rotation](b2JointId jointId) {
			const auto bodyB = b2Joint_GetBodyB(jointId);
			const auto jointType = b2Joint_GetType(jointId);

			if (B2_ID_EQUALS(mBodyId, bodyB) && jointType == b2_revoluteJoint) {
				const auto position = b2Joint_GetLocalFrameB(jointId);
				const auto point = b2Body_GetWorldPoint(bodyB, position.p);
				b2Body_SetTransform(wheelBodyId, point, rotation);
			}
		});
	}

	const auto deltaAngle = angle - previousAngle;
	const auto center = b2Body_GetPosition(mBodyId);
	for (auto &&gripper : mGrippers) {
		if (gripper.second) {
			gripper.second->rotateAround(center, static_cast<qreal>(deltaAngle));
		}
	}

	reinitSensors();
}

void Box2DRobot::reinitSensor(const twoDModel::view::SensorItem *sensor)
{
	// box2d doesn't rotate or shift elements, which are connected to main robot body via joints in case
	// when we manually use method SetTransform.
	// So we need to handle elements such as sensors by hand.
	// We use this method in case when user shifts or rotates sensor(s).

	auto box2dSensor = mSensors.find(sensor);
	auto bodyId = box2dSensor->second->getBodyId();
	b2Body_SetLinearVelocity(bodyId, {0, 0});
	b2Body_SetAngularVelocity(bodyId, 0);

	auto jointCapacity = b2Body_GetJointCount(bodyId);
	std::vector<b2JointId> joints(jointCapacity);
	auto jointCount = b2Body_GetJoints(bodyId, joints.data(), jointCapacity);

	std::for_each(joints.begin(), joints.begin() + jointCount, [this](b2JointId jointId) {
		b2JointType jointType = b2Joint_GetType(jointId);
		b2BodyId bodyA = b2Joint_GetBodyA(jointId);

		if (B2_ID_EQUALS(mBodyId, bodyA) && jointType == b2_weldJoint) {
			b2DestroyJoint(jointId);
		}
	});

	QPolygonF collidingPolygon = sensor->collidingPolygon();
	QPointF localCenter = collidingPolygon.boundingRect().center();

	QPointF deltaToCenter = mModel->robotCenter() - mModel->position();
	QPointF localPos = sensor->pos() - deltaToCenter;
	QTransform transform;
	QPointF dif = mModel->robotCenter();
	transform.translate(-dif.x(), -dif.y());
	transform.rotate(mModel->rotation());
	localPos = transform.map(localPos);
	transform.reset();
	transform.translate(dif.x(), dif.y());
	localPos = transform.map(localPos);

	const auto pos = mEngine->positionToBox2D(localPos - localCenter + mModel->robotCenter());
	// IMPORTANT: we connect every sensor with box2d circle item.
	// So rotation of sensor doesn't matter, we set rotation corresponding to robot.
	// if in future it will be changed, you'll see some strange behavior, because of joints. See connectSensor method.
	auto angle = b2Body_GetRotation(mBodyId);
	b2Body_SetTransform(bodyId, pos, angle);
	connectSensor(*mSensors[sensor]);
}

void Box2DRobot::reinitSensors()
{
	for (auto &&sensor : mSensors) {
		reinitSensor(sensor.first);
	}
}

void Box2DRobot::reinitGripper(twoDModel::view::GripperItem *gripper)
{
	auto it = mGrippers.find(gripper);
	if (it == mGrippers.end() || !it->second) {
		return;
	}

	const kitBase::robotModel::PortInfo port = gripper->port();
	const QPointF localPos = mModel->gripperConfiguration().position(port) - mModel->parameters()->robotCenter();
	const auto localRotationDeg = mModel->gripperConfiguration().direction(port);
	it->second->repositionToLocalPose(localPos, localRotationDeg);

	// Snap the jaws to the design-time state instead of animating to it: "return to start" must place the
	// gripper into its initial pose, not run the closing physics. resetToPower() teleports the jaw bodies,
	// then we push the resulting angles to the view immediately (no tick will do it while stopped).
	const auto state = static_cast<int>(qBound(-100.0, mModel->gripperConfiguration().state(port), 100.0));
	it->second->resetToPower(state);
	gripper->setRenderAngles(it->second->renderUpperDegrees(), it->second->renderLowerDegrees());
}

void Box2DRobot::applyForceToCenter(b2Vec2 force, bool wake)
{
	b2Body_ApplyForceToCenter(mBodyId, force, wake);
}

twoDModel::model::RobotModel *Box2DRobot::getRobotModel() const
{
	return mModel;
}

Box2DWheel *Box2DRobot::getWheelAt(int i) const
{
	return mWheels.at(i).get();
}

const QPolygonF &Box2DRobot::getDebuggingPolygon() const
{
	return mDebuggingDrawPolygon;
}

const std::unordered_map<const twoDModel::view::SensorItem *, std::unique_ptr<Box2DItem>> &
Box2DRobot::getSensors() const
{
	return mSensors;
}

void Box2DRobot::connectWheels()
{
	QPointF leftUpCorner =
		QPointF(-mModel->parameters()->size().width() / 2, -mModel->parameters()->size().height() / 2);
	///@todo: adapt it for more than 2 wheels
	QPointF posLeftWheelFromRobot = mModel->parameters()->wheelsPosition().first();
	QPointF posRightWheelFromRobot = mModel->parameters()->wheelsPosition().last();
	b2Vec2 posLeftWheel =
		b2Body_GetWorldPoint(mBodyId, mEngine->positionToBox2D(posLeftWheelFromRobot + leftUpCorner));
	b2Vec2 posRightWheel =
		b2Body_GetWorldPoint(mBodyId, mEngine->positionToBox2D(posRightWheelFromRobot + leftUpCorner));
	auto angle = b2Body_GetRotation(mBodyId);
	auto leftWheel = std::make_unique<Box2DWheel>(mModel, mEngine, posLeftWheel, angle, *this);
	auto rightWheel = std::make_unique<Box2DWheel>(mModel, mEngine, posRightWheel, angle, *this);
	connectWheel(*leftWheel);
	connectWheel(*rightWheel);
	mWheels.emplace_back(std::move(leftWheel));
	mWheels.emplace_back(std::move(rightWheel));
}

void Box2DRobot::connectWheel(Box2DWheel &wheel)
{
	b2RevoluteJointDef revDef = b2DefaultRevoluteJointDef();
	revDef.base.bodyIdA = wheel.getBodyId();
	revDef.base.bodyIdB = mBodyId;
	revDef.base.collideConnected = false;
	revDef.base.localFrameA.p = b2Body_GetLocalCenterOfMass(wheel.getBodyId());
	revDef.base.localFrameA.q = b2MakeRot(0.0f);
	revDef.base.localFrameB.p = b2Body_GetLocalPoint(mBodyId, b2Body_GetWorldCenterOfMass(wheel.getBodyId()));
	revDef.base.localFrameB.q = b2MakeRot(0.0f);
	revDef.enableLimit = true;
	revDef.lowerAngle = 0;
	revDef.upperAngle = 0;
	b2CreateRevoluteJoint(mWorldId, &revDef);
}

void Box2DRobot::connectSensor(const Box2DItem &sensor)
{
	b2WeldJointDef jointDef = b2DefaultWeldJointDef();
	jointDef.base.bodyIdA = mBodyId;
	jointDef.base.bodyIdB = sensor.getBodyId();
	jointDef.base.localFrameA.p = b2Body_GetLocalCenterOfMass(mBodyId);
	jointDef.base.localFrameA.q = b2MakeRot(0.0f);
	jointDef.base.localFrameB.p = b2Body_GetLocalPoint(sensor.getBodyId(), b2Body_GetWorldCenterOfMass(mBodyId));
	jointDef.base.localFrameB.q = b2MakeRot(0.0f);
	jointDef.linearDampingRatio = 1.0f;
	jointDef.angularDampingRatio = 1.0f;
	b2CreateWeldJoint(mWorldId, &jointDef);
}
