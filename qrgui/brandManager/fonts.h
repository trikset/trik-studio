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

#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QFont>

#include "qrgui/brandManager/brandManagerDeclSpec.h"

namespace qReal {

/// @file
/// @brief Font roles and the application font resolution model.
///
/// Factory defaults for the settings live in `qrkernel/settingsDefaultValues`;
/// this file defines how they are resolved and applied.

/// Logical purposes for which the application asks for a font.
enum class FontRole {
	/// Inline labels on the diagram scene.
	SceneLabels,
	/// Monospace font of the source code editor.
	CodeEditor,
	/// Text on the start page.
	StartPage
};

/// Resolves fonts per role and persists the role settings.
///
/// Settings groups: `Fonts/SceneLabels`, `Fonts/CodeEditor`, `Fonts/StartPage`.
/// Each group has a `Families` key; `SceneLabels` and `CodeEditor` also have a
/// `Font` key:
///   * `Families` - ordered chain of font families stored as a QStringList;
///                  a single comma separated value is normalized to a list.
///   * `Font`     - QFont attributes without the family, stored as a QStringList
///                  of the QFont::toString() fields. `StartPage` has no `Font`
///                  key and uses QFont's default attributes.
///
/// SettingsManager supplies the values, falling back to
/// `qrkernel/settingsDefaultValues` when the user has not overridden a key.
///
/// font() resolves a role as follows:
///   1. reads the `Families` chain;
///   2. appends the role's system family when available and not already present;
///   3. applies `Font` attributes together with the first family;
///   4. stores the chain in QFont::families() for matching and per-glyph fallback;
///   5. sets QFont::family() to the family QFontInfo resolves, which may be empty
///      when no font is available, for single-family consumers.
///
/// Application fonts are external files found through the `pathToFonts` setting;
/// the installer places them in that directory. System families keep precedence
/// over files that provide the same family.
class QRGUI_BRAND_MANAGER_EXPORT Fonts : public QObject
{
	Q_OBJECT
	Q_DISABLE_COPY(Fonts)
public:
	explicit Fonts(QObject *parent = nullptr);

	~Fonts() override = default;

	/// Returns font for inline labels on scene.
	QFont sceneLabelsFont() const;

	/// Returns monospace font for the source code editor.
	QFont codeEditorFont() const;

	/// Returns the font of the StartPage role.
	QFont uiFont() const;

	/// Returns a font resolved for the given role.
	/// See the class documentation for the resolution rules.
	QFont font(FontRole role) const;

	/// Replaces the family chain of the role with the selected font's family
	/// and stores the remaining font attributes.
	void setUserFont(FontRole role, const QFont &font) const;

Q_SIGNALS:
	/// Emitted when either settings key of the role changes.
	void fontChanged(qReal::FontRole role);

private:
	/// Returns the settings group of the role, for example `Fonts/CodeEditor`.
	static QString roleGroup(FontRole role);

	/// Returns the settings key holding the family chain of the role.
	static QString familiesKey(FontRole role);

	/// Returns the settings key holding the serialized attributes of the role.
	static QString fontKey(FontRole role);

	/// Appends the system family of the role to the chain when it is available
	/// and not already present, so roles get a role-appropriate fallback when
	/// none of the configured families is installed.
	static QStringList withSystemFallback(FontRole role, const QStringList &families);

	/// Returns the system font family for the role's kind of text: a fixed
	/// font for monospace roles and the general font for the UI.
	static QString systemFamily(FontRole role);

	/// Applies role-specific traits that are independent of the family chain.
	static void applyRoleTraits(QFont &font, FontRole role);

	/// Applies an ordered family chain to the font. The chain is stored in
	/// QFont::families() for Qt's matching and fallback, while QFont::family()
	/// is set to the family QFontInfo resolves. It may be empty when no font
	/// is available.
	static void applyFamilies(QFont &font, const QStringList &families);
};

}
