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
/// @brief Declares the Box2D representation of the 2D model robot.

#pragma once

#include <QtCore/QPair>
#include <QtCore/QPointF>
#include <QtGui/QPolygonF>

#include <memory>
#include <unordered_map>
#include <vector>

#include <box2d/box2d.h>

namespace twoDModel {
namespace view {
class SensorItem;
class ServoAttachmentItem;
}

namespace model {
class RobotModel;
namespace physics {
class Box2DPhysicsEngine;
namespace parts {

class Box2DWheel;
class Box2DItem;
class Box2DGripper;

/// Box2D representation of the 2D model robot: its main body, the wheels and the bodies of the sensors and
/// servo attachments mounted on it.
class Box2DRobot
{
public:
	/// Creates the physics representation of @a robotModel with its body placed at @a pos and rotated to @a angle
	/// (radians).
	Box2DRobot(Box2DPhysicsEngine *engine, RobotModel *const robotModel, b2Vec2 pos, float angle);
	~Box2DRobot();

	/// Immediately stops the robot body and its wheels.
	void stop();
	/// Marks the robot as stopping so the next simulation step finishes the stop.
	void startStopping();
	/// Clears the stopping flag.
	void finishStopping();
	/// Returns true while the robot is in the middle of stopping.
	bool isStopping() const;

	/// Adds the physics body of @a sensor. Takes no ownership of @a sensor.
	void addSensor(const view::SensorItem *sensor);
	/// Removes the physics body of @a sensor.
	void removeSensor(const view::SensorItem *sensor);
	/// Creates the physics representation of @a attachment, seeds it with the stored state and returns it.
	Box2DGripper *addAttachment(view::ServoAttachmentItem *attachment);
	/// Destroys the physics representation of @a attachment.
	void removeAttachment(view::ServoAttachmentItem *attachment);
	/// Rigidly moves the robot and all of its parts to @a destination.
	void moveToPoint(b2Vec2 destination);
	/// Rigidly rotates the robot and all of its parts to @a angle (radians).
	void setRotation(float angle);
	/// Keeps the wheels spinning at the given linear speeds.
	void keepConstantSpeed(float speed1, float speed2) const;
	/// Rebuilds the physics body of @a sensor after it was moved or rotated.
	void reinitSensor(const view::SensorItem *sensor);
	/// Rebuilds the physics bodies of all sensors.
	void reinitSensors();
	/// Re-positions the physics of all attachments to their current pose relative to the robot.
	void reinitAttachments();
	/// Re-positions the attachment physics after it was moved or rotated relative to the robot.
	void reinitAttachment(view::ServoAttachmentItem *attachment);
	/// Resets the attachment actuator to its design-time state (used by "return to start").
	void resetAttachmentState(view::ServoAttachmentItem *attachment);

	/// Applies @a force to the robot body center. @a wake wakes the body up.
	void applyForceToCenter(b2Vec2 force, bool wake);

	/// Body id of the robot's main body.
	b2BodyId getBodyId() const
	{
		return mBodyId;
	}

	/// Returns the robot model this physics representation belongs to.
	RobotModel *getRobotModel() const;
	/// Returns the wheel with the given index.
	Box2DWheel *getWheelAt(int i) const;

	/// Returns the polygon used to debug the robot body.
	const QPolygonF &getDebuggingPolygon() const;
	/// Returns the physics bodies of the sensors mounted on the robot.
	const std::unordered_map<const view::SensorItem *, std::unique_ptr<Box2DItem>> &getSensors() const;

private:
	void connectWheels();
	void connectWheel(Box2DWheel &wheel);
	void connectSensor(const Box2DItem &sensor);
	void filterCollisionsWithWheelsAndSensors(b2BodyId bodyId);
	void filterCollisionsWithAttachments(b2BodyId bodyId);

	/// Returns the attachment pose relative to the robot center: local position (pixels) and rotation (degrees).
	QPair<QPointF, qreal> attachmentPose(const view::ServoAttachmentItem *attachment) const;

	b2BodyId mBodyId {b2_nullBodyId};
	std::vector<std::unique_ptr<Box2DWheel>> mWheels;
	std::unordered_map<const view::SensorItem *, std::unique_ptr<Box2DItem>> mSensors;
	std::unordered_map<view::ServoAttachmentItem *, std::unique_ptr<Box2DGripper>> mAttachments;

	RobotModel *const mModel; // Doesn't take ownership
	Box2DPhysicsEngine *mEngine; // Doesn't take ownership
	b2WorldId mWorldId; // Doesn't take ownership
	std::unique_ptr<b2Vec2[]> mPolygon;
	bool mIsStopping {false};
	QPolygonF mDebuggingDrawPolygon;
};

}
}
}
}
