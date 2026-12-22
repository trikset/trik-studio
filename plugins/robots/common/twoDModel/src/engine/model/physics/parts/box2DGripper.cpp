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
/// @brief Implements the Box2D representation of a 2D model gripper.

#include "box2DGripper.h"

#include <vector>

#include <QtCore/QPair>
#include <QtCore/QPointF>
#include <QtCore/QVarLengthArray>
#include <QtCore/QtMath>
#include <QtGui/QPolygonF>

#include "twoDModel/engine/model/gripperGeometry.h"
#include "src/engine/model/physics/box2DPhysicsEngine.h"
#include "src/engine/view/scene/gripperItem.h"

using namespace twoDModel::model::physics;
using namespace twoDModel::model::physics::parts;

namespace {

/// Creates an empty dynamic body for a gripper part at the given world pose (scene pixels / degrees).
/// Bullet, so fast-moving parts (the gripper rides on the robot) do not tunnel through thin objects.
b2BodyId createGripperBody(const Box2DPhysicsEngine *engine, b2WorldId worldId, QPointF worldPosPx,
	qreal worldRotationDeg)
{
	auto bodyDef = b2DefaultBodyDef();
	bodyDef.type = b2_dynamicBody;
	bodyDef.isBullet = true;
	bodyDef.position = engine->positionToBox2D(worldPosPx);
	bodyDef.rotation = b2MakeRot(engine->angleToBox2D(worldRotationDeg));
	return b2CreateBody(worldId, &bodyDef);
}

/// Builds the shape definition shared by every gripper fixture.
b2ShapeDef gripperShapeDef(qreal density, qreal friction)
{
	auto shapeDef = b2DefaultShapeDef();
	shapeDef.density = static_cast<float>(density);
	shapeDef.material.friction = static_cast<float>(friction);
	shapeDef.material.restitution = 0.0f;
	shapeDef.material.userMaterialId = gripperMaterialId;
	return shapeDef;
}

/// Teleports a body to @a position / @a rotation and stops it.
void placeBody(b2BodyId bodyId, b2Vec2 position, b2Rot rotation)
{
	b2Body_SetTransform(bodyId, position, rotation);
	stopBody(bodyId);
}

/// World pose (pixels / degrees) of the gripper base for the given local pose relative to the robot.
QPair<QPointF, qreal> localPoseToWorld(const Box2DPhysicsEngine *engine, b2Vec2 robotPos, b2Rot robotRot,
	QPointF localPos, qreal localRotationDeg)
{
	const auto worldPos = robotPos + b2RotateVector(robotRot, engine->positionToBox2D(localPos));
	const auto worldAngle = b2Rot_GetAngle(b2MulRot(robotRot, b2MakeRot(engine->angleToBox2D(localRotationDeg))));
	return {engine->positionToScene(worldPos), engine->angleToScene(static_cast<float>(worldAngle))};
}

/// Adds a single convex polygon fixture converted from scene pixels to Box2D units.
void addPolygonFixture(const Box2DPhysicsEngine *engine, b2BodyId bodyId, const QPolygonF &polygonPx, qreal density,
	qreal friction)
{
	if (polygonPx.size() < 3 || polygonPx.size() > B2_MAX_POLYGON_VERTICES) {
		return;
	}

	std::vector<b2Vec2> vertices;
	vertices.reserve(polygonPx.size());
	for (const QPointF &point : polygonPx) {
		vertices.push_back(engine->positionToBox2D(point));
	}

	const auto hull = b2ComputeHull(vertices.data(), static_cast<int>(vertices.size()));
	if (!b2ValidateHull(&hull)) {
		return;
	}
	const auto polygon = b2MakePolygon(&hull, 0.0f);
	auto shapeDef = gripperShapeDef(density, friction);
	b2CreatePolygonShape(bodyId, &shapeDef, &polygon);
}

/// Adds the convex jaw polygons (discs and band slices) as fixtures of @a jawId.
void addJawFixtures(const Box2DPhysicsEngine *engine, b2BodyId jawId, bool mirrored, qreal density, qreal friction,
	qreal tipFriction, int bandSlices)
{
	const auto polygons = twoDModel::model::gripperGeometry::jawPolygons(mirrored, bandSlices,
		twoDModel::model::gripperGeometry::jawDiscSides);
	for (int i = 0; i < static_cast<int>(polygons.size()); ++i) {
		const auto isTip = i == twoDModel::model::gripperGeometry::jawTipDiscIndex;
		addPolygonFixture(engine, jawId, polygons[i], density, isTip ? tipFriction : friction);
	}
}

/// Maps a pivot given in the base's local pixels to the world using the base world pose.
QPointF pivotToWorld(const QPair<QPointF, qreal> &basePose, QPointF localPivot)
{
	QTransform transform;
	transform.translate(basePose.first.x(), basePose.first.y());
	transform.rotate(basePose.second);
	return transform.map(localPivot);
}

}

