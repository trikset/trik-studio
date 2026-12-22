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

#include <vector>

#include <QtCore/QPointF>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>

#include "twoDModel/engine/model/geometry.h"

namespace twoDModel {
namespace model {
namespace gripperGeometry {

/// Jaw rotation centres in the base coordinate system (pixels).
constexpr QPointF upperJawPivot = geometry::millimetersToPixels(14.88, -14.53);
constexpr QPointF lowerJawPivot = geometry::millimetersToPixels(14.88, 16.53);

/// Number of vertices used to approximate a circular jaw disc. Box2D polygons allow at most 8 vertices.
constexpr int jawDiscSides = 8;

/// Index of the tip disc polygon in the vector returned by jawPolygons().
constexpr int jawTipDiscIndex = 1;

/// Base outer contour (pixels, origin at the base rotation center). Used as the item's selectable shape.
QPainterPath basePath();

/// Jaw shape as a set of convex polygons in the jaw's local pixels: the root disc, the tip disc and
/// @a bandSlices quads along the claw band. Discs are approximated with @a sides-gons whose vertices at
/// the band tangency points meet the band polygons exactly, so no filler discs are needed. Each polygon
/// is convex, so a Box2D adapter can turn every one into a polygon fixture directly (with @a sides kept
/// within Box2D's vertex limit); a scene can union them into a QPainterPath for hit-testing.
std::vector<QPolygonF> jawPolygons(bool mirrored, int bandSlices, int sides);

}
}
}
