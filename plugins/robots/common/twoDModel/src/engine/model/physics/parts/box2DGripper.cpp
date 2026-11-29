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

#include "box2DGripper.h"

#include <cmath>
#include <vector>

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtCore/QtMath>
#include <QtGui/QPolygonF>
#include <QtGui/QTransform>

#include <qrutils/mathUtils/math.h>

#include "twoDModel/engine/model/constants.h"
#include "src/engine/model/physics/box2DPhysicsEngine.h"

using namespace twoDModel::model::physics;
using namespace twoDModel::model::physics::parts;

namespace {

const qreal pxPerMm = twoDModel::pixelsInCm / 10.0;

/// Small filler discs at the band ends. The root circle, the curved band and the tip circle are only
/// tangent to each other, so their union has a sharp cusp that a small object can wedge into. The
/// fillers overlap both neighbours and turn the cusp into a smooth convex bump.
constexpr qreal jawJointFillMm = 1.0;

/// Creates an empty body of the given type at the given scene-space pose.
b2BodyId createBodyWithType(Box2DPhysicsEngine *engine, b2WorldId worldId, b2BodyType type, const QPointF &worldPosPx,
	qreal worldRotationDeg)
{
	auto bodyDef = b2DefaultBodyDef();
	bodyDef.type = type;
	// Fast-moving parts (the gripper moves with the robot) must not tunnel through thin objects.
	bodyDef.isBullet = true;
	bodyDef.position = engine->positionToBox2D(worldPosPx);
	bodyDef.rotation = b2MakeRot(engine->angleToBox2D(worldRotationDeg));
	return b2CreateBody(worldId, &bodyDef);
}

void addCircleFixture(Box2DPhysicsEngine *engine, b2BodyId bodyId, const QPointF &centerPx, qreal radiusPx,
	qreal density, qreal friction)
{
	b2Circle circle = {};
	circle.center = engine->positionToBox2D(centerPx);
	circle.radius = static_cast<float>(engine->pxToM(radiusPx));
	auto shapeDef = b2DefaultShapeDef();
	shapeDef.density = static_cast<float>(density);
	shapeDef.material.friction = static_cast<float>(friction);
	shapeDef.material.restitution = 0.0f;
	shapeDef.material.userMaterialId = gripperMaterialId;
	b2CreateCircleShape(bodyId, &shapeDef, &circle);
}

void addPolygonFixture(Box2DPhysicsEngine *engine, b2BodyId bodyId, const QPolygonF &polygonPx, qreal density,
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
	auto shapeDef = b2DefaultShapeDef();
	shapeDef.density = static_cast<float>(density);
	shapeDef.material.friction = static_cast<float>(friction);
	shapeDef.material.restitution = 0.0f;
	shapeDef.material.userMaterialId = gripperMaterialId;
	b2CreatePolygonShape(bodyId, &shapeDef, &polygon);
}

void addCapsuleFixture(Box2DPhysicsEngine *engine, b2BodyId bodyId, const QPointF &fromPx, const QPointF &toPx,
	qreal radiusPx, qreal density, qreal friction)
{
	b2Capsule capsule = {};
	capsule.center1 = engine->positionToBox2D(fromPx);
	capsule.center2 = engine->positionToBox2D(toPx);
	capsule.radius = static_cast<float>(engine->pxToM(radiusPx));
	auto shapeDef = b2DefaultShapeDef();
	shapeDef.density = static_cast<float>(density);
	shapeDef.material.friction = static_cast<float>(friction);
	shapeDef.material.restitution = 0.0f;
	shapeDef.material.userMaterialId = gripperMaterialId;
	b2CreateCapsuleShape(bodyId, &shapeDef, &capsule);
}

QPointF mirrorHorizontally(const QPointF &point)
{
	return {point.x(), -point.y()};
}

/// One straight segment of the claw band's center line, in jaw-local pixels.
struct BandSegment {
	QPointF from;
	QPointF to;
};

/// Builds the center line of the claw band as a polyline along the mid-radius arc. The band itself is
/// a chain of capsules (round-ended segments) along this line, so its gripping surface is smooth and
/// has no polygon seams or facet vertices for an object to catch on.
QList<BandSegment> buildBandSegments(const twoDModel::model::JawGeometry &geometry, bool mirrored, int segments)
{
	const auto mapPoint = [mirrored](const QPointF &point) { return mirrored ? mirrorHorizontally(point) : point; };

	const auto startAngle = std::atan2(geometry.bandStart.y() - geometry.clawCenter.y(),
		geometry.bandStart.x() - geometry.clawCenter.x());
	const auto endAngle = std::atan2(geometry.bandEnd.y() - geometry.clawCenter.y(),
		geometry.bandEnd.x() - geometry.clawCenter.x());
	qreal delta = endAngle - startAngle;
	while (delta <= -mathUtils::pi) {
		delta += 2 * mathUtils::pi;
	}
	while (delta > mathUtils::pi) {
		delta -= 2 * mathUtils::pi;
	}

	const auto midRadius = 0.5 * (geometry.innerRadius + geometry.outerRadius);
	const int count = qMax(1, segments);
	QList<BandSegment> result;
	QPointF previous;
	for (int i = 0; i <= count; ++i) {
		const auto angle = startAngle + delta * i / count;
		const auto point =
			mapPoint(geometry.clawCenter + midRadius * QPointF(std::cos(angle), std::sin(angle)));
		if (i > 0) {
			result << BandSegment {previous, point};
		}
		previous = point;
	}
	return result;
}

void addJawFixtures(Box2DPhysicsEngine *engine, b2BodyId bodyId, const twoDModel::model::JawGeometry &geometry,
	bool mirrored, qreal density, qreal friction, int bandSlices)
{
	const auto mapPoint = [mirrored](const QPointF &point) { return mirrored ? mirrorHorizontally(point) : point; };

	addCircleFixture(engine, bodyId, mapPoint(geometry.rootCenter), geometry.rootRadius, density, friction);
	addCircleFixture(engine, bodyId, mapPoint(geometry.tipCenter), geometry.tipRadius, density, friction);
	// Fill the cusps where the band meets the root and tip circles.
	addCircleFixture(engine, bodyId, mapPoint(geometry.bandStart), jawJointFillMm * pxPerMm, density, friction);
	addCircleFixture(engine, bodyId, mapPoint(geometry.bandEnd), jawJointFillMm * pxPerMm, density, friction);
	const auto bandRadiusPx = 0.5 * (geometry.outerRadius - geometry.innerRadius);
	for (const BandSegment &segment : buildBandSegments(geometry, mirrored, bandSlices)) {
		addCapsuleFixture(engine, bodyId, segment.from, segment.to, bandRadiusPx, density, friction);
	}
}

}

