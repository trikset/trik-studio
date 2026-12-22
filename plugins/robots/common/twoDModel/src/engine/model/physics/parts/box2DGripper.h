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
/// @brief Declares the Box2D representation of a 2D model gripper.

#pragma once

#include <QtCore/QPointF>

#include <vector>

#include <box2d/box2d.h>

#include "twoDModel/engine/model/gripperParameters.h"

class QPolygonF;

namespace twoDModel {
namespace view {
class GripperItem;
}

namespace model {
namespace physics {
class Box2DPhysicsEngine;

namespace parts {

/// Material id assigned to the gripper fixtures. The world friction/restitution callbacks use it to
/// make the gripper pads grip objects strongly and not bounce them away, without affecting other
/// object-object contacts.
constexpr int gripperMaterialId = 7;

/// Contacts involving the gripper material are non-bouncy regardless of the other surface's material.
/// The friction is not overridden here: it is mixed from the gripper item's own friction and the
/// other body's, exactly like every other pair of objects.
constexpr float gripperContactRestitution = 0.0f;

/// Physics representation of a gripper. The base is a dynamic body welded to the robot body with a
/// (configurable) compliant mount. The jaws are dynamic bodies attached to the base by revolute joints
/// with motors: the motor torque clamps them on an object and the object is held by friction.
class Box2DGripper
{
public:
	Box2DGripper(Box2DPhysicsEngine *engine, view::GripperItem *item, const QPolygonF &baseCollidingPolygon,
		const model::GripperParameters &parameters, b2BodyId robotBody, QPointF localPos,
		qreal localRotationDeg);
	~Box2DGripper();

	/// Advances the jaw servo target towards the commanded @a power over @a secondsInterval.
	void prepareStep(qreal secondsInterval, int power);
	/// Keeps both jaws geared to a common opening between solver substeps of @a substepSeconds.
	void synchronizeSubstep(float substepSeconds);
	/// Reads the simulated jaw openings back from the joints, to be pushed to the view item.
	void readback();
	/// Pushes the state read back from physics into the view item (per-frame synchronization).
	void updateViewItem();
	/// Snaps the jaws to the opening commanded by @a power without simulating the motion.
	void resetToPower(int power);
	/// Rigidly moves the whole gripper by @a shift.
	void translate(b2Vec2 shift) const;
	/// Re-places the whole gripper at the given local pose relative to the robot and re-welds it.
	void repositionToLocalPose(QPointF localPos, qreal localRotationDeg);
	/// Bodies of the gripper (base and both jaws), for rigid transforms and collision filtering.
	std::vector<b2BodyId> bodyIds() const;

private:
	Box2DPhysicsEngine *const mEngine; // Doesn't take ownership
	view::GripperItem *const mItem; // Doesn't take ownership
	const model::GripperParameters mParameters;
	b2BodyId mRobotBody {b2_nullBodyId};

	/// Weld joint that attaches the base to the robot body. Re-created when the gripper is moved
	/// relative to the robot.
	b2JointId mRobotJoint {b2_nullJointId};

	b2BodyId mBaseId {b2_nullBodyId};
	b2BodyId mUpperJawId {b2_nullBodyId};
	b2BodyId mLowerJawId {b2_nullBodyId};

	/// Revolute joints that attach the jaws to the base. Their motors produce the clamping torque.
	b2JointId mUpperJoint {b2_nullJointId};
	b2JointId mLowerJoint {b2_nullJointId};

	/// Shared servo opening (radians, 0 = closed, max = open). The jaws are geared together, so both
	/// target this single opening. It keeps moving even while the jaws are blocked, so closing resumes
	/// automatically once the obstacle is gone.
	qreal mServoOpen = 0;
	/// Virtual pad opening: follows the unloaded servo target to measure the remaining seating stroke,
	/// even when an object blocks the jaw hinge.
	qreal mPadOpen = 0;
	/// Current tangential speed of the virtual pad conveyor; zero when no seating stroke is active.
	float mPadSpeed = 0;
	/// Applies @a speed to the contact surfaces of both jaws, with opposite signs for their normals.
	void setPadSpeed(float speed);

	/// Jaw angles (degrees) computed by the last readback, to be pushed to the view item.
	qreal mRenderUpperDeg = 0;
	qreal mRenderLowerDeg = 0;

	/// Maps the servo @a power (percent) to the commanded jaw opening angle, in degrees.
	/// The mapping is linear in the commanded power.
	qreal commandedAngleDegreesForPower(int power) const;

	/// Welds the base to the robot body at their current relative pose.
	void connectToRobot();
};

}
}
}
}
