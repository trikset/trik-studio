/// @file
/// @brief Reads physical SVG dimensions for the 2D model.

#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QSizeF>

namespace twoDModel {
namespace svgUtils {

/// Returns the root SVG dimensions in scene pixels, or an empty size if either dimension
/// is missing, invalid, or unsupported.
QSizeF convertSvgSizeToScenePx(const QByteArray &svg);

}
}
