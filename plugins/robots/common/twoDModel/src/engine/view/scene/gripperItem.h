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
/// @brief Declares the 2D model gripper scene item.

#pragma once

#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>

#include <qrutils/graphicsUtils/abstractCoordinateSystem.h>

#include "src/engine/items/solidItem.h"
#include "twoDModel/engine/model/image.h"
#include "twoDModel/engine/model/gripperParameters.h"
#include "servoAttachmentItem.h"

namespace twoDModel {
namespace view {

/// A gripper attached to a robot in the 2D model. It is a 2D-only attachment over an ordinary servo port;
/// its pose lives in ServoAttachmentsConfiguration and its jaws are driven by the motor power on that port.
class GripperItem : public ServoAttachmentItem
{
	Q_OBJECT

public:
	GripperItem(graphicsUtils::AbstractCoordinateSystem *metricSystem, model::SensorsConfiguration &configuration,
		model::ServoAttachmentsConfiguration &attachmentsConfiguration,
		const kitBase::robotModel::PortInfo &port);

	QRectF boundingRect() const override;
	/// Hit-testing area for dragging/rotating: the base detail only (jaws are pure visuals).
	QPainterPath shape() const override;

	/// Footprint used for scene conflict checks: the base plate united with both jaws at their current
	/// rendered angles (item-local coordinates). Unlike shape() it includes the jaws, so objects
	/// cannot be placed or moved into the jaws' solid material.
	QPainterPath conflictShape() const override;
	/// RotateItem places the rotation handle relative to this rect; keep it centered on the rotation origin.
	QRectF rect() const override;
	void drawItem(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
	void drawExtractionForItem(QPainter *painter) override;
	void setPenBrushForExtraction(QPainter *painter, const QStyleOptionGraphicsItem *option) override;

	/// Base outer contour as a polygon in the item's local coordinates, in pixels. The physics engine
	/// uses this as the base colliding shape.
	QPolygonF collidingPolygon() const override;
	BodyType bodyType() const override;

	/// Jaw rotation centers in the item's local coordinates (pixels).
	QPointF upperPivot() const;
	QPointF lowerPivot() const;

	/// Raw geometry of a single jaw in its local coordinates (pixels, origin = jaw rotation center).
	/// Provided so the physics layer can build an exact convex decomposition without parsing the outline.
	model::JawGeometry jawGeometry() const;

	/// Collects all physical and behavioural parameters of this gripper for the physics layer.
	model::GripperParameters gripperParameters() const;

	/// Physics-driven override: actual jaw angles (degrees) read back from the simulation.
	/// When set, the item renders these instead of the commanded state.
	void setRenderAngles(qreal upperDegrees, qreal lowerDegrees);

	/// Snaps the jaws to the design-time servo state.
	void resetToDesignState() override;

private:
	/// Rectangle (pixels) the given SVG image must be drawn into, so that one viewBox unit maps to
	/// pxPerMm pixels and the image's (0,0) lands on the item's (0,0).
	QRectF imageFrame(const model::Image &image) const;

	void drawBase(QPainter *painter) const;
	void drawJaw(QPainter *painter, QPointF pivot, qreal angle, bool mirrored) const;

	const model::Image mBaseImage;
	const model::Image mJawImage;
	QPainterPath mBasePath;
	QPolygonF mBaseCollidingPolygon;
	QPainterPath mJawPath;

	/// Physical and behavioural parameters of the gripper, owned by the item (like mass/friction of
	/// other solid items) and handed to the physics layer.
	ItemProperty<qreal> mJawFriction {"jawFriction", 4.0};
	ItemProperty<qreal> mBaseDensity {"baseDensity", 1.0};
	ItemProperty<qreal> mJawDensity {"jawDensity", 0.3};
	ItemProperty<int> mJawBandSlices {"jawBandSlices", 8};
	ItemProperty<qreal> mJawMaxTorque {"jawMaxTorque", 20.0};
	ItemProperty<qreal> mJawMaxMotorSpeed {"jawMaxMotorSpeed", 4.0};
	ItemProperty<qreal> mJawMotorGain {"jawMotorGain", 8.0};
	ItemProperty<qreal> mMountLinearHertz {"mountLinearHertz", 0.0};
	ItemProperty<qreal> mMountAngularHertz {"mountAngularHertz", 0.0};
	ItemProperty<qreal> mMountLinearDamping {"mountLinearDamping", 0.0};
	ItemProperty<qreal> mMountAngularDamping {"mountAngularDamping", 0.0};
	ItemProperty<qreal> mLimitMarginDeg {"limitMarginDeg", 1.0};

	/// Jaw angles (degrees) rendered by the item. This is the single source of truth for drawing:
	/// it is initialised from the stored servo state and then updated by the physics every step.
	qreal mRenderUpperAngle = 0;
	qreal mRenderLowerAngle = 0;
};

}
}
