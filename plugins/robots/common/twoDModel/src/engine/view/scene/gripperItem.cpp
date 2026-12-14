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
/// @brief Implements the 2D model gripper scene item.

#include "gripperItem.h"

#include <QtCore/QLineF>
#include <QtCore/QtGlobal>
#include <QtGui/QTransform>

#include "twoDModel/engine/model/geometry.h"
#include "twoDModel/engine/model/servoAttachmentsConfiguration.h"

using namespace twoDModel::view;
using namespace twoDModel::geometry;
using namespace graphicsUtils;

namespace {

/// QPainterPath::toSubpathPolygons() flattens curves with a fixed tolerance of 0.5 path units.
/// Our paths are in scene pixels (1 mm ~ 0.29 px), so that is too coarse for physics. Flattening
/// in a space scaled up by this factor and scaling the result back makes the tolerance as much finer.
constexpr qreal polygonFlatteningScale = 10.0;

/// Maximal jaw rotation from the closed position, in degrees.
constexpr qreal maxJawAngle = 90.0;

/// Part images. Their local origin is the corresponding rotation centre.
const QString baseImagePath = QStringLiteral(":icons/gripper/gripperBase.svg");
const QString jawImagePath = QStringLiteral(":icons/gripper/gripperJaw.svg");

/// Jaw rotation centres in the base coordinate system (pixels).
constexpr QPointF upperJawPivot = millimetersToPixels(14.88, -14.53);
constexpr QPointF lowerJawPivot = millimetersToPixels(14.88, 16.53);

/// Base geometry in the item's local pixels, origin at the base rotation center.
namespace base {

// Outer contour key points (pixels), clockwise from the top-left corner. The bottom half is the
// vertical mirror of the top one.
constexpr QPointF outerStart = millimetersToPixels(-21.900, -17.500);
constexpr QPointF topLeftJoint = millimetersToPixels(-12.575, -24.103);
constexpr QPointF topJoint = millimetersToPixels(11.378, -24.359);
constexpr QPointF topRightJoint = millimetersToPixels(23.560, -10.000);
constexpr QPointF bottomRightJoint = mirroredAcrossHorizontalAxis(topRightJoint);
constexpr QPointF bottomJoint = mirroredAcrossHorizontalAxis(topJoint);
constexpr QPointF bottomLeftJoint = mirroredAcrossHorizontalAxis(topLeftJoint);
constexpr QPointF outerEnd = mirroredAcrossHorizontalAxis(outerStart);

// Outer contour radii (pixels).
constexpr qreal r7 = millimetersToPixels(7.0);
constexpr qreal r35 = millimetersToPixels(35.0);
constexpr qreal r10 = millimetersToPixels(10.0);
constexpr qreal r20 = millimetersToPixels(20.0);

// Mounting bolt heads (rivets, drawn silver): the left pair is 35 mm apart, the right pair 30 mm.
// The R7/R10 contour corners are concentric with them.
constexpr QPointF leftHoleTop = millimetersToPixels(-14.900, -17.500);
constexpr QPointF rightHoleTop = millimetersToPixels(14.900, -15.000);

// R35 and R20 arc centers are the tangency points computed from the parametric sketch.
constexpr QPointF topR35Center = millimetersToPixels(-0.949962, -57.116005);
constexpr QPointF rightR20Center = millimetersToPixels(40.880508, 0.0);

}

/// Jaw geometry in the jaw's local pixels, origin at the jaw rotation center (root circle center).
/// One shape is used for both jaws; the lower one is mirrored vertically.
namespace jaw {

constexpr qreal rRoot = millimetersToPixels(16.0);
constexpr qreal rOuter = millimetersToPixels(43.5);
constexpr qreal rInner = millimetersToPixels(34.5); // strip width is rOuter - rInner = 9 mm
constexpr qreal rTip = millimetersToPixels(4.5); // half of the strip width

constexpr QPointF rootCenter = millimetersToPixels(0.0, 0.0);
constexpr QPointF clawCenter = millimetersToPixels(41.250570, 29.131435);
constexpr QPointF tipCenter = millimetersToPixels(75.524437, 10.522243);

// Outer arc meets the root circle here, inner arc is tangent to it here.
constexpr QPointF outerJoint = millimetersToPixels(15.003659, -5.557896);
constexpr QPointF innerJoint = millimetersToPixels(13.069487, 9.229761);
constexpr QPointF innerTip = millimetersToPixels(71.569760, 12.669457);
constexpr QPointF outerTip = millimetersToPixels(79.479114, 8.375029);

}

/// Base outer contour (pixels, origin at the base rotation center).
QPainterPath buildBaseOuterPath()
{
	QPainterPath path;
	path.moveTo(base::outerStart);
	appendCircularArc(path, base::leftHoleTop, base::r7, base::outerStart, base::topLeftJoint);
	appendCircularArc(path, base::topR35Center, base::r35, base::topLeftJoint, base::topJoint);
	appendCircularArc(path, base::rightHoleTop, base::r10, base::topJoint, base::topRightJoint);
	appendCircularArc(path, base::rightR20Center, base::r20, base::topRightJoint, base::bottomRightJoint);
	appendCircularArc(path, mirroredAcrossHorizontalAxis(base::rightHoleTop), base::r10,
		base::bottomRightJoint, base::bottomJoint);
	appendCircularArc(path, mirroredAcrossHorizontalAxis(base::topR35Center), base::r35,
		base::bottomJoint, base::bottomLeftJoint);
	appendCircularArc(path, mirroredAcrossHorizontalAxis(base::leftHoleTop), base::r7,
		base::bottomLeftJoint, base::outerEnd);
	path.closeSubpath();
	return path;
}

/// Jaw outline in the jaw's local pixels, origin at the jaw rotation center.
QPainterPath buildJawPath()
{
	QPainterPath path;
	path.moveTo(jaw::outerJoint);
	// Root circle: the visible part goes the long way around from the outer to the inner joint.
	appendCircularArc(path, jaw::rootCenter, jaw::rRoot, jaw::outerJoint, jaw::innerJoint, true);
	appendCircularArc(path, jaw::clawCenter, jaw::rInner, jaw::innerJoint, jaw::innerTip);

	// Tip: semicircle from the inner to the outer tip, bulging forward (continuing the strip).
	const QLineF clawAxis(jaw::clawCenter, jaw::tipCenter);
	const auto forward = jaw::tipCenter + jaw::rTip * QPointF(-clawAxis.dy(), clawAxis.dx()) / clawAxis.length();
	const QLineF tipFrom(jaw::tipCenter, jaw::innerTip);
	const auto tipSweep = tipFrom.angleTo(QLineF(jaw::tipCenter, forward)) <= 180 ? 180 : -180;
	path.arcTo(circleBoundingRect(jaw::tipCenter, jaw::rTip), tipFrom.angle(), tipSweep);

	appendCircularArc(path, jaw::clawCenter, jaw::rOuter, jaw::outerTip, jaw::outerJoint);
	path.closeSubpath();
	return path;
}

}

