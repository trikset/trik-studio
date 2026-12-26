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

#include "robotItem.h"

#include "servoAttachmentItem.h"

#include "twoDModel/engine/model/constants.h"
#include "src/engine/items/startPosition.h"
#include "twoDModel/engine/model/twoDModelRobotParameters.h"

using namespace twoDModel::view;
using namespace graphicsUtils;
using namespace twoDModel::model;
using namespace kitBase::robotModel::robotParts;

const int border = 0;
const int defaultTraceWidth = 6;

RobotItem::RobotItem(graphicsUtils::AbstractCoordinateSystem *metricSystem, const QString &robotImageFileName,
	model::RobotModel &robotModel)
	: mImage(robotImageFileName, true)
	, mRobotModel(robotModel)
{
	mMass.setValue(mRobotModel.parameters()->mass());
	mFriction.setValue(mRobotModel.parameters()->friction());
	mRestitution.setValue(mRobotModel.parameters()->restitution());
	setCoordinateSystem(metricSystem);
	connect(&mRobotModel, &model::RobotModel::robotRided, this, &RobotItem::ride);
	connect(&mRobotModel, &model::RobotModel::positionChanged, this, &RobotItem::setPos);
	connect(&mRobotModel, &model::RobotModel::rotationChanged, this, &RobotItem::setRotation);
	connect(&mRobotModel, &model::RobotModel::playingSoundChanged, this, &RobotItem::setNeededBeep);

	connect(&mRobotModel.configuration(), &model::SensorsConfiguration::deviceRemoved, this,
		&RobotItem::removeSensor);
	connect(&mRobotModel.configuration(), &model::SensorsConfiguration::positionChanged, this,
		&RobotItem::updateSensorPosition);
	connect(&mRobotModel.configuration(), &model::SensorsConfiguration::rotationChanged, this,
		&RobotItem::updateSensorRotation);
	connect(&mRobotModel.attachmentsConfiguration(), &model::ServoAttachmentsConfiguration::positionChanged, this,
		&RobotItem::updateAttachmentPosition);
	connect(&mRobotModel.attachmentsConfiguration(), &model::ServoAttachmentsConfiguration::rotationChanged, this,
		&RobotItem::updateAttachmentRotation);

	connect(&mRobotModel.info(), &twoDModel::robotModel::TwoDRobotModel::settingsChanged, this,
		&RobotItem::updateImage);

	setAcceptHoverEvents(true);
	setAcceptDrops(true);
	setZValue(ZValue::Robot);

	connect(&mRobotModel, &model::RobotModel::deserialized, this, [this](QPointF newPos, qreal newAngle) {
		Q_UNUSED(newPos)
		Q_UNUSED(newAngle)
		prepareGeometryChange();
		updateGraphicParams();
		savePos();
	});

	QPen pen(this->pen());
	pen.setWidth(defaultTraceWidth);
	setPen(pen);
	mBeepItem.setParentItem(this);
	updateGraphicParams();

	QHash<kitBase::robotModel::PortInfo, kitBase::robotModel::DeviceInfo> sensors =
		robotModel.info().specialDevices();
	for (auto it = sensors.begin(); it != sensors.end(); it++) {
		const auto &port = it.key();
		const auto &device = it.value();

		auto *sensorItem = new SensorItem(coordinateSystem(), robotModel.configuration(), port,
			robotModel.info().sensorImagePath(device), robotModel.info().sensorImageRect(device),
			&robotModel.info());
		addSensor(port, sensorItem);

		const QPair<QPoint, qreal> configuration(robotModel.info().specialDeviceConfiguration(port));
		QPointF position(configuration.first.x() * boundingRect().width() / 2,
			configuration.first.y() * boundingRect().height() / 2);
		sensorItem->setPos(position + boundingRect().center());
		sensorItem->setRotation(configuration.second);
	}
	savePos();
}

void RobotItem::updateGraphicParams()
{
	const QSizeF robotSize = mRobotModel.parameters()->size();
	setX2(x1() + robotSize.width());
	setY2(y1() + robotSize.height());
	mMarkerPoint = mRobotModel.parameters()->rotationCenter();
	setTransformOriginPoint(mRobotModel.parameters()->robotCenter());
	mBeepItem.setPos((robotSize.width() - beepWavesSize) / 2, (robotSize.height() - beepWavesSize) / 2);
	mBeepItem.setVisible(false);
	RotateItem::init();
}

