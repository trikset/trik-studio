/* Copyright 2007-2026 QReal Research Group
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

#include <box2d/box2d.h>

#include "twoDModel/engine/model/gripperParameters.h"

class QPolygonF;

namespace twoDModel {
namespace model {
namespace physics {
class Box2DPhysicsEngine;

namespace parts {

/// Physics representation of a gripper. The base is a dynamic body welded to the robot body with a
/// (configurable) compliant mount. The jaws are dynamic bodies attached to the base by revolute joints
/// with motors: the motor torque clamps them on an object and the object is held by friction. The class
/// knows nothing about the view item.
class Box2DGripper
{
public:
	Box2DGripper(Box2DPhysicsEngine *engine, const QPolygonF &baseCollidingPolygon,
		const model::GripperParameters &parameters, b2BodyId robotBody, const QPointF &localPos,
		qreal localRotationDeg, int initialPower);
	~Box2DGripper();

	/// Drives the jaw motors to the opening commanded by the given servo \a power.
	void prepareStep(qreal secondsInterval, int power);

	/// Reads the real jaw angles back from the joints so the graphics can follow the simulation.
	void readback();

	/// Gear-type constraint between the two jaws: keeps their openings equal, like the geared
	/// (equal-and-opposite) drive of a real symmetric gripper. It acts on the *difference* of the
	/// openings only, so the motors are still free to open/close both jaws symmetrically. Called once
	/// per solver substep so that the coupling is as stiff as a real gearbox.
	void synchronizeJaws(float substepSeconds);

	/// Jaw angles (degrees) to be rendered, as computed by the last readback. The view item is updated
	/// by the engine's per-frame synchronization pass, not by the physics part itself.
	qreal renderUpperDegrees() const;
	qreal renderLowerDegrees() const;

	/// Immediately places the jaws at the opening commanded by \a power (percent) without waiting for
	/// the servo to move there. Used when a run is (re)started from the stored design-time state.
	void resetToPower(int power);

	/// Rigidly moves the base and both jaws by the given world shift (used when the robot is reset,
	/// together with the wheels and sensors).
	void translate(const b2Vec2 &shift);

	/// Rigidly rotates the base and both jaws around the given world point (robot reset).
	void rotateAround(const b2Vec2 &pivot, qreal deltaRadians);

	b2BodyId baseBody() const;
	b2BodyId upperJawBody() const;
	b2BodyId lowerJawBody() const;

	/// Rigidly moves the base (with both jaws) to the pose given by \a localPos / \a localRotationDeg
	/// relative to the robot and re-welds it, keeping the current jaw opening.
	void repositionToLocalPose(const QPointF &localPos, qreal localRotationDeg);

private:
	Box2DPhysicsEngine *const mEngine; // Doesn't take ownership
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

	/// Jaw angles (degrees) computed by the last readback, to be pushed to the view item by the engine.
	qreal mRenderUpperDeg = 0;
	qreal mRenderLowerDeg = 0;

	/// Maps the servo \a power (percent) to the commanded jaw opening angle (degrees).
	/// @todo This linear mapping is a placeholder. Replace it with a proper interpolation of the
	/// opening angle over the applied power (real servo mechanics) when it is implemented.
	qreal commandedAngleDegreesForPower(int power) const;

	/// Welds the base to the robot body at their current relative pose.
	void connectToRobot();
};

}
}
}
}
