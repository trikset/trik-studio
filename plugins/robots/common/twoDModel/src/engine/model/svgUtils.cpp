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

#include "twoDModel/engine/model/svgUtils.h"

#include <cmath>

#include <QtCore/QHash>
#include <QtCore/QRegularExpression>

#include "twoDModel/engine/model/metricSystem.h"

namespace {

qreal readPhysicalLengthInScenePixels(const QString &attribute)
{
	using twoDModel::model::SizeUnit;
	using Unit = SizeUnit::Unit;
	static const QHash<QString, Unit> unitsBySuffix = {{"mm", Unit::Millimeters}, {"cm", Unit::Centimeters},
		{"in", Unit::Inches}, {"pt", Unit::Points}, {"pc", Unit::Picas}, {"q", Unit::QuarterMillimeters}};

	static const QRegularExpression lengthPattern(
		R"(^\s*([+]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)\s*([a-zA-Z]+)\s*$)");
	const auto match = lengthPattern.match(attribute);
	if (!match.hasMatch()) {
		return 0;
	}

	auto ok = false;
	const qreal value = match.captured(1).toDouble(&ok);
	const auto unit = unitsBySuffix.constFind(match.captured(2).toLower());
	if (!ok || value <= 0 || unit == unitsBySuffix.constEnd()) {
		return 0;
	}

	const auto scenePixels = SizeUnit(unit.value()).toPx(value);
	return std::isfinite(scenePixels) ? scenePixels : 0;
}

}

QSizeF twoDModel::svgUtils::convertSvgSizeToScenePx(QXmlStreamReader &reader)
{
	if (!reader.readNextStartElement() || reader.name() != QStringLiteral("svg")) {
		return {};
	}

	const auto attributes = reader.attributes();
	return {readPhysicalLengthInScenePixels(attributes.value("width").toString()),
		readPhysicalLengthInScenePixels(attributes.value("height").toString())};
}