GripperItem::GripperItem(graphicsUtils::AbstractCoordinateSystem *metricSystem,
	model::SensorsConfiguration &configuration, model::ServoAttachmentsConfiguration &attachmentsConfiguration,
	const kitBase::robotModel::PortInfo &port)
	: ServoAttachmentItem(metricSystem, configuration, attachmentsConfiguration, port, baseImagePath,
		  QRect(0, 0, 1, 1))
	, mBaseImage(baseImagePath, true)
	, mJawImage(jawImagePath, true)
{
	setCoordinateSystem(metricSystem);
	setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
	setAcceptHoverEvents(true);
	setZValue(1);

	const auto baseOuter = buildBaseOuterPath();
	mBasePath = baseOuter;
	mBaseCollidingPolygon = flattenedPolygon(baseOuter, polygonFlatteningScale);

	mJawPath = buildJawPath();

	// Initial (design-time) opening from the stored servo state; the physics updates it at runtime.
	resetToDesignState();
}

QRectF GripperItem::boundingRect() const
{
	// Qt requires this rect to enclose everything the item paints. The base is static; each jaw rotates
	// around its pivot without changing its distance from it, so any jaw position fits into a square
	// of half-side equal to the farthest jaw point from the rotation center.
	const auto jawBounds = mJawPath.boundingRect();
	qreal jawReach = 0;
	for (const QPointF &corner :
		{jawBounds.topLeft(), jawBounds.topRight(), jawBounds.bottomLeft(), jawBounds.bottomRight()}) {
		jawReach = qMax(jawReach, QLineF(QPointF(0, 0), corner).length());
	}

	const QRectF sweptJaw(-jawReach, -jawReach, 2 * jawReach, 2 * jawReach);
	return imageFrame(mBaseImage)
	        .united(sweptJaw.translated(upperPivot()))
	        .united(sweptJaw.translated(lowerPivot()))
	        .adjusted(-1, -1, 1, 1);
}

void GripperItem::drawItem(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
	Q_UNUSED(option)
	Q_UNUSED(widget)

	painter->save();
	painter->setRenderHint(QPainter::Antialiasing);
	painter->setRenderHint(QPainter::SmoothPixmapTransform);

	// The jaws are drawn first, so they are overlapped by the base drawn on top of them. The angles
	// come from a single place: they are set from the stored state and updated by the physics.
	drawJaw(painter, upperPivot(), -mRenderUpperAngle, false);
	drawJaw(painter, lowerPivot(), mRenderLowerAngle, true);
	drawBase(painter);

	painter->restore();
}

QPainterPath GripperItem::shape() const
{
	// Only the base is interactive (drag/rotate); the jaws are pure visuals.
	return mBasePath;
}