qreal Box2DGripper::commandedAngleDegreesForPower(int power) const
{
	return jawOpeningAngleDegrees(power, mParameters.maxAngleDeg);
}

Box2DGripper::Box2DGripper(Box2DPhysicsEngine *engine, view::GripperItem *item, const QPolygonF &baseCollidingPolygon,
	const model::GripperParameters &parameters, b2BodyId robotBody, QPointF localPos, qreal localRotationDeg)
	: mEngine(engine)
	, mItem(item)
	, mParameters(parameters)
	, mRobotBody(robotBody)
{
	const b2WorldId worldId = engine->box2DWorldId();
	const auto maxOpenRad = qDegreesToRadians(mParameters.maxAngleDeg);

	// World pose of the base computed from the robot body and the gripper's local pose, so the physics
	// starts exactly where the model says (independent of the frame-quantized graphics).
	const auto robotTransform = b2Body_GetTransform(mRobotBody);
	const auto basePose = localPoseToWorld(engine, robotTransform.p, robotTransform.q, localPos, localRotationDeg);

	// Base: a dynamic body (a single rectangle covering the plate) welded to the robot, so contacts
	// with the environment are transmitted to the robot instead of being pushed through by an
	// infinitely strong kinematic body.
	mBaseId = createGripperBody(engine, worldId, basePose.first, basePose.second);
	addPolygonFixture(engine, mBaseId, baseCollidingPolygon.boundingRect(), mParameters.baseDensity,
		mParameters.friction);

	// Jaws: dynamic bodies hinged to the base at their pivots. The servo torque applied by the joint
	// motors presses them on an object, which is then held by friction (no weld). The jaw shape is the
	// set of convex polygons from the shared gripper geometry, one Box2D polygon fixture per piece.
	const auto createJaw = [&](QPointF localPivot, bool mirrored) {
		const b2BodyId jawId =
			createGripperBody(engine, worldId, pivotToWorld(basePose, localPivot), basePose.second);
		addJawFixtures(engine, jawId, mirrored, mParameters.jawDensity, mParameters.friction,
			mParameters.tipFriction, mParameters.bandSlices);
		return jawId;
	};
	mUpperJawId = createJaw(model::gripperGeometry::upperJawPivot, false);
	mLowerJawId = createJaw(model::gripperGeometry::lowerJawPivot, true);

	// Hinge each jaw to the base at its pivot. At creation the jaws are aligned with the base (joint
	// angle 0 = closed), so the upper jaw works in [0, +max] and the lower one in [-max, 0].
	const auto hingeJaw = [&](b2BodyId jawId, QPointF pivotLocal, b2JointId &joint, bool upper) {
		if (!b2Body_IsValid(jawId) || !b2Body_IsValid(mBaseId)) {
			return;
		}
		auto def = b2DefaultRevoluteJointDef();
		def.base.bodyIdA = mBaseId;
		def.base.bodyIdB = jawId;
		def.base.localFrameA.p = engine->positionToBox2D(pivotLocal);
		def.base.localFrameA.q = b2Rot_identity;
		def.base.localFrameB.p = b2Vec2 {0.0f, 0.0f}; // the jaw origin is its pivot
		def.base.localFrameB.q = b2Rot_identity;
		def.enableLimit = true;
		def.lowerAngle = upper ? 0.0f : static_cast<float>(-maxOpenRad);
		def.upperAngle = upper ? static_cast<float>(maxOpenRad) : 0.0f;
		def.enableMotor = true;
		def.maxMotorTorque = static_cast<float>(mParameters.maxJawTorque);
		def.base.collideConnected = false;
		joint = b2CreateRevoluteJoint(worldId, &def);
	};
	hingeJaw(mUpperJawId, model::gripperGeometry::upperJawPivot, mUpperJoint, true);
	hingeJaw(mLowerJawId, model::gripperGeometry::lowerJawPivot, mLowerJoint, false);

	connectToRobot();
}

