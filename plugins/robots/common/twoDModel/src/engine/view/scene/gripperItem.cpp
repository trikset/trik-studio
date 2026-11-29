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

#include "gripperItem.h"

#include <QtCore/QLineF>
#include <QtCore/QtGlobal>
#include <QtGui/QTransform>

#include "twoDModel/engine/model/constants.h"
#include "twoDModel/engine/model/gripperConfiguration.h"

using namespace twoDModel::view;
using namespace graphicsUtils;

namespace {

/// The gripper is authored in millimetres; this converts them to the 2D model pixels.
constexpr qreal pxPerMm = twoDModel::pixelsInCm / 10.0;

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
constexpr QPointF upperJawPivot(14.88 * pxPerMm, -14.53 * pxPerMm);
constexpr QPointF lowerJawPivot(14.88 * pxPerMm, 16.53 * pxPerMm);

/// Base geometry in the item's local pixels, origin at the base rotation center.
namespace base {

// Outer contour key points (pixels), clockwise from the top-left corner.
constexpr QPointF outerStart(-21.900 * pxPerMm, -17.500 * pxPerMm);
constexpr QPointF topLeftJoint(-12.575 * pxPerMm, -24.103 * pxPerMm);
constexpr QPointF topJoint(11.378 * pxPerMm, -24.359 * pxPerMm);
constexpr QPointF topRightJoint(23.560 * pxPerMm, -10.000 * pxPerMm);
constexpr QPointF bottomRightJoint(23.560 * pxPerMm, 10.000 * pxPerMm);
constexpr QPointF bottomJoint(11.378 * pxPerMm, 24.359 * pxPerMm);
constexpr QPointF bottomLeftJoint(-12.575 * pxPerMm, 24.103 * pxPerMm);
constexpr QPointF outerEnd(-21.900 * pxPerMm, 17.500 * pxPerMm);

// Outer contour radii (pixels).
constexpr qreal r7 = 7.0 * pxPerMm;
constexpr qreal r35 = 35.0 * pxPerMm;
constexpr qreal r10 = 10.0 * pxPerMm;
constexpr qreal r20 = 20.0 * pxPerMm;

// Mounting bolt heads (rivets, drawn silver): the left pair is 35 mm apart, the right pair 30 mm.
constexpr QPointF leftHoleTop(-14.900 * pxPerMm, -17.500 * pxPerMm);
constexpr QPointF leftHoleBottom(-14.900 * pxPerMm, 17.500 * pxPerMm);
constexpr QPointF rightHoleTop(14.900 * pxPerMm, -15.000 * pxPerMm);
constexpr QPointF rightHoleBottom(14.900 * pxPerMm, 15.000 * pxPerMm);

// Outer contour arc centers (pixels). The R7/R10 corners are concentric with the mounting holes;
// the R35 and R20 centers are the tangency points computed from the parametric sketch.
constexpr QPointF topLeftR7Center = leftHoleTop;
constexpr QPointF bottomLeftR7Center = leftHoleBottom;
constexpr QPointF topRightR10Center = rightHoleTop;
constexpr QPointF bottomRightR10Center = rightHoleBottom;
constexpr QPointF topR35Center(-0.949962 * pxPerMm, -57.116005 * pxPerMm);
constexpr QPointF bottomR35Center(-0.949962 * pxPerMm, 57.116005 * pxPerMm);
constexpr QPointF rightR20Center(40.880508 * pxPerMm, 0.0);

}

/// Jaw geometry in the jaw's local pixels, origin at the jaw rotation center (root circle center).
/// One shape is used for both jaws; the lower one is mirrored vertically.
namespace jaw {

constexpr qreal rRoot = 16.0 * pxPerMm;
constexpr qreal rOuter = 43.5 * pxPerMm;
constexpr qreal rInner = 34.5 * pxPerMm; // strip width is rOuter - rInner = 9 mm
constexpr qreal rTip = 4.5 * pxPerMm; // half of the strip width

constexpr QPointF rootCenter(0.0, 0.0);
constexpr QPointF clawCenter(41.250570 * pxPerMm, 29.131435 * pxPerMm);
constexpr QPointF tipCenter(75.524437 * pxPerMm, 10.522243 * pxPerMm);

// Outer arc meets the root circle here, inner arc is tangent to it here.
constexpr QPointF outerJoint(15.003659 * pxPerMm, -5.557896 * pxPerMm);
constexpr QPointF innerJoint(13.069487 * pxPerMm, 9.229761 * pxPerMm);
constexpr QPointF innerTip(71.569760 * pxPerMm, 12.669457 * pxPerMm);
constexpr QPointF outerTip(79.479114 * pxPerMm, 8.375029 * pxPerMm);

}

/// Bounding rectangle of the circle with the given \a center and \a radius.
QRectF circleRect(const QPointF &center, qreal radius)
{
	return {center.x() - radius, center.y() - radius, 2 * radius, 2 * radius};
}

/// Appends the circular arc from \a from to \a to around the known \a center to \a path.
/// By default the minor (< 180 degrees) arc is used; \a major selects the other one.
void appendArc(QPainterPath &path, const QPointF &center, qreal radius, const QPointF &from, const QPointF &to,
	bool major = false)
{
	const QLineF fromLine(center, from);
	const auto sweep = fromLine.angleTo(QLineF(center, to)); // in [0, 360)
	// Negative sweep draws the arc in the opposite direction, so choosing its sign selects the
	// requested (minor or major) arc.
	path.arcTo(circleRect(center, radius), fromLine.angle(), (sweep > 180) != major ? sweep - 360 : sweep);
}

/// Base outer contour (pixels, origin at the base rotation center).
QPainterPath buildBaseOuterPath()
{
	QPainterPath path;
	path.moveTo(base::outerStart);
	appendArc(path, base::topLeftR7Center, base::r7, base::outerStart, base::topLeftJoint);
	appendArc(path, base::topR35Center, base::r35, base::topLeftJoint, base::topJoint);
	appendArc(path, base::topRightR10Center, base::r10, base::topJoint, base::topRightJoint);
	appendArc(path, base::rightR20Center, base::r20, base::topRightJoint, base::bottomRightJoint);
	appendArc(path, base::bottomRightR10Center, base::r10, base::bottomRightJoint, base::bottomJoint);
	appendArc(path, base::bottomR35Center, base::r35, base::bottomJoint, base::bottomLeftJoint);
	appendArc(path, base::bottomLeftR7Center, base::r7, base::bottomLeftJoint, base::outerEnd);
	path.closeSubpath();
	return path;
}

/// Approximates the (first) outer subpath of \a path with a closed polygon, using Qt's flattening.
QPolygonF polygonFromPath(const QPainterPath &path)
{
	const auto scale = QTransform::fromScale(polygonFlatteningScale, polygonFlatteningScale);
	auto polygon = path.toSubpathPolygons(scale).value(0);
	for (QPointF &point : polygon) {
		point /= polygonFlatteningScale;
	}
	if (!polygon.isEmpty() && polygon.first() != polygon.last()) {
		polygon << polygon.first();
	}
	return polygon;
}

/// Jaw outline in the jaw's local pixels, origin at the jaw rotation center.
QPainterPath buildJawPath()
{
	QPainterPath path;
	path.moveTo(jaw::outerJoint);
	// Root circle: the visible part goes the long way around from the outer to the inner joint.
	appendArc(path, jaw::rootCenter, jaw::rRoot, jaw::outerJoint, jaw::innerJoint, true);
	appendArc(path, jaw::clawCenter, jaw::rInner, jaw::innerJoint, jaw::innerTip);

	// Tip: semicircle from the inner to the outer tip, bulging forward (continuing the strip).
	const QLineF clawAxis(jaw::clawCenter, jaw::tipCenter);
	const auto forward = jaw::tipCenter + jaw::rTip * QPointF(-clawAxis.dy(), clawAxis.dx()) / clawAxis.length();
	const QLineF tipFrom(jaw::tipCenter, jaw::innerTip);
	const auto tipSweep = tipFrom.angleTo(QLineF(jaw::tipCenter, forward)) <= 180 ? 180 : -180;
	path.arcTo(circleRect(jaw::tipCenter, jaw::rTip), tipFrom.angle(), tipSweep);

	appendArc(path, jaw::clawCenter, jaw::rOuter, jaw::outerTip, jaw::outerJoint);
	path.closeSubpath();
	return path;
}

}

