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

#include "fontSettingsWidget.h"

#include <algorithm>

#include <QtCore/QEvent>
#include <QtGui/QFontInfo>
#include <QtWidgets/QDialog>
#include <QtWidgets/QFontDialog>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSizePolicy>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <qrgui/brandManager/brandManager.h>

using namespace qReal;

FontSettingsWidget::FontSettingsWidget(QWidget *parent)
	: QWidget(parent)
{
	setupUi();
	setupRoleRows();
	reload();
	retranslate();
}

void FontSettingsWidget::setupUi()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	mHeader = new QToolButton(this);
	mHeader->setCheckable(true);
	mHeader->setChecked(true);
	mHeader->setAutoRaise(true);
	mHeader->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	mHeader->setArrowType(Qt::DownArrow);
	layout->addWidget(mHeader, 0, Qt::AlignLeft);

	mContent = new QFrame(this);
	mContent->setFrameShape(QFrame::StyledPanel);
	mContent->setFrameShadow(QFrame::Raised);

	mRolesLayout = new QGridLayout(mContent);
	mRolesLayout->setColumnStretch(1, 1);
	layout->addWidget(mContent);

	connect(mHeader, &QToolButton::toggled, this, [this](bool expanded) {
		mContent->setVisible(expanded);
		mHeader->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
	});
}

void FontSettingsWidget::setupRoleRows()
{
	// FontRole::StartPage is resolved from settings but intentionally has no UI row.
	const QVector<FontRole> roles = {
		FontRole::SceneLabels,
		FontRole::CodeEditor,
	};
	mRows.reserve(roles.size());

	for (const auto role : roles) {
		const auto row = mRows.size();

		RoleRow widgets;
		widgets.role = role;
		widgets.title = new QLabel(mContent);
		widgets.chooseButton = new QPushButton(mContent);
		// Keep the button geometry independent of the preview font.
		widgets.chooseButton->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		widgets.chooseButton->setFixedHeight(fontMetrics().height() + 12);

		mRolesLayout->addWidget(widgets.title, row, 0);
		mRolesLayout->addWidget(widgets.chooseButton, row, 1);

		mRows.append(widgets);

		connect(widgets.chooseButton, &QPushButton::clicked, this, [this, row] { chooseFont(row); });
	}
}

void FontSettingsWidget::reload()
{
	for (auto &row : mRows) {
		row.pendingFont = BrandManager::fonts()->font(row.role);
	}

	updateAllRows();
}

bool FontSettingsWidget::hasChanges() const
{
	return std::any_of(mRows.cbegin(), mRows.cend(), [this](const RoleRow &row) { return isChanged(row); });
}

void FontSettingsWidget::save()
{
	for (auto &row : mRows) {
		if (!isChanged(row)) {
			continue;
		}

		BrandManager::fonts()->setUserFont(row.role, row.pendingFont);
		row.pendingFont = BrandManager::fonts()->font(row.role);
	}
}

bool FontSettingsWidget::isChanged(const RoleRow &row) const
{
	return row.pendingFont.toString() != BrandManager::fonts()->font(row.role).toString();
}

void FontSettingsWidget::changeEvent(QEvent *e)
{
	QWidget::changeEvent(e);
	if (e->type() == QEvent::LanguageChange) {
		retranslate();
	}
}

void FontSettingsWidget::chooseFont(int row)
{
	QFontDialog dialog(this);
	// Bundled fonts live only in QFontDatabase, so the native GTK dialog
	// (which enumerates fonts through fontconfig) cannot see or select them.
	dialog.setOption(QFontDialog::DontUseNativeDialog);
	dialog.setCurrentFont(mRows.at(row).pendingFont);

	const auto initialFont = dialog.currentFont();
	if (dialog.exec() != QDialog::Accepted) {
		return;
	}

	// Accepting the unchanged selection must not turn the default font into
	// an explicit user override.
	const auto selectedFont = dialog.currentFont();
	if (selectedFont == initialFont) {
		return;
	}

	mRows[row].pendingFont = selectedFont;
	updateRow(row);
}

void FontSettingsWidget::updateRow(int row)
{
	const auto &widgets = mRows.at(row);
	const auto &roleFont = widgets.pendingFont;

	auto displayFont = roleFont;
	const auto uiPointSize = QFontInfo(font()).pointSize();
	if (uiPointSize > 0) {
		displayFont.setPointSize(uiPointSize);
	}

	const auto description = fontDescription(roleFont);
	widgets.chooseButton->setText(description.isEmpty() ? tr("Choose Font...") : description);
	widgets.chooseButton->setFont(displayFont);
}

void FontSettingsWidget::updateAllRows()
{
	for (auto row = 0; row < mRows.size(); ++row) {
		updateRow(row);
	}
}

void FontSettingsWidget::retranslate()
{
	mHeader->setText(tr("Fonts"));

	for (auto &widgets : mRows) {
		widgets.title->setText(tr("%1:").arg(roleTitle(widgets.role)));
		widgets.chooseButton->setToolTip(tr("Choose Font..."));
	}

	updateAllRows();
}

QString FontSettingsWidget::fontDescription(const QFont &font) const
{
	const QFontInfo info(font);
	const auto family = info.family();
	if (family.isEmpty()) {
		return {};
	}

	const auto styleName = info.styleName();

	QStringList parts {family};
	if (!styleName.isEmpty()) {
		parts << styleName;
	}

	if (font.pointSize() > 0) {
		parts << QString::number(font.pointSize());
	}

	return parts.join(' ');
}

QString FontSettingsWidget::roleTitle(FontRole role) const
{
	switch (role) {
	case FontRole::SceneLabels:
		return tr("Diagram labels");
	case FontRole::CodeEditor:
		return tr("Code editor");
	default:
		return {};
	}
}
