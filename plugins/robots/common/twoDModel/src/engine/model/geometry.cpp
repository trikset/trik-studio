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
/// @brief Implements the geometry helpers shared by the 2D model items.

#include "twoDModel/engine/model/geometry.h"

#include <QtCore/QLineF>
#include <QtGui/QTransform>

namespace twoDModel {
namespace geometry {

void appendCircularArc(QPainterPath &path, QPointF center, qreal radius, QPointF from, QPointF to, bool major)
{
	const QLineF fromLine(center, from);
	const auto sweep = fromLine.angleTo(QLineF(center, to)); // in [0, 360)
	// Negative sweep draws the arc in the opposite direction, so choosing its sign selects the
	// requested (minor or major) arc.
	path.arcTo(circleBoundingRect(center, radius), fromLine.angle(), (sweep > 180) != major ? sweep - 360 : sweep);
}

QPolygonF flattenedPolygon(const QPainterPath &path, qreal scale)
{
	const auto transform = QTransform::fromScale(scale, scale);
	auto polygon = path.toSubpathPolygons(transform).value(0);
	for (QPointF &point : polygon) {
		point /= scale;
	}
	if (!polygon.isEmpty() && polygon.first() != polygon.last()) {
		polygon << polygon.first();
	}
	return polygon;
}

}
}