void Box2DGripper::resetToPower(int power)
{
	const auto maxOpen = qDegreesToRadians(mParameters.maxAngleDeg);
	mServoOpen = qBound(0.0, qDegreesToRadians(commandedAngleDegreesForPower(power)), maxOpen);
	mPadOpen = mServoOpen;
	setPadSpeed(0.0f);

	if (b2Body_IsValid(mBaseId)) {
		const auto baseAngle = b2Rot_GetAngle(b2Body_GetRotation(mBaseId));
		const auto placeJaw = [](b2BodyId jawId, float angle) {
			if (!b2Body_IsValid(jawId)) {
				return;
			}
			placeBody(jawId, b2Body_GetPosition(jawId), b2MakeRot(angle));
			b2Body_SetAwake(jawId, true);
		};
		placeJaw(mUpperJawId, static_cast<float>(baseAngle + mServoOpen));
		placeJaw(mLowerJawId, static_cast<float>(baseAngle - mServoOpen));
	}

	mRenderUpperDeg = qRadiansToDegrees(mServoOpen);
	mRenderLowerDeg = qRadiansToDegrees(mServoOpen);
}

void Box2DGripper::connectToRobot()
{
	if (!b2Body_IsValid(mRobotBody) || !b2Body_IsValid(mBaseId)) {
		return;
	}

	const auto anchor = b2Body_GetWorldCenterOfMass(mBaseId);
	auto def = b2DefaultWeldJointDef();
	def.base.bodyIdA = mRobotBody;
	def.base.bodyIdB = mBaseId;
	def.base.localFrameA.p = b2Body_GetLocalPoint(mRobotBody, anchor);
	def.base.localFrameA.q = b2InvMulRot(b2Body_GetRotation(mRobotBody), b2Body_GetRotation(mBaseId));
	def.base.localFrameB.p = b2Body_GetLocalCenterOfMass(mBaseId);
	def.base.localFrameB.q = b2MakeRot(0.0f);
	def.linearHertz = static_cast<float>(mParameters.mountLinearHertz);
	def.angularHertz = static_cast<float>(mParameters.mountAngularHertz);
	def.linearDampingRatio = static_cast<float>(mParameters.mountLinearDamping);
	def.angularDampingRatio = static_cast<float>(mParameters.mountAngularDamping);
	def.base.collideConnected = false;
	mRobotJoint = b2CreateWeldJoint(mEngine->box2DWorldId(), &def);
}

void Box2DGripper::repositionToLocalPose(QPointF localPos, qreal localRotationDeg)
{
	if (!b2Body_IsValid(mRobotBody) || !b2Body_IsValid(mBaseId)) {
		return;
	}

	const auto robotTransform = b2Body_GetTransform(mRobotBody);
	const auto desiredPose =
		localPoseToWorld(mEngine, robotTransform.p, robotTransform.q, localPos, localRotationDeg);
	const auto desiredPos = mEngine->positionToBox2D(desiredPose.first);
	const auto desiredAngle = mEngine->angleToBox2D(desiredPose.second);

	const auto currentPos = b2Body_GetPosition(mBaseId);
	const auto currentAngle = b2Rot_GetAngle(b2Body_GetRotation(mBaseId));
	const auto deltaAngle = b2UnwindAngle(desiredAngle - currentAngle);
	const auto deltaRot = b2MakeRot(static_cast<float>(deltaAngle));

	for (const b2BodyId bodyId : bodyIds()) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		const auto relative = b2Body_GetPosition(bodyId) - currentPos;
		placeBody(bodyId, desiredPos + b2RotateVector(deltaRot, relative),
			b2MulRot(deltaRot, b2Body_GetRotation(bodyId)));
	}

	if (b2Joint_IsValid(mRobotJoint)) {
		b2DestroyJoint(mRobotJoint);
	}
	mRobotJoint = b2_nullJointId;
	connectToRobot();
}

Box2DGripper::~Box2DGripper()
{
	if (b2Body_IsValid(mUpperJawId)) {
		b2DestroyBody(mUpperJawId);
	}
	if (b2Body_IsValid(mLowerJawId)) {
		b2DestroyBody(mLowerJawId);
	}
	if (b2Body_IsValid(mBaseId)) {
		b2DestroyBody(mBaseId);
	}
}

void Box2DGripper::translate(b2Vec2 shift) const
{
	if (b2LengthSquared(shift) <= 0.0f) {
		return;
	}

	for (const b2BodyId bodyId : bodyIds()) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		placeBody(bodyId, b2Body_GetPosition(bodyId) + shift, b2Body_GetRotation(bodyId));
	}
}

