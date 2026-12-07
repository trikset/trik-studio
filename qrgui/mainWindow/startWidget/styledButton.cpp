/* Copyright 2007-2015 QReal Research Group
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

#include "styledButton.h"

#include <QtWidgets/QLabel>
#include <QtWidgets/QStyle>

#include "brandManager/brandManager.h"
#include "circleWidget.h"

using namespace qReal;

StyledButton::StyledButton(const QString &text, const QString &icon, QWidget *parent)
	: QPushButton(parent)
{
	setMouseTracking(true);

	auto direction = icon.isEmpty() ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
	auto *const layout = new QBoxLayout(direction);

	if (!icon.isEmpty()) {
		setObjectName("withIcon");
		layout->addStretch();
		QWidget *const circleWidget = new CircleWidget(QSize(100, 100), icon);
		layout->addWidget(circleWidget);
		layout->setAlignment(circleWidget, Qt::AlignHCenter);
		bindHighlightedOnHover(circleWidget);
	}

	auto *const textLabel = new QLabel(text);
	textLabel->setWordWrap(true);
	textLabel->setAttribute(Qt::WA_Hover);
	if (!icon.isEmpty()) {
		textLabel->setObjectName("withoutIcon");
	}

	// Beginning from some version of Qt >= 5.5 QLabel does not take into account word wrap when calculating size hint,
	// so second line becomes clipped off. We use two lines for some buttons, so we manually set minimum height of a
	// label to fit two lines with our default font. Somebody who has internet connection shall provide more adequate
	// solution.
	textLabel->setMinimumHeight(55);

	layout->addWidget(textLabel);
	bindHighlightedOnHover(textLabel);

	if (!icon.isEmpty()) {
		layout->setAlignment(textLabel, Qt::AlignHCenter);
		layout->addStretch();
	}

	setFlat(true);
	setStyleSheet(BrandManager::styles()->startTabButtonStyle());
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	setLayout(layout);
}

void StyledButton::bindHighlightedOnHover(QWidget *const widget)
{
	widget->setProperty("enabled", false);
	mChildren << widget;
}

QSize StyledButton::sizeHint() const
{
	const QSize result = QPushButton::sizeHint();
	return layout() ? result.expandedTo(layout()->sizeHint()) : result;
}

QSize StyledButton::minimumSizeHint() const
{
	const QSize result = QPushButton::minimumSizeHint();
	return layout() ? result.expandedTo(layout()->minimumSize()) : result;
}

void StyledButton::enterEvent(QEvent *event)
{
	QPushButton::enterEvent(event);
	highlight(true);
}

void StyledButton::leaveEvent(QEvent *event)
{
	QPushButton::leaveEvent(event);
	highlight(false);
}

void StyledButton::highlight(bool on)
{
	for (QWidget *const child : mChildren) {
		child->setProperty("enabled", on);
		child->style()->unpolish(child);
		child->style()->polish(child);
	}
}