QPainterPath GripperItem::conflictShape() const
{
	auto path = mBasePath;

	QTransform upperTransform;
	upperTransform.translate(upperPivot().x(), upperPivot().y());
	upperTransform.rotate(-mRenderUpperAngle);
	path = path.united(upperTransform.map(mJawPath));

	QTransform lowerTransform;
	lowerTransform.translate(lowerPivot().x(), lowerPivot().y());
	lowerTransform.rotate(mRenderLowerAngle);
	lowerTransform.scale(1.0, -1.0);
	path = path.united(lowerTransform.map(mJawPath));

	path.setFillRule(Qt::WindingFill);
	return path;
}

QRectF GripperItem::rect() const
{
	// Centered on the rotation origin so the rotation handle behaves consistently with the pivot.
	return imageFrame(mBaseImage);
}

void GripperItem::drawExtractionForItem(QPainter *painter)
{
	painter->drawPath(shape());
}

void GripperItem::setPenBrushForExtraction(QPainter *painter, const QStyleOptionGraphicsItem *option)
{
	Q_UNUSED(option)
	painter->setPen(getStrokePen());
	if (isSelected()) {
		QColor highlight = getStrokePen().color();
		highlight.setAlphaF(0.5);
		painter->setBrush(highlight);
	}
}

QPolygonF GripperItem::collidingPolygon() const
{
	return mBaseCollidingPolygon;
}

twoDModel::items::SolidItem::BodyType GripperItem::bodyType() const
{
	return BodyType::DYNAMIC;
}

QRectF GripperItem::imageFrame(const model::Image &image) const
{
	const auto viewBox = image.viewBox();
	return {millimetersToPixels(viewBox.x()), millimetersToPixels(viewBox.y()),
		millimetersToPixels(viewBox.width()), millimetersToPixels(viewBox.height())};
}

QPointF GripperItem::upperPivot() const
{
	return upperJawPivot;
}

QPointF GripperItem::lowerPivot() const
{
	return lowerJawPivot;
}

twoDModel::model::JawGeometry GripperItem::jawGeometry() const
{
	twoDModel::model::JawGeometry geometry;
	geometry.rootCenter = jaw::rootCenter;
	geometry.rootRadius = jaw::rRoot;
	geometry.clawCenter = jaw::clawCenter;
	geometry.innerRadius = jaw::rInner;
	geometry.outerRadius = jaw::rOuter;
	geometry.tipCenter = jaw::tipCenter;
	geometry.tipRadius = jaw::rTip;
	geometry.bandStart = jaw::innerJoint;
	geometry.bandEnd = jaw::innerTip;
	return geometry;
}

twoDModel::model::GripperParameters GripperItem::gripperParameters() const
{
	twoDModel::model::GripperParameters parameters;
	parameters.jaw = jawGeometry();
	parameters.upperPivot = upperPivot();
	parameters.lowerPivot = lowerPivot();
	parameters.maxAngleDeg = maxJawAngle;
	parameters.friction = mJawFriction;
	parameters.baseDensity = mBaseDensity;
	parameters.jawDensity = mJawDensity;
	parameters.bandSlices = mJawBandSlices;
	parameters.maxJawTorque = mJawMaxTorque;
	parameters.maxJawMotorSpeed = mJawMaxMotorSpeed;
	parameters.jawMotorGain = mJawMotorGain;
	parameters.mountLinearHertz = mMountLinearHertz;
	parameters.mountAngularHertz = mMountAngularHertz;
	parameters.mountLinearDamping = mMountLinearDamping;
	parameters.mountAngularDamping = mMountAngularDamping;
	parameters.limitMarginDeg = mLimitMarginDeg;
	return parameters;
}

void GripperItem::setRenderAngles(qreal upperDegrees, qreal lowerDegrees)
{
	const bool changed =
		qAbs(mRenderUpperAngle - upperDegrees) > 0.01 || qAbs(mRenderLowerAngle - lowerDegrees) > 0.01;
	mRenderUpperAngle = upperDegrees;
	mRenderLowerAngle = lowerDegrees;
	if (changed) {
		update();
	}
}

void GripperItem::resetToDesignState()
{
	const auto initialClosedFraction = qBound(0.0, mAttachmentsConfiguration.state(mPort) / 100.0, 1.0);
	mRenderUpperAngle = (1.0 - initialClosedFraction) * maxJawAngle;
	mRenderLowerAngle = mRenderUpperAngle;
	update();
}

void GripperItem::drawBase(QPainter *painter) const
{
	if (!mBaseImage.isValid()) {
		return;
	}

	painter->save();
	mBaseImage.draw(*painter, imageFrame(mBaseImage));
	painter->restore();
}

void GripperItem::drawJaw(QPainter *painter, QPointF pivot, qreal angle, bool mirrored) const
{
	if (!mJawImage.isValid()) {
		return;
	}

	painter->save();
	painter->translate(pivot);
	painter->rotate(angle);
	if (mirrored) {
		painter->scale(1.0, -1.0);
	}
	mJawImage.draw(*painter, imageFrame(mJawImage));
	painter->restore();
}