void RobotItem::drawItem(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
	Q_UNUSED(option)
	Q_UNUSED(widget)
	painter->setRenderHint(QPainter::Antialiasing);
	painter->setRenderHint(QPainter::SmoothPixmapTransform);
	mImage.draw(*painter, RectangleImpl::calcRect(x1(), y1(), x2(), y2()));
}

void RobotItem::drawExtractionForItem(QPainter *painter)
{
	if (!isSelected()) {
		for (QGraphicsItem *child : childItems()) {
			if (auto *item = dynamic_cast<graphicsUtils::AbstractItem *>(child)) {
				if (item->isHovered()) {
					return;
				}
			}
		}
	}

	painter->setPen(QPen(Qt::blue));
	painter->drawRect(QRectF(QPointF(x1(), y1()), QPointF(x2(), y2())));
}

QRectF RobotItem::boundingRect() const
{
	return RectangleImpl::boundingRect(x1(), y1(), x2(), y2(), border);
}

QRectF RobotItem::calcNecessaryBoundingRect() const
{
	return boundingRect().adjusted(border, border, -border, -border);
}

void RobotItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
	Q_EMIT mousePressed();
	AbstractItem::mousePressEvent(event);

	if (editable()) {
		mRobotModel.onRobotLiftedFromGround();
		mDragStart = mRobotModel.position();
	}
}

void RobotItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
	AbstractItem::mouseMoveEvent(event);
}

void RobotItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
	AbstractItem::mouseReleaseEvent(event);
	if (editable()) {
		onLanded();
	}
}

void RobotItem::onLanded()
{
	mRobotModel.onRobotReturnedOnGround();
	Q_EMIT changedPosition(this);
}

void RobotItem::resizeItem(QGraphicsSceneMouseEvent *event)
{
	Q_UNUSED(event);
}

QDomElement RobotItem::serialize(QDomElement &parent) const
{
	QDomElement result = RotateItem::serialize(parent);
	auto *coordSystem = coordinateSystem();
	result.setTagName("robot");
	result.setAttribute("position",
		QString::number(coordSystem->toUnit(x())) + ":" + QString::number(coordSystem->toUnit(y())));
	result.setAttribute("direction", QString::number(rotation()));
	return result;
}

void RobotItem::deserialize(const QDomElement &element)
{
	auto *coordSystem = coordinateSystem();
	const QString positionStr = element.attribute("position", "0:0");
	const QStringList splittedStr = positionStr.split(":");
	const auto x = static_cast<qreal>(splittedStr[0].toDouble());
	const auto y = static_cast<qreal>(splittedStr[1].toDouble());
	setPos(coordSystem->toPx(QPointF(x, y)));

	setRotation(element.attribute("direction", "0").toDouble());
}

QMap<kitBase::robotModel::PortInfo, SensorItem *> const &RobotItem::sensors() const
{
	return mSensors;
}

QMap<kitBase::robotModel::PortInfo, ServoAttachmentItem *> const &RobotItem::attachments() const
{
	return mServoAttachments;
}

void RobotItem::setPos(QPointF newPos)
{
	QGraphicsItem::setPos(newPos);
}

void RobotItem::setRotation(qreal rotation)
{
	QGraphicsItem::setRotation(rotation);
}

void RobotItem::ride(QPointF newPos, qreal rotation)
{
	const QPointF oldMarker = mapToScene(mMarkerPoint);
	setPos(newPos);
	setRotation(rotation);
	const QPointF newMarker = mapToScene(mMarkerPoint);
	QPen pen;
	pen.setColor(mRobotModel.markerColor());
	pen.setWidth(this->pen().width());
	Q_EMIT drawTrace(pen, oldMarker, newMarker);
}

void RobotItem::addSensor(const kitBase::robotModel::PortInfo &port, SensorItem *sensor)
{
	mSensors[port] = sensor;
	sensor->setParentItem(this);

	sensor->setPos(mRobotModel.configuration().position(port));
	sensor->setRotation(mRobotModel.configuration().direction(port));
	Q_EMIT sensorAdded(sensor);
}

void RobotItem::addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentItem *attachment)
{
	mServoAttachments[port] = attachment;
	attachment->setParentItem(this);
	Q_EMIT attachmentAdded(attachment);
}

void RobotItem::removeAttachment(const kitBase::robotModel::PortInfo &port)
{
	if (!mServoAttachments.contains(port) || !mServoAttachments.value(port)) {
		return;
	}

	auto *attachment = mServoAttachments.take(port);
	scene()->removeItem(attachment);
	delete attachment;
	Q_EMIT attachmentRemoved(attachment);
}

