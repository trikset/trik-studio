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
#include "twoDModel/engine/model/gripperGeometry.h"
#include "twoDModel/engine/model/servoAttachmentsConfiguration.h"

using namespace twoDModel::view;
using namespace twoDModel::geometry;
using namespace graphicsUtils;

namespace {

/// QPainterPath::toSubpathPolygons() flattens curves with a fixed tolerance of 0.5 path units.
/// Our paths are in scene pixels (1 mm ~ 0.29 px), so that is too coarse for physics. Flattening
/// in a space scaled up by this factor and scaling the result back makes the tolerance as much finer.
constexpr qreal polygonFlatteningScale = 10.0;

/// Places a jaw's local image at @a pivot, rotated by @a angle and mirrored across the horizontal axis.
QTransform jawTransform(QPointF pivot, qreal angle, bool mirrored)
{
	QTransform transform;
	transform.translate(pivot.x(), pivot.y());
	transform.rotate(angle);
	if (mirrored) {
		transform.scale(1.0, -1.0);
	}
	return transform;
}

}

GripperItem::GripperItem(graphicsUtils::AbstractCoordinateSystem *metricSystem,
	model::SensorsConfiguration &configuration, model::ServoAttachmentsConfiguration &attachmentsConfiguration,
	const kitBase::robotModel::PortInfo &port)
	: ServoAttachmentItem(metricSystem, configuration, attachmentsConfiguration, port,
		  QStringLiteral(":icons/gripper/gripperBase.svg"), QRect(0, 0, 1, 1))
	, mJawImage(QStringLiteral(":icons/gripper/gripperJaw.svg"), true)
{
	setCoordinateSystem(metricSystem);
	setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
	setAcceptHoverEvents(true);
	setZValue(1);

	mBasePath = model::gripperGeometry::basePath();
	mBaseCollidingPolygon = flattenedPolygon(mBasePath, polygonFlatteningScale);

	for (const QPolygonF &jawPolygon :
		model::gripperGeometry::jawPolygons(false, mJawBandSlices, model::gripperGeometry::jawDiscSides)) {
		mJawPath.addPolygon(jawPolygon);
	}
	mJawPath.setFillRule(Qt::WindingFill);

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
	return imageFrame(mImage)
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
	drawImage(painter, mJawImage, jawTransform(upperPivot(), -mRenderUpperAngle, false));
	drawImage(painter, mJawImage, jawTransform(lowerPivot(), mRenderLowerAngle, true));
	drawImage(painter, mImage, QTransform());

	painter->restore();
}

QPainterPath GripperItem::shape() const
{
	// Only the base is interactive (drag/rotate); the jaws are pure visuals.
	return mBasePath;
}

QPainterPath GripperItem::realShape() const
{
	auto path = mBasePath;
	path = path.united(jawTransform(upperPivot(), -mRenderUpperAngle, false).map(mJawPath));
	path = path.united(jawTransform(lowerPivot(), mRenderLowerAngle, true).map(mJawPath));
	path.setFillRule(Qt::WindingFill);
	return mapToScene(path);
}

QRectF GripperItem::rect() const
{
	// Centered on the rotation origin so the rotation handle behaves consistently with the pivot.
	return imageFrame(mImage);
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
	return model::gripperGeometry::upperJawPivot;
}

QPointF GripperItem::lowerPivot() const
{
	return model::gripperGeometry::lowerJawPivot;
}

twoDModel::model::GripperParameters GripperItem::gripperParameters() const
{
	twoDModel::model::GripperParameters parameters;
	parameters.maxAngleDeg = mMaxJawAngleDeg;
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
	const auto angle = model::jawOpeningAngleDegrees(mAttachmentsConfiguration.state(mPort), mMaxJawAngleDeg);
	mRenderUpperAngle = angle;
	mRenderLowerAngle = angle;
	update();
}

void GripperItem::drawImage(QPainter *painter, const model::Image &image, const QTransform &transform) const
{
	if (!image.isValid()) {
		return;
	}

	painter->save();
	painter->setWorldTransform(transform * painter->worldTransform());
	image.draw(*painter, imageFrame(image));
	painter->restore();
}
