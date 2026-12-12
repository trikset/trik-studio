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

#pragma once
#include <QtSvg/QGraphicsSvgItem>
#include <QScopedPointer>
#include <twoDModel/engine/model/image.h>

#include <qrutils/graphicsUtils/rectangleImpl.h>
#include "sensorItem.h"
#include "src/engine/items/solidItem.h"
#include "twoDModel/engine/model/robotModel.h"

namespace twoDModel {
namespace view {

class ServoAttachmentItem;

/** @brief Class that represents a robot in 2D model */
class RobotItem : public graphicsUtils::RotateItem, public items::SolidItem
{
	Q_OBJECT

public:
	RobotItem(graphicsUtils::AbstractCoordinateSystem *metricSystem, const QString &robotImageFileName,
		model::RobotModel &robotModel);

	QRectF boundingRect() const override;
	QRectF calcNecessaryBoundingRect() const override;
	void drawItem(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
	void drawExtractionForItem(QPainter *painter) override;
	void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
	void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
	void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
	void resizeItem(QGraphicsSceneMouseEvent *event) override;

	QDomElement serialize(QDomElement &parent) const override;
	void deserialize(const QDomElement &element) override;

	/// Returns a mapping of ports to connected configured sensors.
	QMap<kitBase::robotModel::PortInfo, SensorItem *> const &sensors() const;

	/// Returns a mapping of ports to connected servo attachments.
	QMap<kitBase::robotModel::PortInfo, ServoAttachmentItem *> const &attachments() const;

	void addSensor(const kitBase::robotModel::PortInfo &port, SensorItem *sensor);
	void removeSensor(const kitBase::robotModel::PortInfo &port);

	void addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentItem *attachment);
	void removeAttachment(const kitBase::robotModel::PortInfo &port);
	void updateSensorPosition(const kitBase::robotModel::PortInfo &port);
	void updateSensorRotation(const kitBase::robotModel::PortInfo &port);
	void updateAttachmentPosition(const kitBase::robotModel::PortInfo &port);
	void updateAttachmentRotation(const kitBase::robotModel::PortInfo &port);
	void updateAttachmentState(const kitBase::robotModel::PortInfo &port);

	void setNeededBeep(bool isNeededBeep);

	void recoverDragStartPosition();
	model::RobotModel &robotModel();

	/// Sets robot`s position to the start position marker.
	void returnToStartPosition();

	/// Returns true if a robot is currently dragged with mouse.
	bool isDragged() const;

	QPolygonF collidingPolygon() const override;
	BodyType bodyType() const override;

protected:
	QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;

	void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;

Q_SIGNALS:
	void mousePressed();
	void changedPosition(twoDModel::view::RobotItem *robotItem);
	void drawTrace(const QPen &pen, const QPointF &from, const QPointF &to);
	void recoverRobotPosition(QPointF oldPos);
	void sensorAdded(twoDModel::view::SensorItem *sensor);
	void sensorRemoved(twoDModel::view::SensorItem *sensor);
	void sensorUpdated(twoDModel::view::SensorItem *sensor);
	void attachmentAdded(twoDModel::view::ServoAttachmentItem *attachment);
	void attachmentRemoved(twoDModel::view::ServoAttachmentItem *attachment);
	void attachmentUpdated(twoDModel::view::ServoAttachmentItem *attachment);
	void attachmentStateChanged(twoDModel::view::ServoAttachmentItem *attachment);

private:
	class BeepItem : public QGraphicsItem
	{
	protected:
		void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
		QRectF boundingRect() const override;

	private:
		void drawBeep(QPainter *painter);
		void drawBeepArcs(QPainter *painter, QPointF center, qreal radius);
	};

	/// Same as QGraphicsItem::setPos(). Needed as slot for connection.
	void setPos(QPointF newPos);
	/// Same as QGraphicsItem::setRotation(). Needed as slot for connection.
	void setRotation(qreal rotation);
	void ride(QPointF newPos, qreal rotation);
	void updateGraphicParams();
	void onLanded();
	void updateImage();

	/** @brief Image of a robot drawn on scene */
	// Use utilitary class that can handle PNG & SVG properly.
	// QImage renders SVG ugly, thus robot moves smothier now
	twoDModel::model::Image mImage;

	BeepItem mBeepItem;

	QMap<kitBase::robotModel::PortInfo, SensorItem *> mSensors; // Does not have ownership
	QMap<kitBase::robotModel::PortInfo, ServoAttachmentItem *> mServoAttachments; // Does not have ownership

	QPointF mDragStart;
	QPointF mMarkerPoint;

	model::RobotModel &mRobotModel;
};

}
}
