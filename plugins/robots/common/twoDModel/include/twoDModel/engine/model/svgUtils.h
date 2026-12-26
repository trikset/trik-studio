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
/// @brief Reads physical SVG dimensions for the 2D model.

#pragma once

#include <QtCore/QSizeF>
#include <QtCore/QXmlStreamReader>

namespace twoDModel {
namespace svgUtils {

/// Advances a reader at the start of the SVG document to its root element and returns its dimensions
/// in scene pixels, or an empty size if either dimension is missing, invalid, or unsupported.
QSizeF convertSvgSizeToScenePx(QXmlStreamReader &reader);

}
}
