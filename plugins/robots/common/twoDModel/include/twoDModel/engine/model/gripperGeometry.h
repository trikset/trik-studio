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
/// @brief Single source of the gripper shape: the base outline and the jaw as convex Qt polygons.

#pragma once

#include <QtCore/QPointF>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>

#include <algorithm>
#include <cmath>
#include <vector>

#include <qrutils/mathUtils/math.h>

#include "twoDModel/engine/model/geometry.h"

namespace twoDModel {
namespace model {
namespace gripperGeometry {

/// Jaw rotation centres in the base coordinate system (pixels).
constexpr QPointF upperJawPivot = geometry::millimetersToPixels(14.88, -14.53);
constexpr QPointF lowerJawPivot = geometry::millimetersToPixels(14.88, 16.53);

/// Number of vertices used to approximate a circular jaw disc. Box2D polygons allow at most 8 vertices.
constexpr int jawDiscSides = 8;

/// Base geometry in the item's local pixels, origin at the base rotation center.
namespace base {

// Outer contour key points (pixels), clockwise from the top-left corner. The bottom half is the
// vertical mirror of the top one.
constexpr QPointF outerStart = geometry::millimetersToPixels(-21.900, -17.500);
constexpr QPointF topLeftJoint = geometry::millimetersToPixels(-12.575, -24.103);
constexpr QPointF topJoint = geometry::millimetersToPixels(11.378, -24.359);
constexpr QPointF topRightJoint = geometry::millimetersToPixels(23.560, -10.000);
constexpr QPointF bottomRightJoint = geometry::mirroredAcrossHorizontalAxis(topRightJoint);
constexpr QPointF bottomJoint = geometry::mirroredAcrossHorizontalAxis(topJoint);
constexpr QPointF bottomLeftJoint = geometry::mirroredAcrossHorizontalAxis(topLeftJoint);
constexpr QPointF outerEnd = geometry::mirroredAcrossHorizontalAxis(outerStart);

// Outer contour radii (pixels).
constexpr qreal r7 = geometry::millimetersToPixels(7.0);
constexpr qreal r35 = geometry::millimetersToPixels(35.0);
constexpr qreal r10 = geometry::millimetersToPixels(10.0);
constexpr qreal r20 = geometry::millimetersToPixels(20.0);

// Mounting bolt heads (rivets): the left pair is 35 mm apart, the right pair 30 mm.
constexpr QPointF leftHoleTop = geometry::millimetersToPixels(-14.900, -17.500);
constexpr QPointF rightHoleTop = geometry::millimetersToPixels(14.900, -15.000);

// R35 and R20 arc centers are the tangency points computed from the parametric sketch.
constexpr QPointF topR35Center = geometry::millimetersToPixels(-0.949962, -57.116005);
constexpr QPointF rightR20Center = geometry::millimetersToPixels(40.880508, 0.0);

}

/// Jaw geometry in the jaw's local pixels, origin at the jaw rotation center (root circle center).
/// One shape is used for both jaws; the lower one is mirrored vertically.
namespace jaw {

constexpr qreal rRoot = geometry::millimetersToPixels(16.0);
constexpr qreal rOuter = geometry::millimetersToPixels(43.5);
constexpr qreal rInner = geometry::millimetersToPixels(34.5); // strip width is rOuter - rInner = 9 mm
constexpr qreal rTip = geometry::millimetersToPixels(4.5); // half of the strip width

constexpr QPointF rootCenter = geometry::millimetersToPixels(0.0, 0.0);
constexpr QPointF clawCenter = geometry::millimetersToPixels(41.250570, 29.131435);
constexpr QPointF tipCenter = geometry::millimetersToPixels(75.524437, 10.522243);

// Inner arc starts/ends here; the band polyline spans between these points around the claw center.
constexpr QPointF innerJoint = geometry::millimetersToPixels(13.069487, 9.229761);
constexpr QPointF innerTip = geometry::millimetersToPixels(71.569760, 12.669457);

/// Radius of the small filler discs that close the cusps where the band meets the root/tip circles.
constexpr qreal jointFillMm = 1.0;

}

namespace detail {

/// Point at @a angle on the circle of @a radius around @a center (polar coordinates to Cartesian).
inline QPointF polarPoint(QPointF center, qreal radius, qreal angle)
{
	return center + radius * QPointF(std::cos(angle), std::sin(angle));
}

inline QPointF maybeMirrored(QPointF point, bool mirrored)
{
	return mirrored ? geometry::mirroredAcrossHorizontalAxis(point) : point;
}

/// Regular polygon with @a sides vertices, optionally mirrored across the horizontal axis.
inline QPolygonF regularPolygon(QPointF center, qreal radius, int sides, bool mirrored)
{
	QPolygonF polygon;
	for (int i = 0; i < sides; ++i) {
		const auto angle = 2 * mathUtils::pi * i / sides;
		polygon << maybeMirrored(polarPoint(center, radius, angle), mirrored);
	}
	return polygon;
}

}

/// Base outer contour (pixels, origin at the base rotation center). Used as the item's selectable shape.
inline QPainterPath basePath()
{
	QPainterPath path;
	path.moveTo(base::outerStart);
	geometry::appendCircularArc(path, base::leftHoleTop, base::r7, base::outerStart, base::topLeftJoint);
	geometry::appendCircularArc(path, base::topR35Center, base::r35, base::topLeftJoint, base::topJoint);
	geometry::appendCircularArc(path, base::rightHoleTop, base::r10, base::topJoint, base::topRightJoint);
	geometry::appendCircularArc(path, base::rightR20Center, base::r20, base::topRightJoint, base::bottomRightJoint);
	geometry::appendCircularArc(path, geometry::mirroredAcrossHorizontalAxis(base::rightHoleTop), base::r10,
		base::bottomRightJoint, base::bottomJoint);
	geometry::appendCircularArc(path, geometry::mirroredAcrossHorizontalAxis(base::topR35Center), base::r35,
		base::bottomJoint, base::bottomLeftJoint);
	geometry::appendCircularArc(path, geometry::mirroredAcrossHorizontalAxis(base::leftHoleTop), base::r7,
		base::bottomLeftJoint, base::outerEnd);
	path.closeSubpath();
	return path;
}

/// Jaw shape as a set of convex polygons in the jaw's local pixels: the root disc, the tip disc, the
/// cusp fillers and @a bandSlices quads along the claw band. Discs are approximated with @a sides-gons.
/// Each polygon is convex, so a Box2D adapter can turn every one into a polygon fixture directly (with
/// @a sides kept within Box2D's vertex limit); a scene can union them into a QPainterPath for hit-testing.
inline std::vector<QPolygonF> jawPolygons(bool mirrored, int bandSlices, int sides)
{
	std::vector<QPolygonF> polygons;
	polygons.push_back(detail::regularPolygon(jaw::rootCenter, jaw::rRoot, sides, mirrored));
	polygons.push_back(detail::regularPolygon(jaw::tipCenter, jaw::rTip, sides, mirrored));
	polygons.push_back(detail::regularPolygon(jaw::innerJoint, geometry::millimetersToPixels(jaw::jointFillMm),
		sides, mirrored));
	polygons.push_back(detail::regularPolygon(jaw::innerTip, geometry::millimetersToPixels(jaw::jointFillMm), sides,
		mirrored));

	const auto startAngle =
		std::atan2(jaw::innerJoint.y() - jaw::clawCenter.y(), jaw::innerJoint.x() - jaw::clawCenter.x());
	const auto endAngle =
		std::atan2(jaw::innerTip.y() - jaw::clawCenter.y(), jaw::innerTip.x() - jaw::clawCenter.x());
	qreal delta = endAngle - startAngle;
	while (delta <= -mathUtils::pi) {
		delta += 2 * mathUtils::pi;
	}
	while (delta > mathUtils::pi) {
		delta -= 2 * mathUtils::pi;
	}

	const int count = std::max(1, bandSlices);
	for (int i = 0; i < count; ++i) {
		const auto angle0 = startAngle + delta * i / count;
		const auto angle1 = startAngle + delta * (i + 1) / count;
		const auto inner0 = detail::polarPoint(jaw::clawCenter, jaw::rInner, angle0);
		const auto outer0 = detail::polarPoint(jaw::clawCenter, jaw::rOuter, angle0);
		const auto outer1 = detail::polarPoint(jaw::clawCenter, jaw::rOuter, angle1);
		const auto inner1 = detail::polarPoint(jaw::clawCenter, jaw::rInner, angle1);

		QPolygonF quad;
		quad << detail::maybeMirrored(inner0, mirrored) << detail::maybeMirrored(outer0, mirrored)
		     << detail::maybeMirrored(outer1, mirrored) << detail::maybeMirrored(inner1, mirrored);
		polygons.push_back(quad);
	}

	return polygons;
}

}
}
}
