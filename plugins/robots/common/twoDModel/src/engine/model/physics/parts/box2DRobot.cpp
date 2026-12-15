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

/// @file
/// @brief Implements the Box2D representation of the 2D model robot.

#include "box2DRobot.h"

#include <algorithm>

#include <box2d/box2d.h>
#include <QtGui/QTransform>

#include "src/engine/model/physics/box2DPhysicsEngine.h"
#include "twoDModel/engine/model/robotModel.h"
#include "twoDModel/engine/model/twoDModelRobotParameters.h"
#include "box2DWheel.h"
#include "box2DItem.h"
#include "box2DGripper.h"
#include "src/engine/view/scene/gripperItem.h"
#include "src/engine/view/scene/servoAttachmentItem.h"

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

namespace {

void filterJointFactory(b2WorldId worldId, b2BodyId firstBodyId, b2BodyId secondBodyId)
{
	b2FilterJointDef filterJoint = b2DefaultFilterJointDef();
	filterJoint.base.bodyIdA = firstBodyId;
	filterJoint.base.bodyIdB = secondBodyId;
	b2CreateFilterJoint(worldId, &filterJoint);
}

}

void Box2DRobot::filterCollisionsWithWheelsAndSensors(b2BodyId bodyId)
{
	for (auto &&wheel : mWheels) {
		filterJointFactory(mWorldId, bodyId, wheel->getBodyId());
	}
	for (auto &&sensor : mSensors) {
		filterJointFactory(mWorldId, bodyId, sensor.second->getBodyId());
	}
}

void Box2DRobot::filterCollisionsWithAttachments(b2BodyId bodyId)
{
	for (auto &&attachment : mAttachments) {
		if (!attachment.second) {
			continue;
		}
		for (const b2BodyId attachmentBodyId : attachment.second->bodyIds()) {
			if (b2Body_IsValid(attachmentBodyId)) {
				filterJointFactory(mWorldId, bodyId, attachmentBodyId);
			}
		}
	}
}

Box2DRobot::~Box2DRobot()
{
	b2DestroyBody(mBodyId);
	mBodyId = b2_nullBodyId;
}

void Box2DRobot::stop()
{
	stopBody(mBodyId);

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
	const b2BodyId sensorBodyId = box2DSensorItem->getBodyId();
	filterJointFactory(mWorldId, sensorBodyId, mBodyId);
	filterCollisionsWithWheelsAndSensors(sensorBodyId);
	filterCollisionsWithAttachments(sensorBodyId);
	mSensors.emplace(sensor, std::move(box2DSensorItem));
	reinitSensor(sensor);
}

void Box2DRobot::removeSensor(const twoDModel::view::SensorItem *sensor)
{
	mSensors.erase(sensor);
}

Box2DGripper *Box2DRobot::addAttachment(view::ServoAttachmentItem *attachment)
{
	if (!attachment) {
		return nullptr;
	}

	const auto pose = attachmentPose(attachment);

	std::unique_ptr<Box2DGripper> part;
	switch (attachment->kind()) {
	case model::ServoAttachmentKind::gripper: {
		auto *gripper = dynamic_cast<view::GripperItem *>(attachment);
		part = std::make_unique<Box2DGripper>(mEngine, gripper, gripper->collidingPolygon(),
			gripper->gripperParameters(), mBodyId, pose.first, pose.second);
		break;
	}
	case model::ServoAttachmentKind::unknown:
		return nullptr;
	}

	const auto bodies = part->bodyIds();
	for (const b2BodyId bodyId : bodies) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		filterJointFactory(mWorldId, bodyId, mBodyId);
		filterCollisionsWithWheelsAndSensors(bodyId);
		filterCollisionsWithAttachments(bodyId);
	}
	for (std::size_t i = 0; i < bodies.size(); ++i) {
		for (std::size_t j = i + 1; j < bodies.size(); ++j) {
			filterJointFactory(mWorldId, bodies[i], bodies[j]);
		}
	}

	auto *const added = part.get();
	mAttachments.emplace(attachment, std::move(part));
	resetAttachmentState(attachment);
	return added;
}

void Box2DRobot::removeAttachment(view::ServoAttachmentItem *attachment)
{
	mAttachments.erase(attachment);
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

	for (auto &&attachment : mAttachments) {
		if (attachment.second) {
			attachment.second->translate(shift);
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

	reinitAttachments();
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
	stopBody(bodyId);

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

void Box2DRobot::reinitAttachments()
{
	for (auto &&attachment : mAttachments) {
		reinitAttachment(attachment.first);
	}
}

void Box2DRobot::reinitAttachment(view::ServoAttachmentItem *attachment)
{
	auto it = mAttachments.find(attachment);
	if (it == mAttachments.end() || !it->second) {
		return;
	}

	const auto pose = attachmentPose(attachment);
	it->second->repositionToLocalPose(pose.first, pose.second);
	it->second->updateViewItem();
}

QPair<QPointF, qreal> Box2DRobot::attachmentPose(const view::ServoAttachmentItem *attachment) const
{
	return {attachment->pos() - mModel->parameters()->robotCenter(), attachment->rotation()};
}

void Box2DRobot::resetAttachmentState(view::ServoAttachmentItem *attachment)
{
	auto it = mAttachments.find(attachment);
	if (it == mAttachments.end() || !it->second) {
		return;
	}

	const kitBase::robotModel::PortInfo port = attachment->port();
	it->second->resetToPower(mModel->servoPower(port));
	it->second->updateViewItem();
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
	/// @todo Adapt this for more than two wheels.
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
