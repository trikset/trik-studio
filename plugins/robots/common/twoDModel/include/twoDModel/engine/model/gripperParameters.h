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
/// @brief Declares the gripper geometry and tuning parameters shared with the physics layer.

#pragma once

#include <QtCore/QPointF>
#include <QtCore/QtGlobal>

namespace twoDModel {
namespace model {

/// Maps a servo power/state in percent (0 = fully open, 100 = fully closed) to the jaw opening angle in
/// degrees, clamping the percent into the valid range. Single source of the percent-to-angle mapping.
inline qreal jawOpeningAngleDegrees(qreal percent, qreal maxAngleDeg)
{
	const auto closedFraction = qBound(0.0, percent / 100.0, 1.0);
	return (1.0 - closedFraction) * maxAngleDeg;
}

/// Physical and behavioural parameters of a gripper, defined by the gripper item and consumed by
/// the physics layer. This way the tuning values are not hardcoded inside the physics engine; they
/// are owned (and can eventually be serialized) by the item, like other solid items own their
/// mass/friction.
struct GripperParameters {
	/// Maximum jaw opening angle (degrees).
	qreal maxAngleDeg = 90.0;

	/// Contact friction of the gripper parts (base and jaws). Mixed with the other body's friction by
	/// Box2D (sqrt(fA*fB)), exactly like every other object pair.
	qreal friction = 4.0;
	/// Contact friction of the jaw tip disc. Kept lower than the main claw so an object caught only by
	/// the very edge slips more readily while the root and band still hold it strongly.
	qreal tipFriction = 1.0;
	/// Density of the base plate fixture. The base is a dynamic body welded to the robot, so this
	/// contributes to the robot's mass/inertia. A heavier base absorbs more of the jaw reaction, at
	/// the cost of shifting the robot's mass and inertia.
	qreal baseDensity = 1.0;
	/// Density of the jaw fixtures. The jaws are dynamic bodies, so this sets their mass.
	qreal jawDensity = 0.3;
	/// Number of rectangular slices used to approximate the claw band fixture.
	int bandSlices = 8;

	/// Motor torque of each jaw joint (Box2D units). This is the clamping strength: the jaws press
	/// the object with torque / lever arm, and the object is held by friction. Larger values hold
	/// stronger but transmit more reaction torque into the robot.
	qreal maxJawTorque = 16.0;
	/// Maximal motor angular speed of the jaws (radians per second).
	qreal maxJawMotorSpeed = 4.0;
	/// Proportional gain that converts the remaining angle error into the commanded motor speed.
	qreal jawMotorGain = 8.0;
	/// Inward travel of the contact surface (scene pixels per radian of servo closing stroke). The
	/// conveyor speed is derived from it only while the jaws close.
	qreal padTravelPerRadian = 10.0;

	/// Mount compliance of the weld that attaches the base to the robot. A soft mount absorbs part of
	/// the jaw reaction instead of transmitting it into the robot. 0 Hz means a rigid mount (maximum
	/// stiffness); larger values make it a softer spring.
	qreal mountLinearHertz = 0.0;
	qreal mountAngularHertz = 0.0;
	qreal mountLinearDamping = 0.0;
	qreal mountAngularDamping = 0.0;

	/// The motor target is kept this far (degrees) from the mechanical end stops so the servo never
	/// grinds against a stop with its full stall torque.
	qreal limitMarginDeg = 1.0;
};

}
}
