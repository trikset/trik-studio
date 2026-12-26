/* Copyright 2025 CyberTech Labs Ltd.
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

#include <QtXml/QDomElement>
#include "twoDModel/engine/model/metricSystem.h"

using namespace twoDModel::model;

namespace {
/// Translation of a string representation into a unit
SizeUnit::Unit stringToUnit(const QString &unit)
{
	if (unit.isEmpty()) {
		return SizeUnit::Unit::Pixels;
	}
	if (unit == "cm") {
		return SizeUnit::Unit::Centimeters;
	}
	if (unit == "mm") {
		return SizeUnit::Unit::Millimeters;
	}
	if (unit == "m") {
		return SizeUnit::Unit::Meters;
	}
	return SizeUnit::Unit::Pixels;
}

/// Translation of a unit into a string representation
QString unitToString(SizeUnit::Unit unit)
{
	if (unit == SizeUnit::Unit::Centimeters) {
		return "cm";
	}
	if (unit == SizeUnit::Unit::Millimeters) {
		return "mm";
	}
	if (unit == SizeUnit::Unit::Meters) {
		return "m";
	}
	return {};
}
}

SizeUnit::Unit SizeUnit::unit() const
{
	return mSizeUnit;
}

qreal SizeUnit::pixelsInCm() const
{
	return mPixelsInCm;
}

SizeUnit::SizeUnit(twoDModel::model::SizeUnit::Unit unit)
	: mSizeUnit(unit)
{
}

void SizeUnit::serialize(QDomElement &parent) const
{
	if (mSizeUnit != Unit::Pixels) {
		parent.setAttribute("sizeUnit", unitToString(mSizeUnit));
	}
}

void SizeUnit::deserialize(const QDomElement &parent)
{
	if (!parent.isNull()) {
		setSizeUnit(stringToUnit(parent.attribute("sizeUnit", "")));
	} else {
		setSizeUnit(defaultUnit());
	}
}

void SizeUnit::setSizeUnit(twoDModel::model::SizeUnit::Unit unit)
{
	mSizeUnit = unit;
}

qreal SizeUnit::countFactor() const
{
	constexpr qreal cmPerInch = 2.54;
	switch (mSizeUnit) {
	case Unit::Pixels:
		return 1.0;
	case Unit::Centimeters:
		return mPixelsInCm;
	case Unit::Meters:
		return mPixelsInCm * 100.0;
	case Unit::Millimeters:
		return mPixelsInCm / 10.0;
	case Unit::Inches:
		return mPixelsInCm * cmPerInch;
	case Unit::Points:
		return mPixelsInCm * cmPerInch / 72.0;
	case Unit::Picas:
		return mPixelsInCm * cmPerInch / 6.0;
	case Unit::QuarterMillimeters:
		return mPixelsInCm / 40.0;
	}
	return 1.0;
}

qreal SizeUnit::toPx(const qreal size) const
{
	return size * countFactor();
}

QString SizeUnit::toStr() const
{
	if (mSizeUnit == SizeUnit::Unit::Centimeters) {
		return QObject::tr("cm");
	}
	if (mSizeUnit == SizeUnit::Unit::Millimeters) {
		return QObject::tr("mm");
	}
	if (mSizeUnit == SizeUnit::Unit::Meters) {
		return QObject::tr("m");
	}
	return QObject::tr("px");
}

std::map<QString, SizeUnit::Unit> SizeUnit::currentValues()
{
	return {{QObject::tr("Pixels"), Unit::Pixels}, {QObject::tr("Centimeters"), Unit::Centimeters},
		{QObject::tr("Meters"), Unit::Meters}, {QObject::tr("Millimeters"), Unit::Millimeters}};
}

SizeUnit::Unit SizeUnit::defaultUnit()
{
	return Unit::Centimeters;
}
