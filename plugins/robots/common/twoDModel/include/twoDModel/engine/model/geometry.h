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
/// @brief Geometry helpers shared by the 2D model items.

#pragma once

#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>

#include "twoDModel/engine/model/constants.h"

namespace twoDModel {
namespace geometry {

/// Converts a length authored in millimetres to 2D model pixels.
constexpr qreal millimetersToPixels(qreal value)
{
	return value * pixelsInMm;
}

/// Converts the authored millimetre coordinates to 2D model pixels.
constexpr QPointF millimetersToPixels(qreal x, qreal y)
{
	return {millimetersToPixels(x), millimetersToPixels(y)};
}

/// Mirrors @a point across the horizontal axis, i.e. flips its y coordinate.
constexpr QPointF mirroredAcrossHorizontalAxis(QPointF point)
{
	return {point.x(), -point.y()};
}

/// Returns the bounding rectangle of the circle with the given @a center and @a radius.
constexpr QRectF circleBoundingRect(QPointF center, qreal radius)
{
	return {center.x() - radius, center.y() - radius, 2 * radius, 2 * radius};
}

/// Appends the circular arc from @a from to @a to around the known @a center to @a path.
/// By default the minor (< 180 degrees) arc is used; @a major selects the other one.
void appendCircularArc(QPainterPath &path, QPointF center, qreal radius, QPointF from, QPointF to, bool major = false);

/// Approximates the first subpath of @a path with a closed polygon. The curves are flattened in a
/// space scaled up by @a scale and the result is scaled back, so the tolerance is @a scale times
/// finer than in path units.
QPolygonF flattenedPolygon(const QPainterPath &path, qreal scale);

}
}
