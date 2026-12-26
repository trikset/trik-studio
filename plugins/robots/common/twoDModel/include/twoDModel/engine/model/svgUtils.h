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
