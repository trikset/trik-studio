/* Copyright 2007-2015 QReal Research Group
 * Copyright 2026 CyberTech Labs Ltd.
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

#include "fonts.h"

#include <QtCore/QDir>
#include <QtCore/QSet>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontInfo>

#include <qrkernel/platformInfo.h>
#include <qrkernel/settingsManager.h>

#include <QsLog.h>

using namespace qReal;

namespace {

QString fontsDirectory()
{
	auto directory = PlatformInfo::invariantSettingsPath(QStringLiteral("pathToFonts")).trimmed();
	if (directory.isEmpty()) {
		QLOG_ERROR() << "The \"pathToFonts\" setting is empty, application fonts will not be loaded";
	}

	return directory;
}

QStringList fontFilesIn(const QString &directory)
{
	if (directory.isEmpty()) {
		return {};
	}

	QDir dir(directory);
	if (!dir.exists()) {
		return {};
	}

	QStringList files;
	const QStringList filters = {QStringLiteral("*.ttf"), QStringLiteral("*.otf")};
	const auto names = dir.entryList(filters, QDir::Files, QDir::Name);
	for (const auto &name : names) {
		files << dir.filePath(name);
	}

	return files;
}

/// Registers files whose families are not all provided by the system already,
/// so system families keep precedence.
void registerFontsFrom(const QString &directory, const QSet<QString> &systemFamilies)
{
	const auto files = fontFilesIn(directory);
	for (const auto &file : files) {
		const auto fontId = QFontDatabase::addApplicationFont(file);
		if (fontId == -1) {
			QLOG_WARN() << "Failed to register font:" << file;
			continue;
		}

		const auto families = QFontDatabase::applicationFontFamilies(fontId);
		bool providedBySystem = !families.isEmpty();
		for (const auto &family : families) {
			if (!systemFamilies.contains(family.toCaseFolded())) {
				providedBySystem = false;
				break;
			}
		}

		if (providedBySystem) {
			QFontDatabase::removeApplicationFont(fontId);
			continue;
		}

		QLOG_DEBUG() << "Registered font:" << file << "families:" << families;
	}
}

void registerApplicationFonts()
{
	const auto directory = fontsDirectory();

	QSet<QString> systemFamilies;
	const auto systemFontFamilies = QFontDatabase().families();
	for (const auto &family : systemFontFamilies) {
		systemFamilies.insert(family.toCaseFolded());
	}

	registerFontsFrom(directory, systemFamilies);
}

}

Fonts::Fonts(QObject *parent)
	: QObject(parent)
{
	registerApplicationFonts();

	connect(SettingsManager::instance(), &SettingsManager::settingsChanged, this,
		[this](const QString &key, const QVariant &, const QVariant &) {
		for (const auto role : {FontRole::SceneLabels, FontRole::CodeEditor, FontRole::StartPage}) {
			if (key == familiesKey(role) || key == fontKey(role)) {
				emit fontChanged(role);
				break;
			}
		}
	});
}

QFont Fonts::sceneLabelsFont() const
{
	return font(FontRole::SceneLabels);
}

QFont Fonts::codeEditorFont() const
{
	return font(FontRole::CodeEditor);
}

QFont Fonts::uiFont() const
{
	return font(FontRole::StartPage);
}

QFont Fonts::font(FontRole role) const
{
	// QSettings reads an unquoted comma separated INI value as a QStringList,
	// but a value written as a single string comes back as a quoted QString.
	// Joining and splitting again yields the same family list for both forms.
	const auto configuredFamilies =
		SettingsManager::value(familiesKey(role)).toStringList().join(',').split(',', Qt::SkipEmptyParts);
	if (configuredFamilies.isEmpty()) {
		QLOG_DEBUG() << "No font families are configured for" << roleGroup(role)
			     << "- using the system font:" << systemFamily(role);
	}

	const auto families = withSystemFallback(role, configuredFamilies);
	const auto attributes = SettingsManager::value(fontKey(role)).toStringList().join(',').trimmed();

	QFont result;
	if (!attributes.isEmpty() && !families.isEmpty()) {
		result.fromString(families.first() + ',' + attributes);
	}

	applyRoleTraits(result, role);
	applyFamilies(result, families);
	return result;
}

void Fonts::setUserFont(FontRole role, const QFont &font) const
{
	QFont roleFont = font;
	applyRoleTraits(roleFont, role);
	SettingsManager::setValue(familiesKey(role), QStringList {roleFont.family()});
	SettingsManager::setValue(fontKey(role), roleFont.toString().section(',', 1).split(',', Qt::SkipEmptyParts));
}

QString Fonts::roleGroup(FontRole role)
{
	switch (role) {
	case FontRole::CodeEditor:
		return QStringLiteral("Fonts/CodeEditor");
	case FontRole::StartPage:
		return QStringLiteral("Fonts/StartPage");
	case FontRole::SceneLabels:
	default:
		return QStringLiteral("Fonts/SceneLabels");
	}
}

QString Fonts::familiesKey(FontRole role)
{
	return roleGroup(role) + "/Families";
}

QString Fonts::fontKey(FontRole role)
{
	return roleGroup(role) + "/Font";
}

QStringList Fonts::withSystemFallback(FontRole role, const QStringList &families)
{
	auto result = families;
	const auto system = systemFamily(role);
	if (!system.isEmpty() && !result.contains(system, Qt::CaseInsensitive)) {
		result << system;
	}

	return result;
}

QString Fonts::systemFamily(FontRole role)
{
	const auto fontType = role == FontRole::StartPage ? QFontDatabase::GeneralFont : QFontDatabase::FixedFont;
	return QFontDatabase::systemFont(fontType).family();
}

void Fonts::applyRoleTraits(QFont &font, FontRole role)
{
	if (role == FontRole::CodeEditor) {
		font.setFixedPitch(true);
	}
}

void Fonts::applyFamilies(QFont &font, const QStringList &families)
{
	if (families.isEmpty()) {
		return;
	}

	font.setFamilies(families);
	font.setFamily(QFontInfo(font).family());
}
