/// @file
/// @brief Reads physical SVG dimensions for the 2D model.

#include "twoDModel/engine/model/svgUtils.h"

#include <cmath>

#include <QtCore/QHash>
#include <QtCore/QRegularExpression>
#include <QtCore/QXmlStreamReader>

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

QSizeF twoDModel::svgUtils::convertSvgSizeToScenePx(const QByteArray &svg)
{
	QXmlStreamReader reader(svg);
	if (!reader.readNextStartElement() || reader.name() != QStringLiteral("svg")) {
		return {};
	}

	const auto attributes = reader.attributes();
	return {readPhysicalLengthInScenePixels(attributes.value("width").toString()),
		readPhysicalLengthInScenePixels(attributes.value("height").toString())};
}
