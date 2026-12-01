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

#pragma once

#include <QtCore/QVector>
#include <QtWidgets/QWidget>

#include <qrgui/brandManager/fonts.h>

class QFrame;
class QGridLayout;
class QLabel;
class QPushButton;
class QToolButton;

/// @file
///
/// Font settings editor widget.
///
/// The widget is a single collapsible "Fonts" section. Every font role is a
/// row with the role title and a button that renders the current font
/// description in that font itself. The section is built from ordinary widgets
/// and layouts, so Qt keeps its geometry correct without any view, item model
/// or delegate.
///
/// The widget keeps a pending font per role and writes it to settings only when
/// save() is called; reload() discards the pending state.

/// Edits fonts of all application roles as a collapsible section.
class FontSettingsWidget : public QWidget
{
	Q_OBJECT

public:
	/// Creates the widget and loads the initial state from settings.
	explicit FontSettingsWidget(QWidget *parent = nullptr);

	/// Reloads the state from settings, discarding pending changes.
	void reload();

	/// Returns true when at least one role has unsaved changes.
	bool hasChanges() const;

	/// Writes the staged changes through Fonts.
	void save();

protected:
	/// Retranslates the widget on language change.
	void changeEvent(QEvent *e) override;

private:
	/// Widgets of one font role row.
	struct RoleRow {
		qReal::FontRole role = qReal::FontRole::SceneLabels;
		QFont pendingFont;
		QLabel *title = nullptr;
		QPushButton *chooseButton = nullptr;
	};

	/// Builds the collapsible section header and its content container.
	void setupUi();

	/// Creates one row with the choose font button for every supported role.
	void setupRoleRows();

	/// Opens the font dialog and stages the selected font for the row.
	void chooseFont(int row);

	/// Returns true when the pending font of the row differs from settings.
	bool isChanged(const RoleRow &row) const;

	/// Updates the preview text and font of one role row.
	void updateRow(int row);

	/// Updates the previews of all role rows.
	void updateAllRows();

	/// Retranslates all user-visible strings.
	void retranslate();

	/// Returns a human readable description of the font.
	QString fontDescription(const QFont &font) const;

	/// Returns the display name of the role.
	QString roleTitle(qReal::FontRole role) const;

	/// Font resolver used to read and persist the role fonts.
	qReal::Fonts mFonts;

	/// The header button that expands or collapses the section.
	QToolButton *mHeader = nullptr;

	/// The container with the role rows.
	QFrame *mContent = nullptr;

	/// The layout that holds the role rows.
	QGridLayout *mRolesLayout = nullptr;

	/// Widgets and pending fonts of the role rows, in display order.
	QVector<RoleRow> mRows;
};
