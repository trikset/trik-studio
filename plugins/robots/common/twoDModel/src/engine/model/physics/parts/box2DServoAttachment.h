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
/// @brief Declares the interface for a Box2D representation of a 2D servo attachment.

#pragma once

#include <QtCore/QPointF>
#include <QtCore/QVector>

#include <box2d/box2d.h>

namespace twoDModel {
namespace model {
namespace physics {
namespace parts {

/// Interface for the physics representation of a 2D servo attachment (gripper, kicker and so on).
class Box2DServoAttachment
{
public:
	virtual ~Box2DServoAttachment() = default;

	/// Drives the attachment to the state commanded by the given servo @a power.
	virtual void prepareStep(qreal secondsInterval, int power) = 0;

	/// Applies an optional constraint between solver substeps. Default implementation does nothing.
	virtual void synchronizeSubstep(float substepSeconds) = 0;

	/// Reads the simulated state back so the view can follow it.
	virtual void readback() = 0;

	/// Pushes the last readback state to the view item.
	virtual void syncView() = 0;

	/// Immediately places the attachment at the state commanded by @a power without simulating the motion.
	virtual void resetToPower(int power) = 0;

	/// Rigidly moves the attachment by the given world shift.
	virtual void translate(b2Vec2 shift) = 0;

	/// Rigidly rotates the attachment around the given world point.
	virtual void rotateAround(b2Vec2 pivot, qreal deltaRadians) = 0;

	/// Rigidly moves the attachment to the pose relative to the robot and re-welds it.
	virtual void repositionToLocalPose(QPointF localPos, qreal localRotationDeg) = 0;

	/// Bodies used for collision filtering with the robot, its wheels and sensors.
	virtual QVector<b2BodyId> bodyIds() const = 0;
};

}
}
}
}
