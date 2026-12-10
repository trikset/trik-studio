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

#pragma once

#include "src/engine/model/physics/box2DPhysicsEngine.h"
#include "box2DServoAttachment.h"

#include <memory>
#include <unordered_map>

class b2World;
class b2Joint;
class b2Body;

namespace twoDModel {
namespace view {
class SensorItem;
class ServoAttachmentItem;
}

namespace model {
class RobotModel;
namespace physics {
namespace parts {

class Box2DWheel;
class Box2DItem;

class Box2DRobot
{
public:
	Box2DRobot(twoDModel::model::physics::Box2DPhysicsEngine *mEngine,
		twoDModel::model::RobotModel *const robotModel, b2Vec2 pos, float angle);
	~Box2DRobot();

	void stop();
	void startStopping();
	void finishStopping();
	bool isStopping() const;

	void addSensor(const view::SensorItem *sensor);
	void removeSensor(const view::SensorItem *sensor);
	/// Creates the physics representation of @a attachment and seeds it with the stored state.
	void addAttachment(view::ServoAttachmentItem *attachment);
	/// Destroys the physics representation of @a attachment.
	void removeAttachment(view::ServoAttachmentItem *attachment);
	/// Advances the servo targets of every attachment by @a secondsInterval.
	void prepareAttachments(qreal secondsInterval);
	/// Applies the optional per-substep constraint for every attachment.
	void synchronizeAttachments(float substepSeconds);
	/// True if this robot has at least one attachment. Worlds without attachments can step the physics
	/// normally and skip the optional stepping split.
	bool hasAttachments() const;
	/// Reads the simulated state of every attachment back from the physics.
	void readbackAttachments();
	/// Pushes the state read back from physics into the view items (per-frame synchronization).
	void syncAttachmentItems();
	void moveToPoint(b2Vec2 destination);
	void setRotation(float angle);
	void keepConstantSpeed(float speed1, float speed2) const;
	void reinitSensor(const view::SensorItem *sensor);
	void reinitSensors();
	/// Re-positions the attachment physics after it was moved/rotated relative to the robot.
	void reinitAttachment(view::ServoAttachmentItem *attachment);
	/// Resets the attachment actuator to its design-time state (used by "return to start").
	void resetAttachmentState(view::ServoAttachmentItem *attachment);

	void applyForceToCenter(b2Vec2 force, bool wake);

	b2BodyId getBodyId()
	{
		return mBodyId;
	};
	twoDModel::model::RobotModel *getRobotModel() const;
	Box2DWheel *getWheelAt(int i) const;

	// For debugging purpose
	const QPolygonF &getDebuggingPolygon() const;
	const std::unordered_map<const twoDModel::view::SensorItem *, std::unique_ptr<Box2DItem>> &getSensors() const;

private:
	void connectWheels();
	void connectWheel(Box2DWheel &wheel);
	void connectSensor(const Box2DItem &sensor);
	void turnOffCollisionsBetweenWheelAndSensor(b2BodyId sensorId);

	/// Returns the attachment pose relative to the robot center: local position (pixels) and rotation (degrees).
	QPair<QPointF, qreal> attachmentPose(const kitBase::robotModel::PortInfo &port) const;

	b2BodyId mBodyId {b2_nullBodyId};
	std::vector<std::unique_ptr<Box2DWheel>> mWheels;
	std::unordered_map<const twoDModel::view::SensorItem *, std::unique_ptr<Box2DItem>> mSensors;
	std::unordered_map<twoDModel::view::ServoAttachmentItem *, std::unique_ptr<Box2DServoAttachment>> mAttachments;

	twoDModel::model::RobotModel *const mModel; // Doesn't take ownership
	twoDModel::model::physics::Box2DPhysicsEngine *mEngine; // Doesn't take ownership
	b2WorldId mWorldId; // Doesn't take ownership
	std::unique_ptr<b2Vec2[]> mPolygon;
	bool mIsStopping {false};
	QPolygonF mDebuggingDrawPolygon;
};

}
}
}
}