qreal Box2DGripper::commandedAngleDegreesForPower(int power) const
{
	// @todo This linear mapping is a placeholder. Replace it with a proper interpolation of the
	// opening angle over the applied power (real servo mechanics) when it is implemented.
	const auto closedFraction = qBound(0.0, power / 100.0, 1.0);
	return (1.0 - closedFraction) * mParameters.maxAngleDeg;
}

Box2DGripper::Box2DGripper(Box2DPhysicsEngine *engine, const QPolygonF &baseCollidingPolygon,
	const model::GripperParameters &parameters, b2BodyId robotBody, const QPointF &localPos, qreal localRotationDeg,
	int initialPower)
	: mEngine(engine)
	, mParameters(parameters)
	, mRobotBody(robotBody)
{
	const b2WorldId worldId = engine->box2DWorldId();
	const auto maxOpenRad = qDegreesToRadians(mParameters.maxAngleDeg);

	// World pose of the base computed from the robot body and the gripper's local pose, so the physics
	// starts exactly where the model says (independent of the frame-quantized graphics).
	const auto robotTransform = b2Body_GetTransform(mRobotBody);
	const auto baseCenterBox =
		robotTransform.p + b2RotateVector(robotTransform.q, engine->positionToBox2D(localPos));
	const auto baseAngleBox =
		b2Rot_GetAngle(b2MulRot(robotTransform.q, b2MakeRot(engine->angleToBox2D(localRotationDeg))));
	const auto baseCenter = engine->positionToScene(baseCenterBox);
	const auto baseRotationDeg = engine->angleToScene(static_cast<float>(baseAngleBox));

	const auto baseTransform = QTransform().translate(baseCenter.x(), baseCenter.y()).rotate(baseRotationDeg);
	const auto upperPivot = baseTransform.map(mParameters.upperPivot);
	const auto lowerPivot = baseTransform.map(mParameters.lowerPivot);

	// Base: a dynamic body (a single rectangle covering the plate) welded to the robot, so contacts
	// with the environment are transmitted to the robot instead of being pushed through by an
	// infinitely strong kinematic body.
	mBaseId = createBodyWithType(engine, worldId, b2_dynamicBody, baseCenter, baseRotationDeg);
	const auto baseRect = baseCollidingPolygon.boundingRect();
	QPolygonF baseRectangle;
	baseRectangle << baseRect.topLeft() << baseRect.topRight() << baseRect.bottomRight() << baseRect.bottomLeft();
	addPolygonFixture(engine, mBaseId, baseRectangle, mParameters.baseDensity, mParameters.friction);

	// Jaws: dynamic bodies hinged to the base. The servo torque applied by the joint motors presses
	// them on an object, which is then held by friction (no weld).
	mUpperJawId = createBodyWithType(engine, worldId, b2_dynamicBody, upperPivot, baseRotationDeg);
	addJawFixtures(engine, mUpperJawId, mParameters.jaw, false, mParameters.jawDensity, mParameters.friction,
		mParameters.bandSlices);

	mLowerJawId = createBodyWithType(engine, worldId, b2_dynamicBody, lowerPivot, baseRotationDeg);
	addJawFixtures(engine, mLowerJawId, mParameters.jaw, true, mParameters.jawDensity, mParameters.friction,
		mParameters.bandSlices);

	// Hinge each jaw to the base at its pivot. At creation the jaws are aligned with the base (joint
	// angle 0 = closed), so the upper jaw works in [0, +max] and the lower one in [-max, 0].
	const auto hingeJaw = [&](b2BodyId jawId, const QPointF &pivotLocal, b2JointId &joint, bool upper) {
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
	hingeJaw(mUpperJawId, mParameters.upperPivot, mUpperJoint, true);
	hingeJaw(mLowerJawId, mParameters.lowerPivot, mLowerJoint, false);

	connectToRobot();
	resetToPower(initialPower);
}

void Box2DGripper::resetToPower(int power)
{
	const auto maxOpen = qDegreesToRadians(mParameters.maxAngleDeg);
	mServoOpen = qBound(0.0, qDegreesToRadians(commandedAngleDegreesForPower(power)), maxOpen);

	if (b2Body_IsValid(mBaseId)) {
		const auto baseAngle = b2Rot_GetAngle(b2Body_GetRotation(mBaseId));
		if (b2Body_IsValid(mUpperJawId)) {
			b2Body_SetTransform(mUpperJawId, b2Body_GetPosition(mUpperJawId),
				b2MakeRot(static_cast<float>(baseAngle + mServoOpen)));
			b2Body_SetLinearVelocity(mUpperJawId, b2Vec2 {0.0f, 0.0f});
			b2Body_SetAngularVelocity(mUpperJawId, 0.0f);
			b2Body_SetAwake(mUpperJawId, true);
		}
		if (b2Body_IsValid(mLowerJawId)) {
			b2Body_SetTransform(mLowerJawId, b2Body_GetPosition(mLowerJawId),
				b2MakeRot(static_cast<float>(baseAngle - mServoOpen)));
			b2Body_SetLinearVelocity(mLowerJawId, b2Vec2 {0.0f, 0.0f});
			b2Body_SetAngularVelocity(mLowerJawId, 0.0f);
			b2Body_SetAwake(mLowerJawId, true);
		}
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
	// Mount compliance. The jaw servo reaction is transmitted to the robot through this weld. A soft
	// mount lets the base absorb part of it instead of kicking the robot. 0 Hz = rigid (max stiffness).
	def.linearHertz = static_cast<float>(mParameters.mountLinearHertz);
	def.angularHertz = static_cast<float>(mParameters.mountAngularHertz);
	def.linearDampingRatio = static_cast<float>(mParameters.mountLinearDamping);
	def.angularDampingRatio = static_cast<float>(mParameters.mountAngularDamping);
	def.base.collideConnected = false;
	mRobotJoint = b2CreateWeldJoint(mEngine->box2DWorldId(), &def);
}

void Box2DGripper::repositionToLocalPose(const QPointF &localPos, qreal localRotationDeg)
{
	if (!b2Body_IsValid(mRobotBody) || !b2Body_IsValid(mBaseId)) {
		return;
	}

	const auto robotTransform = b2Body_GetTransform(mRobotBody);
	const auto desiredPos = robotTransform.p + b2RotateVector(robotTransform.q, mEngine->positionToBox2D(localPos));
	const auto desiredAngle =
		b2Rot_GetAngle(b2MulRot(robotTransform.q, b2MakeRot(mEngine->angleToBox2D(localRotationDeg))));

	const auto currentPos = b2Body_GetPosition(mBaseId);
	const auto currentAngle = b2Rot_GetAngle(b2Body_GetRotation(mBaseId));
	qreal deltaAngle = desiredAngle - currentAngle;
	while (deltaAngle > mathUtils::pi) {
		deltaAngle -= 2 * mathUtils::pi;
	}
	while (deltaAngle < -mathUtils::pi) {
		deltaAngle += 2 * mathUtils::pi;
	}
	const auto deltaRot = b2MakeRot(static_cast<float>(deltaAngle));

	const b2BodyId bodies[] = {mBaseId, mUpperJawId, mLowerJawId};
	for (const b2BodyId bodyId : bodies) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		const auto relative = b2Body_GetPosition(bodyId) - currentPos;
		b2Body_SetTransform(bodyId, desiredPos + b2RotateVector(deltaRot, relative),
			b2MulRot(deltaRot, b2Body_GetRotation(bodyId)));
		b2Body_SetLinearVelocity(bodyId, b2Vec2 {0.0f, 0.0f});
		b2Body_SetAngularVelocity(bodyId, 0.0f);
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

void Box2DGripper::translate(const b2Vec2 &shift)
{
	if (b2LengthSquared(shift) <= 0.0f) {
		return;
	}

	const b2BodyId bodies[] = {mBaseId, mUpperJawId, mLowerJawId};
	for (const b2BodyId bodyId : bodies) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		b2Body_SetTransform(bodyId, b2Body_GetPosition(bodyId) + shift, b2Body_GetRotation(bodyId));
		b2Body_SetLinearVelocity(bodyId, b2Vec2 {0.0f, 0.0f});
		b2Body_SetAngularVelocity(bodyId, 0.0f);
	}
}

void Box2DGripper::rotateAround(const b2Vec2 &pivot, qreal deltaRadians)
{
	if (qAbs(deltaRadians) <= 0.0) {
		return;
	}

	const auto deltaRotation = b2MakeRot(static_cast<float>(deltaRadians));
	const b2BodyId bodies[] = {mBaseId, mUpperJawId, mLowerJawId};
	for (const b2BodyId bodyId : bodies) {
		if (!b2Body_IsValid(bodyId)) {
			continue;
		}
		const auto relative = b2Body_GetPosition(bodyId) - pivot;
		const auto newPosition = pivot + b2RotateVector(deltaRotation, relative);
		const auto newRotation = b2MulRot(deltaRotation, b2Body_GetRotation(bodyId));
		b2Body_SetTransform(bodyId, newPosition, newRotation);
		b2Body_SetLinearVelocity(bodyId, b2Vec2 {0.0f, 0.0f});
		b2Body_SetAngularVelocity(bodyId, 0.0f);
	}
}

void Box2DGripper::prepareStep(qreal secondsInterval, int power)
{
	if (!b2Body_IsValid(mRobotBody)) {
		return;
	}

	const auto angleDeg = commandedAngleDegreesForPower(power);

	// The base is welded to the robot, so it follows it by itself. Moving/rotating the gripper relative
	// to the robot is handled by gripperUpdated() -> repositionToLocalPose().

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
	} else {
		mServoOpen = desiredOpen;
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

void Box2DGripper::synchronizeJaws(float substepSeconds)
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

qreal Box2DGripper::renderUpperDegrees() const
{
	return mRenderUpperDeg;
}

qreal Box2DGripper::renderLowerDegrees() const
{
	return mRenderLowerDeg;
}

b2BodyId Box2DGripper::baseBody() const
{
	return mBaseId;
}

b2BodyId Box2DGripper::upperJawBody() const
{
	return mUpperJawId;
}

b2BodyId Box2DGripper::lowerJawBody() const
{
	return mLowerJawId;
}
