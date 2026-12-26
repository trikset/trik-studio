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
/// @brief Declares the port-name label shown for attached 2D model items.

#pragma once

#include <QtCore/QRect>
#include <QtGui/QFont>
#include <QtGui/QPainter>
#include <QtWidgets/QGraphicsItem>

#include <kitBase/robotModel/portInfo.h>

namespace twoDModel {
namespace view {

/// Small yellow label with a port name. Typically shown while an item is hovered, so the user can see
/// which port the item is attached to.
class PortItem : public QGraphicsItem
{
public:
	explicit PortItem(const kitBase::robotModel::PortInfo &port, QGraphicsItem *parent = nullptr);

	/// Size of the label, derived from the port name font metrics.
	QRectF boundingRect() const override;

protected:
	/// Draws the yellow rounded label with the port name.
	void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
	const kitBase::robotModel::PortInfo mPort;
	const QFont mFont;
	const QRect mBoundingRect;
};

}
}