GripperItem::GripperItem(graphicsUtils::AbstractCoordinateSystem *metricSystem,
	model::SensorsConfiguration &configuration, model::GripperConfiguration &gripperConfiguration,
	const kitBase::robotModel::PortInfo &port)
	: SensorItem(metricSystem, configuration, port, baseImagePath, QRect(0, 0, 1, 1))
	, mGripperConfiguration(gripperConfiguration)
	, mBaseImage(baseImagePath, true)
	, mJawImage(jawImagePath, true)
{
	mMass.setValue(0.1f);
	mFriction.setValue(0.5f);
	setCoordinateSystem(metricSystem);
	setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
	setAcceptHoverEvents(true);
	setTransformOriginPoint(0, 0);
	setZValue(1);
	setVisible(true);

	const auto baseOuter = buildBaseOuterPath();
	mBasePath = baseOuter;
	mBaseCollidingPolygon = polygonFromPath(baseOuter);

	mJawPath = buildJawPath();

	// Initial (design-time) opening from the stored servo state; the physics updates it at runtime.
	const auto initialClosedFraction = qBound(0.0, gripperConfiguration.state(port) / 100.0, 1.0);
	mRenderUpperAngle = (1.0 - initialClosedFraction) * maxJawAngle;
	mRenderLowerAngle = mRenderUpperAngle;

	setPos(gripperConfiguration.position(port));
	setRotation(gripperConfiguration.direction(port));
}

QVariant GripperItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
	if (change == ItemPositionHasChanged) {
		mGripperConfiguration.setPosition(mPort, value.toPointF());
	} else if (change == ItemRotationHasChanged) {
		mGripperConfiguration.setDirection(mPort, value.toReal());
	}

	// Deliberately bypass SensorItem::itemChange: the gripper is stored in GripperConfiguration, not
	// in SensorsConfiguration, so the sensor position/direction bookkeeping must not run here.
	// NOLINTNEXTLINE(bugprone-parent-virtual-call)
	return graphicsUtils::RotateItem::itemChange(change, value);
}

kitBase::robotModel::PortInfo GripperItem::port() const
{
	return mPort;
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

QPolygonF GripperItem::baseCollidingPolygon() const
{
	return mBaseCollidingPolygon;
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
	return {viewBox.x() * pxPerMm, viewBox.y() * pxPerMm, viewBox.width() * pxPerMm, viewBox.height() * pxPerMm};
}

QPointF GripperItem::upperPivot() const
{
	return upperJawPivot;
}

QPointF GripperItem::lowerPivot() const
{
	return lowerJawPivot;
}

qreal GripperItem::maxJawAngleDegrees() const
{
	return maxJawAngle;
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
	parameters.maxAngleDeg = maxJawAngleDegrees();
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

void GripperItem::drawBase(QPainter *painter) const
{
	if (!mBaseImage.isValid()) {
		return;
	}

	painter->save();
	mBaseImage.draw(*painter, imageFrame(mBaseImage));
	painter->restore();
}

void GripperItem::drawJaw(QPainter *painter, const QPointF &pivot, qreal angle, bool mirrored) const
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