void Box2DGripper::setPadSpeed(float speed)
{
	if (speed == mPadSpeed) {
		return;
	}
	mPadSpeed = speed;
	for (const auto jaw : {mUpperJawId, mLowerJawId}) {
		QVarLengthArray<b2ShapeId> shapes(b2Body_GetShapeCount(jaw));
		const auto count = b2Body_GetShapes(jaw, shapes.data(), shapes.size());
		for (int i = 0; i < count; ++i) {
			auto material = b2Shape_GetSurfaceMaterial(shapes[i]);
			// Opposing contact normals need opposite tangent speeds to draw cargo towards the base.
			material.tangentSpeed = B2_ID_EQUALS(jaw, mUpperJawId) ? speed : -speed;
			b2Shape_SetSurfaceMaterial(shapes[i], material);
		}
	}
}

void Box2DGripper::prepareStep(qreal secondsInterval, int power)
{
	if (!b2Body_IsValid(mRobotBody)) {
		return;
	}

	const auto angleDeg = commandedAngleDegreesForPower(power);

	// The base is welded to the robot, so it follows it by itself. Moving/rotating the attachment
	// relative to the robot is handled by attachmentUpdated() -> repositionToLocalPose().

	// Shared servo opening advanced at a limited rate; the jaws are plain position servos driven by
	// their motors with a torque limit, so closing resumes automatically once the obstacle is gone.
	const auto maxOpen = qDegreesToRadians(mParameters.maxAngleDeg);
	const auto desiredOpen = qBound(0.0, qDegreesToRadians(angleDeg), maxOpen);

	const auto maxMotorSpeed = mParameters.maxJawMotorSpeed;
	const auto motorGain = mParameters.jawMotorGain;
	const auto maxTorque = mParameters.maxJawTorque;

	if (secondsInterval > 0.0) {
		const auto maxDelta = maxMotorSpeed * secondsInterval;
		const auto delta = qBound(-maxDelta, desiredOpen - mServoOpen, maxDelta);
		mServoOpen = qBound(0.0, mServoOpen + delta, maxOpen);
		// Model a short seating stroke through contact friction. Follow the unloaded servo response,
		// not the stalled hinge error: a held object must not keep feeding inward under constant torque.
		const auto previousPadOpen = mPadOpen;
		mPadOpen += (mServoOpen - mPadOpen) * qMin(1.0, motorGain * secondsInterval);
		if (qFuzzyIsNull(mPadOpen - mServoOpen)) {
			mPadOpen = mServoOpen;
		}
		const auto closingTravel = delta <= 0 ? qMax(0.0, previousPadOpen - mPadOpen) : 0.0;
		setPadSpeed(mEngine->pxToM(mParameters.padTravelPerRadian * closingTravel)
			    / static_cast<float>(secondsInterval));
	} else {
		mServoOpen = desiredOpen;
		mPadOpen = desiredOpen;
		setPadSpeed(0.0f);
	}

	const auto driveJaw = [&](b2JointId joint, qreal targetAngleRad) {
		if (!b2Joint_IsValid(joint)) {
			return;
		}
		const auto currentAngle = static_cast<qreal>(b2RevoluteJoint_GetAngle(joint));
		// Setting a joint motor does not wake a sleeping body, so a resting jaw would ignore new servo
		// commands. Wake it only when there is actually something to move, so the island can still sleep
		// when the servo is idle.
		if (qAbs(targetAngleRad - currentAngle) > 1e-3) {
			const b2BodyId jawBody = b2Joint_GetBodyB(joint);
			if (b2Body_IsValid(jawBody)) {
				b2Body_SetAwake(jawBody, true);
			}
		}
		const auto speed = qBound(-maxMotorSpeed, (targetAngleRad - currentAngle) * motorGain, maxMotorSpeed);
		b2RevoluteJoint_SetMotorSpeed(joint, static_cast<float>(speed));
		b2RevoluteJoint_SetMaxMotorTorque(joint, static_cast<float>(maxTorque));
	};

	// Do not drive the motor into the mechanical end stops. A velocity motor that keeps trying to
	// reach a target at (or just past) a stop applies its full stall torque to the base continuously,
	// and that torque is felt by the robot as a kick (most noticeable when the jaws snap fully open).
	// Keeping a small margin lets the servo settle just short of the stop instead of grinding into it.
	const auto limitMargin = qDegreesToRadians(mParameters.limitMarginDeg);
	const auto limitedOpen = qBound(limitMargin, mServoOpen, qMax(limitMargin, maxOpen - limitMargin));
	driveJaw(mUpperJoint, limitedOpen);
	driveJaw(mLowerJoint, -limitedOpen);
}

