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
/// @brief Implements the port-name label shown for attached 2D model items.

#include "portItem.h"

#include <QtGui/QBrush>
#include <QtGui/QFontMetrics>
#include <QtGui/QPen>
#include <QtGui/QTextOption>

using namespace twoDModel::view;

PortItem::PortItem(const kitBase::robotModel::PortInfo &port, QGraphicsItem *parent)
	: QGraphicsItem(parent)
	, mPort(port)
	, mFont(QStringLiteral("Times"), 10, QFont::Normal, true)
	, mBoundingRect(QFontMetrics(mFont).boundingRect(port.userFriendlyName()))
{
	setFlag(ItemIgnoresTransformations);
}

QRectF PortItem::boundingRect() const
{
	return mBoundingRect;
}

void PortItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
	Q_UNUSED(option)
	Q_UNUSED(widget)

	painter->save();

	QPen pen(Qt::yellow);
	pen.setWidth(2);
	painter->setPen(pen);
	painter->setBrush(Qt::yellow);
	painter->drawRoundedRect(boundingRect(), 2, 2);

	pen.setColor(Qt::black);
	painter->setPen(pen);
	painter->setFont(mFont);
	painter->drawText(boundingRect(), mPort.userFriendlyName(), QTextOption(Qt::AlignCenter));

	painter->restore();
}
