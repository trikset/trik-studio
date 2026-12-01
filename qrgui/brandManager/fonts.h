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
///
/// Font resolution model.
///
/// Fonts are resolved per role (see FontRole). Every role is described by a
/// settings group with exactly two keys. The groups are `Fonts/SceneLabels`,
/// `Fonts/CodeEditor` and `Fonts/StartPage`:
///
///   * `Families` - ordered lookup chain of font families, stored as a
///                  QStringList. A value persisted as a single comma separated
///                  string is normalized by joining and splitting again. This
///                  is the only source of families used for resolution: when
///                  the user selects a font, the whole chain is replaced with
///                  the selected family.
///   * `Font`     - serialized QFont attributes without the family, i.e. the
///                  QFont::toString() suffix starting from the point size
///                  (`12,-1,5,75,0,0,0,0,0`), stored as a QStringList of comma
///                  separated fields and joined back before parsing. It holds
///                  both the built-in baseline attributes and the attributes
///                  chosen by the user.
/// @todo Replace this opaque `QFont::toString()` suffix with readable
///       per-property settings (size, weight, style, ...) and a dedicated
///       parser. The current form is a temporary workaround that keeps the
///       existing behavior without growing the code much.
///
/// Factory defaults of the `Families` and `Font` keys are not hard-coded in
/// this class: they live in the `:/settingsDefaultValues` resource (see
/// `qrkernel/settingsDefaultValues`) and are applied by the global "restore
/// default settings" action, which clears the whole settings store. The regular
/// resolution in font() never consults them: `Families` and `Font` from settings
/// are used as is, and the system font of the role is always appended to the
/// chain as the last resort, so all roles still get a role-appropriate fallback
/// when nothing matches.
///
/// Factory defaults:
///
///   * SceneLabels: the same monospace chain as CodeEditor; 11 pt;
///   * CodeEditor:  Intel One Mono, Hack, Source Code Pro, Fira Code,
///                  JetBrains Mono, PT Mono, Cascadia Code, Cascadia Mono,
///                  Monaco, Consolas, Menlo, Ubuntu Sans Mono, DejaVu Sans Mono; 9 pt;
///   * Ui:          Segoe UI, SF Pro Text, Helvetica Neue, Cantarell,
///                  Ubuntu Sans, Ubuntu, Noto Sans, DejaVu Sans; system size.
///
/// The resolution performed by font() is:
///
///   1. the `Families` chain is read from settings;
///   2. the system font family of the role is appended when it is not already
///      present, so an empty chain and a chain with no installed families both
///      end up with the correct system fallback (general or fixed font);
///   3. the `Font` attributes are applied to a QFont parsed together with the
///      first family;
///   4. the ordered chain is stored in QFont::families() and Qt uses it for
///      font matching and per-glyph fallback;
///   5. QFont::family() is resolved to the first family of the chain that is
///      actually installed, so consumers that can only handle a single family
///      (for example Scintilla) receive a usable family instead of the preferred
///      one. The chain itself is kept for Qt's text layout.
///
/// Application fonts are not compiled into the binary: they are discovered in
/// the directory configured by the `pathToFonts` setting (resolved through the
/// common path configuration and overridable per platform/installer in
/// `platform.config`). The installer ships them in `resources/fonts` on
/// Linux/macOS and in `fonts` next to the executable on Windows. Families
/// already provided by the operating system keep precedence over files with
/// the same family.

/// Logical purposes for which the application asks for a font.
enum class FontRole {
	/// Inline labels on the diagram scene.
	SceneLabels,
	/// Monospace font of the source code editor.
	CodeEditor,
	/// Text on the start page.
	StartPage
};

/// Resolves the fonts used by the application and persists font settings.
class QRGUI_BRAND_MANAGER_EXPORT Fonts : public QObject
{
	Q_OBJECT
	Q_DISABLE_COPY(Fonts)
public:
	explicit Fonts(QObject *parent = nullptr);

	~Fonts() override = default;

	/// Registers font files from the application fonts directory. Called once
	/// at application startup; separate from the constructor so lightweight
	/// Fonts instances (for example the settings editor) do not re-register the
	/// bundled fonts.
	static void registerApplicationFonts();

	/// Returns font for inline labels on scene.
	QFont sceneLabelsFont() const;

	/// Returns monospace font for the source code editor.
	QFont codeEditorFont() const;

	/// Returns regular font for the user interface.
	QFont uiFont() const;

	/// Returns a font resolved for the given role.
	/// See the file-level documentation for the resolution rules.
	QFont font(FontRole role) const;

	/// Replaces the family chain of the role with the selected font's family
	/// and stores the remaining font attributes.
	void setUserFont(FontRole role, const QFont &font) const;

Q_SIGNALS:
	/// Emitted when either settings key of the role changes.
	void fontChanged(FontRole role);

private:
	/// Returns the settings group of the role, for example `Fonts/CodeEditor`.
	static QString roleGroup(FontRole role);

	/// Returns the settings key holding the family chain of the role.
	static QString familiesKey(FontRole role);

	/// Returns the settings key holding the serialized attributes of the role.
	static QString fontKey(FontRole role);

	/// Appends the system family of the role to the chain unless it is already
	/// present. This guarantees a role-appropriate fallback even when none of
	/// the configured families is installed.
	static QStringList withSystemFallback(FontRole role, const QStringList &families);

	/// Returns the system font family for the role's kind of text: a fixed
	/// font for monospace roles and the general font for the UI.
	static QString systemFamily(FontRole role);

	/// Applies role-specific traits that are independent of the family chain.
	static void applyRoleTraits(QFont &font, FontRole role);

	/// Applies an ordered family chain to the font. The chain is stored in
	/// QFont::families() for Qt's matching and fallback, while QFont::family()
	/// is set to the first installed family so single-family consumers work.
	static void applyFamilies(QFont &font, const QStringList &families);
};

}