void RobotItem::removeSensor(const kitBase::robotModel::PortInfo &port)
{
	if (!mSensors.contains(port) || !mSensors.value(port)) {
		return;
	}

	auto sensor = mSensors[port];
	scene()->removeItem(sensor);
	mSensors[port] = nullptr;
	delete sensor;
	// Only pointer itself, not the pointee can be used after deletion
	Q_EMIT sensorRemoved(sensor);
}

void RobotItem::updateSensorPosition(const kitBase::robotModel::PortInfo &port)
{
	if (mSensors[port]) {
		mSensors[port]->setPos(mRobotModel.configuration().position(port));
		Q_EMIT sensorUpdated(mSensors[port]);
	}
}

void RobotItem::updateSensorRotation(const kitBase::robotModel::PortInfo &port)
{
	if (mSensors[port]) {
		mSensors[port]->setRotation(mRobotModel.configuration().direction(port));
		Q_EMIT sensorUpdated(mSensors[port]);
	}
}

void RobotItem::updateAttachmentPosition(const kitBase::robotModel::PortInfo &port)
{
	if (auto *attachment = mServoAttachments.value(port)) {
		attachment->setPos(mRobotModel.attachmentsConfiguration().position(port));
		Q_EMIT attachmentUpdated(attachment);
	}
}

void RobotItem::updateAttachmentRotation(const kitBase::robotModel::PortInfo &port)
{
	if (auto *attachment = mServoAttachments.value(port)) {
		attachment->setRotation(mRobotModel.attachmentsConfiguration().direction(port));
		Q_EMIT attachmentUpdated(attachment);
	}
}

void RobotItem::updateAttachmentState(const kitBase::robotModel::PortInfo &port)
{
	if (auto *attachment = mServoAttachments.value(port)) {
		attachment->resetToDesignState();
		Q_EMIT attachmentStateChanged(attachment);
	}
}

void RobotItem::setNeededBeep(bool isNeededBeep)
{
	mBeepItem.setVisible(isNeededBeep);
}

QVariant RobotItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
	if (change == ItemPositionHasChanged) {
		mRobotModel.setPosition(value.toPointF());
	}

	if (change == ItemRotationHasChanged) {
		mRobotModel.setRotation(value.toReal());
	}

	return RotateItem::itemChange(change, value);
}

void RobotItem::contextMenuEvent(QGraphicsSceneContextMenuEvent *event)
{
	event->ignore(); // clazy:exclude=skipped-base-method
}

void RobotItem::recoverDragStartPosition()
{
	mRobotModel.setPosition(mDragStart);
	Q_EMIT recoverRobotPosition(mDragStart);
}

RobotModel &RobotItem::robotModel()
{
	return mRobotModel;
}

void RobotItem::returnToStartPosition()
{
	mRobotModel.returnToStartMarker();
	Q_EMIT recoverRobotPosition(mRobotModel.position());

	for (auto it = mServoAttachments.cbegin(); it != mServoAttachments.cend(); ++it) {
		updateAttachmentState(it.key());
	}
}

QPolygonF RobotItem::collidingPolygon() const
{
	return mRobotModel.parameters()->collidingPolygon();
}

twoDModel::items::SolidItem::BodyType RobotItem::bodyType() const
{
	return BodyType::DYNAMIC;
}

void RobotItem::BeepItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
	Q_UNUSED(option)
	Q_UNUSED(widget)

	drawBeep(painter);
}

QRectF RobotItem::BeepItem::boundingRect() const
{
	return {0, 0, beepWavesSize, beepWavesSize};
}

void RobotItem::BeepItem::drawBeep(QPainter *painter)
{
	const QPointF center(beepWavesSize / 2, beepWavesSize / 2);

	drawBeepArcs(painter, center, 40);
	drawBeepArcs(painter, center, 50);
	drawBeepArcs(painter, center, 60);
}

void RobotItem::BeepItem::drawBeepArcs(QPainter *painter, QPointF center, qreal radius)
{
	painter->save();
	QPen pen;
	pen.setColor(Qt::red);
	pen.setWidth(3);
	painter->setPen(pen);
	const qreal diameter = radius + radius;
	QRectF rect(center.x() - radius, center.y() - radius, diameter, diameter);
	painter->drawArc(rect, 45 * 16, 90 * 16);
	painter->drawArc(rect, 225 * 16, 90 * 16);
	painter->restore();
}

void RobotItem::updateImage()
{
	mImage.loadFrom(mRobotModel.info().robotImage());
}