void Box2DGripper::synchronizeSubstep(float substepSeconds)
{
	if (!b2Body_IsValid(mUpperJawId) || !b2Body_IsValid(mLowerJawId) || !b2Body_IsValid(mBaseId)
		|| substepSeconds <= 0.0f) {
		return;
	}

	const auto inertiaUpper = b2Body_GetRotationalInertia(mUpperJawId);
	const auto inertiaLower = b2Body_GetRotationalInertia(mLowerJawId);
	const auto inertiaBase = b2Body_GetRotationalInertia(mBaseId);
	if (inertiaUpper <= 0.0f || inertiaLower <= 0.0f || inertiaBase <= 0.0f) {
		return;
	}
	// The gear correction is a constraint between the jaw openings measured relative to the base:
	// C = (thetaUpper - thetaBase) + (thetaLower - thetaBase). A proper constraint impulse therefore
	// acts +1 on each jaw and -2 on the base, which keeps the total angular momentum unchanged. Without
	// the -2 reaction the manual projection injects a net angular impulse into the welded base+robot,
	// which shows up as the robot slowly rotating when an asymmetric object is squeezed/opened.
	const auto invInertiaSum = 1.0f / inertiaUpper + 1.0f / inertiaLower + 4.0f / inertiaBase;

	const auto baseAngle = b2Rot_GetAngle(b2Body_GetRotation(mBaseId));
	const auto baseAngularVelocity = b2Body_GetAngularVelocity(mBaseId);

	// The openings are oUpper = thetaUpper - thetaBase and oLower = -(thetaLower - thetaBase), so
	// their difference is C = oUpper - oLower = (thetaUpper - thetaBase) + (thetaLower - thetaBase).
	// An equal angular impulse applied to both jaws changes the two openings in opposite directions,
	// i.e. it corrects exactly this difference while leaving the common (symmetric) opening alone.
	const auto upperAngle = b2Rot_GetAngle(b2Body_GetRotation(mUpperJawId));
	const auto lowerAngle = b2Rot_GetAngle(b2Body_GetRotation(mLowerJawId));
	const auto openingDifference = b2UnwindAngle((upperAngle - baseAngle) + (lowerAngle - baseAngle));

	const auto upperRate = b2Body_GetAngularVelocity(mUpperJawId) - baseAngularVelocity;
	const auto lowerRate = b2Body_GetAngularVelocity(mLowerJawId) - baseAngularVelocity;
	const auto differenceRate = upperRate + lowerRate;

	// Baumgarte stabilisation: remove a fraction of the remaining difference each substep and stop
	// its rate of growth. The correction is clamped so a large transient cannot inject unbounded
	// energy.
	constexpr float biasFactor = 0.2f;
	constexpr float maxCorrectionRate = 40.0f; // rad/s
	const auto bias = biasFactor * openingDifference / substepSeconds;
	const auto correction = qBound(-maxCorrectionRate, -(differenceRate + bias), maxCorrectionRate);
	const auto impulse = correction / invInertiaSum;

	b2Body_ApplyAngularImpulse(mUpperJawId, impulse, true);
	b2Body_ApplyAngularImpulse(mLowerJawId, impulse, true);
	// The reaction that makes the coupling internal: no net angular impulse enters the robot.
	b2Body_ApplyAngularImpulse(mBaseId, -2.0f * impulse, true);
}

void Box2DGripper::readback()
{
	const auto maxAngle = mParameters.maxAngleDeg;
	const auto maxOpen = qDegreesToRadians(maxAngle);

	// Read the real jaw openings from the joint angles. The upper jaw works in [0, +max] and the
	// lower one in [-max, 0], so their magnitudes are the openings.
	const auto upperOpen = b2Joint_IsValid(mUpperJoint)
	                               ? qBound(0.0, static_cast<qreal>(b2RevoluteJoint_GetAngle(mUpperJoint)), maxOpen)
	                               : 0.0;
	const auto lowerOpen =
		b2Joint_IsValid(mLowerJoint)
			? qBound(0.0, -static_cast<qreal>(b2RevoluteJoint_GetAngle(mLowerJoint)), maxOpen)
			: 0.0;

	mRenderUpperDeg = qRadiansToDegrees(upperOpen);
	mRenderLowerDeg = qRadiansToDegrees(lowerOpen);
}

void Box2DGripper::updateViewItem()
{
	mItem->setRenderAngles(mRenderUpperDeg, mRenderLowerDeg);
}

std::vector<b2BodyId> Box2DGripper::bodyIds() const
{
	return {mBaseId, mUpperJawId, mLowerJawId};
}
