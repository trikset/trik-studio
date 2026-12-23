/* Copyright 2012-2016 CyberTech Labs Ltd.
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

#include "twoDModelScene.h"
#include <algorithm>

#include <QtCore/QUuid>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <qrkernel/settingsManager.h>
#include <qrkernel/platformInfo.h>
#include <qrutils/graphicsUtils/gridDrawer.h>
#include <qrutils/deleteLaterHelper.h>
#include <qrutils/widgets/qRealFileDialog.h>
#include <qrutils/widgets/qRealMessageBox.h>
#include <qrgui/controller/controllerInterface.h>

#include <kitBase/robotModel/robotParts/touchSensor.h>
#include <kitBase/robotModel/robotParts/colorSensor.h>
#include <kitBase/robotModel/robotParts/lightSensor.h>
#include <kitBase/robotModel/robotParts/rangeSensor.h>
#include <kitBase/robotModel/robotParts/vectorSensor.h>
#include <kitBase/robotModel/robotParts/lidarSensor.h>
#include "robotItem.h"
#include "twoDSceneItem.h"
#include "twoDModel/engine/model/model.h"
#include "twoDModel/engine/model/image.h"
#include "twoDModel/engine/model/constants.h"
#include "src/engine/view/scene/sensorItem.h"
#include "src/engine/view/scene/rangeSensorItem.h"
#include "src/engine/view/scene/lidarSensorItem.h"
#include "src/engine/view/scene/gripperItem.h"
#include "src/engine/view/scene/servoAttachmentItem.h"
#include "src/engine/items/wallItem.h"
#include "src/engine/items/skittleItem.h"
#include "src/engine/items/ballItem.h"
#include "src/engine/items/cubeItem.h"
#include "src/engine/items/curveItem.h"
#include "src/engine/items/stylusItem.h"
#include "src/engine/items/rectangleItem.h"
#include "src/engine/items/ellipseItem.h"
#include "src/engine/items/commentItem.h"
#include "src/engine/items/imageItem.h"
#include "src/engine/items/regions/regionItem.h"
#include "src/engine/items/startPosition.h"
#include <qrkernel/settingsListener.h>

#include "src/engine/commands/createWorldItemCommand.h"
#include "src/engine/commands/createWorldItemsCommand.h"
#include "src/engine/commands/removeWorldItemsCommand.h"
#include "src/engine/commands/removeSensorCommand.h"
#include "src/engine/commands/reshapeCommand.h"

using namespace twoDModel;
using namespace view;
using namespace qReal;
using namespace graphicsUtils;

TwoDModelScene::TwoDModelScene(model::Model &model, AbstractView *view, QObject *parent)
	: AbstractScene(view, parent)
	, mModel(model)
	, mDrawingAction(none)
{
	mFirstPenWidth = 6;
	mSizeEmptyRectX = 1000;
	mSizeEmptyRectY = 1000;
	setEmptyRect(-500, -500, mSizeEmptyRectX, mSizeEmptyRectY);
	setItemIndexMethod(NoIndex);
	setEmptyPenBrushItems();

	connect(&mModel.worldModel(), &model::WorldModel::wallAdded, this, &TwoDModelScene::onWallAdded);
	connect(&mModel.worldModel(), &model::WorldModel::skittleAdded, this, &TwoDModelScene::onSkittleAdded);
	connect(&mModel.worldModel(), &model::WorldModel::ballAdded, this, &TwoDModelScene::onBallAdded);
	connect(&mModel.worldModel(), &model::WorldModel::cubeAdded, this, &TwoDModelScene::onCubeAdded);
	connect(&mModel.worldModel(), &model::WorldModel::commentAdded, this, &TwoDModelScene::onAbstractItemAdded);
	connect(&mModel.worldModel(), &model::WorldModel::colorItemAdded, this, &TwoDModelScene::onColorFieldAdded);
	connect(&mModel.worldModel(), &model::WorldModel::imageItemAdded, this, &TwoDModelScene::onAbstractItemAdded);
	connect(&mModel.worldModel(), &model::WorldModel::regionItemAdded, this, &TwoDModelScene::onRegionItemAdded);
	connect(&mModel.worldModel(), &model::WorldModel::traceItemAddedOrChanged, this,
		[this](const QSharedPointer<QGraphicsPathItem> &item, bool justChanged) {
		if (!justChanged) {
			addItem(item.data());
		}
	});
	connect(&mModel.worldModel(), &model::WorldModel::itemRemoved, this, &TwoDModelScene::onItemRemoved);

	connect(&mModel, &model::Model::robotAdded, this, &TwoDModelScene::onRobotAdd);
	connect(&mModel, &model::Model::robotRemoved, this, &TwoDModelScene::onRobotRemove);
}

TwoDModelScene::~TwoDModelScene()
{
	for (auto it = mRobots.begin(); it != mRobots.end(); ++it) {
		removeItem(it.value().data());
	}

	for (auto &&x : mModel.worldModel().balls()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().cubes()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().regions()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().imageItems()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().colorFields()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().skittles()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().walls()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().trace()) {
		removeItem(x.data());
	}

	for (auto &&x : mModel.worldModel().commentItems()) {
		removeItem(x.data());
	}
}

bool TwoDModelScene::oneRobot() const
{
	return mRobots.size() == 1;
}

void TwoDModelScene::setController(ControllerInterface &controller)
{
	mController = &controller;
}

bool TwoDModelScene::worldReadOnly() const
{
	return mWorldReadOnly;
}

void TwoDModelScene::setInteractivityFlags(kitBase::ReadOnlyFlags flags)
{
	mWorldReadOnly = (flags & kitBase::ReadOnly::World) != 0;
	mRobotReadOnly = (flags & kitBase::ReadOnly::RobotPosition) != 0;
	mSensorsReadOnly = (flags & kitBase::ReadOnly::Sensors) != 0;
	mRobotSetupReadOnly = (flags & kitBase::ReadOnly::RobotSetup) != 0;

	for (auto &&item : items()) {
		if (const auto &&robotItem = dynamic_cast<RobotItem *>(item)) {
			robotItem->setEditable(!mRobotReadOnly);
		} else if (const auto &&attachmentItem = dynamic_cast<ServoAttachmentItem *>(item)) {
			attachmentItem->setEditable(!mRobotSetupReadOnly);
		} else if (const auto &&sensorItem = dynamic_cast<SensorItem *>(item)) {
			sensorItem->setEditable(!mSensorsReadOnly);
		} else if (const auto &&startPosition = dynamic_cast<items::StartPosition *>(item)) {
			startPosition->setEditable(!mRobotReadOnly);
		} else if (const auto &&region = dynamic_cast<items::RegionItem *>(item)) {
			region->setEditable(!mWorldReadOnly && mCurrentEditorMode == EditorMode::regionEditorMode);
		} else if (const auto &&worldItem = dynamic_cast<graphicsUtils::AbstractItem *>(item)) {
			worldItem->setEditable(!mWorldReadOnly);
		}
	}
}

bool TwoDModelScene::hasIntersect(const graphicsUtils::AbstractItem *item2,
	const graphicsUtils::AbstractItem *item1) const
{
	return item1->realShape().intersects(item2->realShape());
}

bool TwoDModelScene::intersectsWithRobot(const RobotItem *robot, const graphicsUtils::AbstractItem *item) const
{
	if (hasIntersect(robot, item)) {
		return true;
	}

	return std::any_of(robot->attachments().cbegin(), robot->attachments().cend(),
		[this, item](const ServoAttachmentItem *attachment) {
		return attachment != nullptr && hasIntersect(attachment, item);
	});
}

bool TwoDModelScene::isCorrectScene(const QList<QGraphicsItem *> &checkItems) const
{
	for (auto item : checkItems) {
		if (!item) {
			continue;
		} else if (auto robot = dynamic_cast<RobotItem *>(item)) {
			for (auto &&wall : mModel.worldModel().walls()) {
				if (intersectsWithRobot(robot, wall.data()))
					return false;
			}
			for (auto &&ball : mModel.worldModel().balls()) {
				if (intersectsWithRobot(robot, ball.data()))
					return false;
			}
			for (auto &&cube : mModel.worldModel().cubes()) {
				if (intersectsWithRobot(robot, cube.data()))
					return false;
			}
			for (auto &&skittle : mModel.worldModel().skittles()) {
				if (intersectsWithRobot(robot, skittle.data()))
					return false;
			}
		} else if (auto ball = dynamic_cast<items::BallItem *>(item)) {
			for (auto &&wall : mModel.worldModel().walls()) {
				if (hasIntersect(ball, wall.data()))
					return false;
			}
			for (auto &&cube : mModel.worldModel().cubes()) {
				if (hasIntersect(ball, cube.data()))
					return false;
			}
			for (auto it = mRobots.begin(); it != mRobots.end(); ++it) {
				const auto &robot = it.value();
				if (intersectsWithRobot(robot.data(), ball))
					return false;
			}
			for (auto &&skittle : mModel.worldModel().skittles()) {
				if (hasIntersect(ball, skittle.data()))
					return false;
			}
		} else if (auto skittle = dynamic_cast<const items::SkittleItem *>(item)) {
			for (auto &&wall : mModel.worldModel().walls()) {
				if (hasIntersect(skittle, wall.data()))
					return false;
			}
			for (auto &&cube : mModel.worldModel().cubes()) {
				if (hasIntersect(skittle, cube.data()))
					return false;
			}
			for (auto it = mRobots.begin(); it != mRobots.end(); ++it) {
				const auto &robot = it.value();
				if (intersectsWithRobot(robot.data(), skittle))
					return false;
			}
			for (auto &&ball : mModel.worldModel().balls()) {
				if (hasIntersect(skittle, ball.data()))
					return false;
			}
		} else if (auto cube = dynamic_cast<const items::CubeItem *>(item)) {
			for (auto &&wall : mModel.worldModel().walls()) {
				if (hasIntersect(cube, wall.data()))
					return false;
			}
			for (auto &&ball : mModel.worldModel().balls()) {
				if (hasIntersect(cube, ball.data()))
					return false;
			}
			for (auto &&skittle : mModel.worldModel().skittles()) {
				if (hasIntersect(cube, skittle.data()))
					return false;
			}
			for (auto it = mRobots.begin(); it != mRobots.end(); ++it) {
				const auto &robot = it.value();
				if (intersectsWithRobot(robot.data(), cube))
					return false;
			}
		} else if (auto wall = dynamic_cast<const items::WallItem *>(item)) {
			for (auto &&ball : mModel.worldModel().balls()) {
				if (hasIntersect(wall, ball.data()))
					return false;
			}
			for (auto &&cube : mModel.worldModel().cubes()) {
				if (hasIntersect(wall, cube.data()))
					return false;
			}
			for (auto &&skittle : mModel.worldModel().skittles()) {
				if (hasIntersect(wall, skittle.data()))
					return false;
			}
			for (auto it = mRobots.begin(); it != mRobots.end(); ++it) {
				const auto &robot = it.value();
				if (intersectsWithRobot(robot.data(), wall))
					return false;
			}
		}
	}
	return true;
}

void TwoDModelScene::onRobotAdd(model::RobotModel *robotModel)
{
	auto robotItem = QSharedPointer<RobotItem>(
		new RobotItem(&mModel.coordinateMetricSystem(), robotModel->info().robotImage(), *robotModel));

	connect(&*robotItem, &RobotItem::mousePressed, this, &TwoDModelScene::robotPressed);
	connect(&*robotItem, &RobotItem::drawTrace, &mModel.worldModel(), &model::WorldModel::appendRobotTrace);

	robotItem->setEditable(!mRobotReadOnly);

	addItem(robotItem.data());
	robotItem->robotModel().startPositionMarker()->setZValue(robotItem->zValue() - lowPrecision);
	addItem(robotItem->robotModel().startPositionMarker()); // Steal ownership
	subscribeItem(robotModel->startPositionMarker());

	mRobots.insert(robotModel, robotItem);

	auto &attachmentsConfiguration = robotModel->attachmentsConfiguration();
	connect(&attachmentsConfiguration, &model::ServoAttachmentsConfiguration::attachmentAdded, this,
		[this, robotModel](const kitBase::robotModel::PortInfo &port) { addAttachment(robotModel, port); });
	connect(&attachmentsConfiguration, &model::ServoAttachmentsConfiguration::attachmentRemoved, this,
		[this, robotModel](const kitBase::robotModel::PortInfo &port) { removeAttachment(robotModel, port); });
	for (auto const &port : attachmentsConfiguration.ports()) {
		addAttachment(robotModel, port);
	}

	Q_EMIT robotListChanged(robotItem.data());
}

void TwoDModelScene::addAttachment(model::RobotModel *robotModel, const kitBase::robotModel::PortInfo &port)
{
	auto *robotItem = robot(*robotModel);
	if (!robotItem) {
		return;
	}

	auto &attachmentsConfiguration = robotModel->attachmentsConfiguration();
	ServoAttachmentItem *attachment = nullptr;
	switch (attachmentsConfiguration.kind(port)) {
	case model::ServoAttachmentKind::gripper:
		attachment = new GripperItem(&mModel.coordinateMetricSystem(), robotModel->configuration(),
			attachmentsConfiguration, port);
		break;
	case model::ServoAttachmentKind::unknown:
		return;
	}

	attachment->setEditable(!mRobotSetupReadOnly);
	subscribeItem(attachment);
	robotItem->addAttachment(port, attachment);
}

void TwoDModelScene::removeAttachment(model::RobotModel *robotModel, const kitBase::robotModel::PortInfo &port)
{
	if (auto *robotItem = robot(*robotModel)) {
		robotItem->removeAttachment(port);
	}
}

void TwoDModelScene::onRobotRemove(model::RobotModel *robotModel)
{
	mRobots.remove(robotModel);

	Q_EMIT robotListChanged(nullptr);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void TwoDModelScene::onWallAdded(QSharedPointer<items::WallItem> wall)
{
	onAbstractItemAdded(wall);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void TwoDModelScene::onSkittleAdded(QSharedPointer<items::SkittleItem> skittle)
{
	onAbstractItemAdded(skittle);
	connect(&*skittle, &items::SkittleItem::mouseInteractionStopped, this,
		&TwoDModelScene::handleMouseInteractionWithSelectedItems);
}

void TwoDModelScene::onBallAdded(const QSharedPointer<items::BallItem> &ball)
{
	onAbstractItemAdded(ball);
	connect(&*ball, &items::BallItem::mouseInteractionStopped, this,
		&TwoDModelScene::handleMouseInteractionWithSelectedItems);
}

void TwoDModelScene::onCubeAdded(const QSharedPointer<items::CubeItem> &cube)
{
	onAbstractItemAdded(cube);
	connect(&*cube, &items::CubeItem::mouseInteractionStopped, this,
		&TwoDModelScene::handleMouseInteractionWithSelectedItems);
}

void TwoDModelScene::handleMouseInteractionWithSelectedItems()
{
	for (auto &&item : selectedItems()) {
		if (auto ball = dynamic_cast<items::BallItem *>(item)) {
			ball->saveStartPosition();
		} else if (auto skittle = dynamic_cast<items::SkittleItem *>(item)) {
			skittle->saveStartPosition();
		} else if (auto cube = dynamic_cast<items::CubeItem *>(item)) {
			cube->saveStartPosition();
		}
	}
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void TwoDModelScene::onRegionItemAdded(QSharedPointer<items::RegionItem> item)
{
	connect(&*item, &items::RegionItem::changeVisibilityWithContextMenu, this,
		[this]() { Q_EMIT mModel.modelChanged(mModel.serialize()); });
	onAbstractItemAdded(item);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void TwoDModelScene::onColorFieldAdded(QSharedPointer<items::ColorFieldItem> item)
{
	auto onColorFieldAddedLambda = [this](const items::ColorFieldItem &item, bool bindToRegion = false) {
		const auto &region = mModel.worldModel().createRegionFromItem(item, bindToRegion);
		if (!bindToRegion) {
			// When creating a region, the first step in undoing is to delete the region itself,
			// and another undo will restore the original associated ColorFieldItem
			deleteSelectedItems();
		}
		mDrawingAction = DrawingAction::region;
		registerInUndoStack(region.data());
		setNoneStatus();
		if (bindToRegion) {
			const auto regionId = region->id();
			// At the moment, deleting an object and its associated regions is two different operations,
			// and this should be fixed to allow the simultaneous restoration of an object and its associated
			// region using a single undo action instead of multiple ones.
			connect(&item, &QObject::destroyed, this,
				[this, regionId]() { deleteWithCommand(QStringList {regionId}, {}, {}); });
		}
	};

	connect(&*item, &items::ColorFieldItem::convertToRegionWithContextMenu, this,
		[onColorFieldAddedLambda](const items::ColorFieldItem &item) { onColorFieldAddedLambda(item, false); });

	connect(&*item, &items::ColorFieldItem::bindToRegionWithContextMenu, this,
		[onColorFieldAddedLambda](const items::ColorFieldItem &item) { onColorFieldAddedLambda(item, true); });

	onAbstractItemAdded(item);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void TwoDModelScene::onAbstractItemAdded(QSharedPointer<AbstractItem> item)
{
	addItem(item.data());
	subscribeItem(item.data());
	connect(&*item, &graphicsUtils::AbstractItem::deletedWithContextMenu, this,
		&TwoDModelScene::deleteSelectedItems);
	item->setEditable(!mWorldReadOnly);
	onTwoDSceneItemAdded(item);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void TwoDModelScene::onTwoDSceneItemAdded(QSharedPointer<graphicsUtils::AbstractItem> item)
{
	auto twoDSceneItem = qSharedPointerDynamicCast<view::TwoDSceneItem>(item);
	if (!twoDSceneItem) {
		return;
	}

	if (mCurrentEditorMode == EditorMode::defaultMode) {
		twoDSceneItem->switchToMode(mCurrentEditorMode);
	}

	if (!mWorldReadOnly && mCurrentEditorMode == EditorMode::regionEditorMode) {
		twoDSceneItem->switchToMode(mCurrentEditorMode);
	}

	mTwoDSceneItems.insert(twoDSceneItem->id(), twoDSceneItem);
}

void TwoDModelScene::onItemRemoved(const QSharedPointer<QGraphicsItem> &item)
{
	if (auto twoDSceneItem = qSharedPointerDynamicCast<view::TwoDSceneItem>(item)) {
		mTwoDSceneItems.remove(twoDSceneItem->id());
	}

	mGraphicsItem = nullptr;
	removeItem(item.data());
}

void TwoDModelScene::drawAxes(QPainter *painter)
{
	painter->save();

	const int arrowSize = 5;
	const QRectF visibleRect =
		views().constFirst()->mapToScene(views().constFirst()->viewport()->geometry()).boundingRect();

	QPen pen = painter->pen();
	pen.setColor(Qt::gray);
	pen.setWidth(2);
	pen.setStyle(Qt::DashLine);
	painter->setPen(pen);

	painter->drawLine(QLineF(0, visibleRect.top(), 0, visibleRect.bottom()));
	painter->drawLine(QLineF(0, visibleRect.bottom(), -arrowSize, visibleRect.bottom() - arrowSize));
	painter->drawLine(QLineF(0, visibleRect.bottom(), arrowSize, visibleRect.bottom() - arrowSize));
	painter->drawLine(QLineF(visibleRect.left(), 0, visibleRect.right(), 0));
	painter->drawLine(QLineF(visibleRect.right(), 0, visibleRect.right() - arrowSize, -arrowSize));
	painter->drawLine(QLineF(visibleRect.right(), 0, visibleRect.right() - arrowSize, arrowSize));

	painter->restore();
}

void TwoDModelScene::mousePressEvent(QGraphicsSceneMouseEvent *mouseEvent)
{
	if (mouseEvent->button() != Qt::LeftButton) {
		AbstractScene::mousePressEvent(mouseEvent);
		return;
	}

	const QPointF position = mouseEvent->scenePos();

	Q_EMIT mousePressed();

	auto initItem = [this, mouseEvent](const QSharedPointer<QGraphicsItem> &item) {
		removeMoveFlag(mouseEvent, item.data());
		// This will deselect all items
		setSelectionArea(QPainterPath());
	};

	auto initColorField = [this, &initItem](const QSharedPointer<items::ColorFieldItem> &item) {
		initItem(item);
		item->setPenBrush(penStyleItems(), penWidthItems(), penColorItems(), brushStyleItems(),
			brushColorItems());
		mModel.worldModel().addColorField(item);
	};

	for (auto &&selectedItem : selectedItems()) {
		if (auto item = dynamic_cast<AbstractItem *>(selectedItem)) {
			item->savePos();
		}
	}

	auto &metricSystem = mModel.coordinateMetricSystem();
	for (auto it = mRobots.cbegin(); it != mRobots.cend(); ++it) {
		const auto &robotItem = it.value();
		if (!robotItem->realBoundingRect().contains(position)) {
			switch (mDrawingAction) {
			case wall:
				mCurrentWall.reset(new items::WallItem(&metricSystem, position, position));
				initItem(mCurrentWall);
				mModel.worldModel().addWall(mCurrentWall);
				break;
			case skittle:
				mCurrentSkittle.reset(new items::SkittleItem(&metricSystem, position));
				initItem(mCurrentSkittle);
				mModel.worldModel().addSkittle(mCurrentSkittle);
				break;
			case ball:
				mCurrentBall.reset(new items::BallItem(&metricSystem, position));
				initItem(mCurrentBall);
				mModel.worldModel().addBall(mCurrentBall);
				break;
			case cube:
				mCurrentCube.reset(new items::CubeItem(&metricSystem, position));
				initItem(mCurrentCube);
				mModel.worldModel().addCube(mCurrentCube);
				break;
			case line:
				mCurrentLine.reset(new items::LineItem(&metricSystem, position, position));
				initColorField(mCurrentLine);
				break;
			case bezier:
				mCurrentCurve.reset(new items::CurveItem(&metricSystem, position, position));
				initColorField(mCurrentCurve);
				break;
			case stylus:
				mCurrentStylus.reset(new items::StylusItem(&metricSystem, position.x(), position.y()));
				initColorField(mCurrentStylus);
				break;
			case rectangle:
				mCurrentRectangle.reset(new items::RectangleItem(&metricSystem, position, position));
				initColorField(mCurrentRectangle);
				break;
			case ellipse:
				mCurrentEllipse.reset(new items::EllipseItem(&metricSystem, position, position));
				initColorField(mCurrentEllipse);
				break;
			case comment:
				mCurrentComment.reset(new items::CommentItem(&metricSystem, position, position));
				initItem(mCurrentComment);
				mModel.worldModel().addComment(mCurrentComment);
				break;
			default:
				break;
			}
		}
	}

	if (mDrawingAction == none) {
		forPressResize(mouseEvent);
	}

	AbstractScene::mousePressEvent(mouseEvent);
}

void TwoDModelScene::mouseMoveEvent(QGraphicsSceneMouseEvent *mouseEvent)
{
	bool needUpdate = true;
	switch (mDrawingAction) {
	case wall:
		reshapeWall(mouseEvent);
		break;
	case line:
		reshapeLine(mouseEvent);
		break;
	case bezier:
		reshapeCurve(mouseEvent);
		break;
	case stylus:
		reshapeStylus(mouseEvent);
		break;
	case rectangle:
		reshapeRectangle(mouseEvent);
		break;
	case ellipse:
		reshapeEllipse(mouseEvent);
		break;
	case comment:
		reshapeComment(mouseEvent);
		break;
	default:
		needUpdate = false;
		if (mouseEvent->buttons() & Qt::LeftButton) {
			forMoveResize(mouseEvent);
		}

		AbstractScene::mouseMoveEvent(mouseEvent);
		break;
	}

	if (needUpdate) {
		update();
	}
}

void TwoDModelScene::mouseReleaseEvent(QGraphicsSceneMouseEvent *mouseEvent)
{
	if (mouseEvent->button() != Qt::LeftButton) {
		AbstractScene::mouseReleaseEvent(mouseEvent);
		return;
	}

	Q_EMIT mouseReleased();

	// After dragging item may be null. We mustn`t select it in that case.
	QSharedPointer<AbstractItem> createdItem;
	switch (mDrawingAction) {
	case wall: {
		reshapeWall(mouseEvent);
		createdItem = mCurrentWall;
		mCurrentWall = nullptr;
		break;
	}
	case skittle: {
		createdItem = mCurrentSkittle;
		mCurrentSkittle = nullptr;
		break;
	}
	case ball: {
		createdItem = mCurrentBall;
		mCurrentBall = nullptr;
		break;
	}
	case cube: {
		createdItem = mCurrentCube;
		mCurrentCube = nullptr;
		break;
	}
	case line: {
		reshapeLine(mouseEvent);
		createdItem = mCurrentLine;
		mCurrentLine = nullptr;
		break;
	}
	case bezier: {
		reshapeCurve(mouseEvent);
		createdItem = mCurrentCurve;
		mCurrentCurve = nullptr;
		break;
	}
	case stylus: {
		reshapeStylus(mouseEvent);
		createdItem = mCurrentStylus;
		mCurrentStylus = nullptr;
		break;
	}
	case rectangle: {
		reshapeRectangle(mouseEvent);
		createdItem = mCurrentRectangle;
		mCurrentRectangle = nullptr;
		break;
	}
	case ellipse: {
		reshapeEllipse(mouseEvent);
		createdItem = mCurrentEllipse;
		mCurrentEllipse = nullptr;
		break;
	}
	case comment: {
		reshapeComment(mouseEvent);
		createdItem = mCurrentComment;
		mCurrentComment = nullptr;
		break;
	}
	default:
		break;
	}

	forReleaseResize(mouseEvent);

	if (!isCorrectScene({createdItem.data()})) {
		// Qt bug. You need to manually release item before removing
		createdItem->mouseReleaseEvent(mouseEvent);
		mModel.worldModel().removeItem(createdItem->id());
	} else {
		registerInUndoStack(createdItem.data());
	}

	if (!isCorrectScene(selectedItems())) {
		for (auto &&selectedItem : selectedItems()) {
			if (auto &&item = dynamic_cast<AbstractItem *>(selectedItem)) {
				item->restorePos();
			}
		}
	}

	for (auto &&robotItem : mRobots) {
		setSceneRect(sceneRect().united(robotItem->sceneBoundingRect()));
	}
	for (auto &&wall : mModel.worldModel().walls()) {
		setSceneRect(sceneRect().united(wall->sceneBoundingRect()));
	}
	for (auto &&ball : mModel.worldModel().balls()) {
		setSceneRect(sceneRect().united(ball->sceneBoundingRect()));
	}
	for (auto &&skittle : mModel.worldModel().skittles()) {
		setSceneRect(sceneRect().united(skittle->sceneBoundingRect()));
	}
	for (auto &&cube : mModel.worldModel().cubes()) {
		setSceneRect(sceneRect().united(cube->sceneBoundingRect()));
	}
	for (auto &&colorField : mModel.worldModel().colorFields()) {
		setSceneRect(sceneRect().united(colorField->sceneBoundingRect()));
	}

	setMoveFlag(mouseEvent);
	handleMouseInteractionWithSelectedItems();
	update();
	AbstractScene::mouseReleaseEvent(mouseEvent);
}

void TwoDModelScene::copySelectedItems()
{
	mClipboard.clear();
	for (auto &&id : parseItemsToID(selectedItems()).first) {
		mClipboard << mModel.worldModel().serializeItem(id);
	}
}

void TwoDModelScene::pasteItemsFromClipboard()
{
	for (auto &&item : selectedItems()) {
		item->setSelected(false);
	}

	QList<QDomElement> newItems;
	QStringList newIds;
	for (auto &&item : mClipboard) {
		QDomElement newItem(item);
		QString newId = QUuid::createUuid().toString();
		newItem.setAttribute("id", newId);
		newIds << newId;
		newItems << newItem;
	}
	auto command = new commands::CreateWorldItemsCommand(mModel, newItems);
	mController->execute(command);

	for (auto &&id : newIds) {
		const auto &item = findItem(id);
		item->setSelected(true);
		item->moveBy(20, 20);
		findItem(id)->savePos();
	}
}

QPair<QStringList, QList<QPair<model::RobotModel *, kitBase::robotModel::PortInfo>>> TwoDModelScene::parseItemsToID(
	const QList<QGraphicsItem *> &items)
{
	QStringList worldItems;
	QList<QPair<model::RobotModel *, kitBase::robotModel::PortInfo>> sensors;
	for (QGraphicsItem *const item : items) {
		auto *const sensor = dynamic_cast<SensorItem *>(item);
		auto *const wall = dynamic_cast<items::WallItem *>(item);
		auto *const colorField = dynamic_cast<items::ColorFieldItem *>(item);
		auto *const image = dynamic_cast<items::ImageItem *>(item);
		auto *const skittle = dynamic_cast<items::SkittleItem *>(item);
		auto *const ball = dynamic_cast<items::BallItem *>(item);
		auto *const cube = dynamic_cast<items::CubeItem *>(item);
		auto *const comment = dynamic_cast<items::CommentItem *>(item);
		auto *const region = dynamic_cast<items::RegionItem *>(item);

		if (sensor && !mSensorsReadOnly) {
			for (auto it = mRobots.cbegin(); it != mRobots.cend(); ++it) {
				const auto &robotItem = it.value();
				auto port = robotItem->sensors().key(sensor);
				if (port.isValid()) {
					sensors << qMakePair(&robotItem->robotModel(), port);
				}
			}
		} else if (wall && !mWorldReadOnly) {
			worldItems << wall->id();
		} else if (skittle && !mWorldReadOnly) {
			worldItems << skittle->id();
		} else if (ball && !mWorldReadOnly) {
			worldItems << ball->id();
		} else if (cube && !mWorldReadOnly) {
			worldItems << cube->id();
		} else if (colorField && !mWorldReadOnly) {
			worldItems << colorField->id();
		} else if (image && !mWorldReadOnly) {
			worldItems << image->id();
		} else if (comment && !mWorldReadOnly) {
			worldItems << comment->id();
		} else if (region && !mWorldReadOnly) {
			worldItems << region->id();
		}
	}
	return {worldItems, sensors};
}

void TwoDModelScene::deleteSelectedItems()
{
	auto ids = parseItemsToID(selectedItems());

	mCurrentWall = nullptr;
	mCurrentSkittle = nullptr;
	mCurrentBall = nullptr;
	mCurrentCube = nullptr;
	mCurrentLine = nullptr;
	mCurrentStylus = nullptr;
	mCurrentEllipse = nullptr;
	mCurrentRectangle = nullptr;
	mCurrentCurve = nullptr;
	mCurrentComment = nullptr;

	deleteWithCommand(ids.first, ids.second, {});
}

void TwoDModelScene::deleteWithCommand(const QStringList &worldItems,
	const QList<QPair<model::RobotModel *, kitBase::robotModel::PortInfo>> &sensors,
	const QList<qReal::commands::AbstractCommand *> &additionalCommands)
{
	const bool shouldCreateCommand = !worldItems.isEmpty() || !sensors.isEmpty();
	if (mController && shouldCreateCommand) {
		auto command = new commands::RemoveWorldItemsCommand(mModel, worldItems);
		// Appending sensors deletion commands
		for (const QPair<model::RobotModel *, kitBase::robotModel::PortInfo> &sensor : sensors) {
			command->addPostAction(new commands::RemoveSensorCommand(sensor.first->configuration(),
				sensor.first->info().robotId(), sensor.second));
		}

		for (qReal::commands::AbstractCommand *const additionalCommand : additionalCommands) {
			command->addPostAction(additionalCommand);
		}

		mController->execute(command);
	}
}

void TwoDModelScene::keyPressEvent(QKeyEvent *event)
{
	// NOLINTNEXTLINE(bugprone-branch-clone)
	if (dynamic_cast<QGraphicsTextItem *>(focusItem())) {
		QGraphicsScene::keyPressEvent(event);
	} else if ((event->matches(QKeySequence::Delete) || event->key() == Qt::Key_Backspace)
		   && !selectedItems().isEmpty()) {
		deleteSelectedItems();
	} else if (event->matches(QKeySequence::Copy)) {
		copySelectedItems();
	} else if (event->matches(QKeySequence::Cut)) {
		copySelectedItems();
		deleteSelectedItems();
	} else if (event->matches(QKeySequence::Paste)) {
		pasteItemsFromClipboard();
	} else {
		QGraphicsScene::keyPressEvent(event);
	}
}

void TwoDModelScene::setPhysicsOutlines(const QPainterPath &outlines)
{
	mPhysicsOutlines = outlines;
	update();
}

void TwoDModelScene::drawForeground(QPainter *painter, const QRectF &rect)
{
	AbstractScene::drawForeground(painter, rect);
	if (!mPhysicsOutlines.isEmpty()) {
		painter->save();
		painter->setPen(Qt::red);
		painter->setBrush(Qt::NoBrush);
		painter->drawPath(mPhysicsOutlines);
		painter->restore();
	}
}

void TwoDModelScene::drawBackground(QPainter *painter, const QRectF &rect)
{
	if (SettingsManager::value("2dShowGrid").toBool()) {
		mWidthOfGrid = SettingsManager::value("GridWidth").toReal() / 100;
		painter->setPen(QPen(Qt::black, mWidthOfGrid));
		QGraphicsScene::drawBackground(painter, rect);
		const qreal cellSize = SettingsManager::value("2dDoubleGridCellSize").toReal();
		mGridDrawer.drawGrid(painter, rect, cellSize);
		drawAxes(painter);
	}
}

void TwoDModelScene::addWall()
{
	mDrawingAction = wall;
}

void TwoDModelScene::addSkittle()
{
	mDrawingAction = skittle;
}

void TwoDModelScene::addBall()
{
	mDrawingAction = ball;
}

void TwoDModelScene::addCube()
{
	mDrawingAction = cube;
}

void TwoDModelScene::addLine()
{
	mDrawingAction = line;
}

void TwoDModelScene::addBezier()
{
	mDrawingAction = bezier;
}

void TwoDModelScene::addStylus()
{
	mDrawingAction = stylus;
}

void TwoDModelScene::addRectangle()
{
	mDrawingAction = rectangle;
}

void TwoDModelScene::addEllipse()
{
	mDrawingAction = ellipse;
}

void TwoDModelScene::addComment()
{
	mDrawingAction = comment;
}

void TwoDModelScene::addImage()
{
	// Loads world and robot models simultaneously.
	const auto loadImages = utils::QRealFileDialog::getOpenFileNames("2DSelectImage", views().constFirst(),
		tr("Select images"), qReal::PlatformInfo::invariantSettingsPath("pathToImages") + "/../fields",
		tr("Graphics (*.*)"));

	const auto gridSize = SettingsManager::value("2dDoubleGridCellSize").toReal();
	const QPointF step(gridSize, gridSize);
	QPointF topLeft = mainView()->mapToScene(0, 0).toPoint() + step;

	for (auto &&loadFileName : loadImages) {
		if (loadFileName.isEmpty()) {
			continue;
		}

		QFile imageFile(loadFileName);
		if (imageFile.size() > 5 * 1024 * 1024) {
			if (utils::QRealMessageBox::question(QApplication::focusWidget(), tr("Warning"),
				    tr("You are trying to load to big image, it may freeze execution for some time. "
				       "Continue?"))
				!= QMessageBox::Yes) {
				continue;
			}
		}

		auto newImage = QSharedPointer<model::Image>::create(loadFileName, false);
		auto size = newImage->preferedSize();
		if (size.width() == 0 || size.height() == 0) {
			utils::QRealMessageBox::question(QApplication::focusWidget(), tr("Error"),
				tr("Cannot load %1. Try another file.").arg(loadFileName),
				QMessageBox::StandardButtons(QMessageBox::Close));
			continue;
		}
		mDrawingAction = image;
		const QRectF rect(topLeft, size);
		QSharedPointer<twoDModel::items::ImageItem> result(
			new twoDModel::items::ImageItem(&mModel.coordinateMetricSystem(), newImage, rect));
		result->setMemorize(true);
		mModel.worldModel().addImageItem(result);
		registerInUndoStack(result.data());
		setNoneStatus();
		topLeft += step;
	}
}

void TwoDModelScene::setNoneStatus()
{
	mDrawingAction = none;
}

void TwoDModelScene::clearScene(bool removeRobot, Reason reason)
{
	if (reason == Reason::userAction) {
		// User pressed clear button, this action must be undone when required, so executing it with command.

		QStringList worldItemsToDelete;
		for (auto &&wall : mModel.worldModel().walls()) {
			worldItemsToDelete << wall->id();
		}

		for (auto &&skittle : mModel.worldModel().skittles()) {
			worldItemsToDelete << skittle->id();
		}

		for (auto &&ball : mModel.worldModel().balls()) {
			worldItemsToDelete << ball->id();
		}

		for (auto &&cube : mModel.worldModel().cubes()) {
			worldItemsToDelete << cube->id();
		}

		for (auto &&colorField : mModel.worldModel().colorFields()) {
			worldItemsToDelete << colorField->id();
		}

		for (auto &&region : mModel.worldModel().regions()) {
			worldItemsToDelete << region->id();
		}

		for (auto &&image : mModel.worldModel().imageItems()) {
			worldItemsToDelete << image->id();
		}

		for (auto &&comment : mModel.worldModel().commentItems()) {
			worldItemsToDelete << comment->id();
		}

		QList<QPair<model::RobotModel *, kitBase::robotModel::PortInfo>> sensorsToDelete;
		QList<qReal::commands::AbstractCommand *> additionalCommands;
		for (auto it = mRobots.cbegin(); it != mRobots.cend(); ++it) {
			const auto &robotModel = it.key();
			const auto &value = it.value();
			auto *const reshapeCommand = new commands::ReshapeCommand(*this, mModel, {value->id()});
			reshapeCommand->startTracking();
			robotModel->clear();
			reshapeCommand->stopTracking();
			additionalCommands << reshapeCommand;
			if (removeRobot) {
				const auto &keys = robot(*robotModel)->sensors().keys();
				for (auto &&port : keys) {
					sensorsToDelete << qMakePair(robotModel, port);
				}
			}
		}

		deleteWithCommand(worldItemsToDelete, sensorsToDelete, additionalCommands);

		// Clear trace action mustn`t be undone though
		mModel.worldModel().clearRobotTrace();

	} else {
		// The model is being reloaded, we can make it without undo-redo, so a bit faster

		mModel.worldModel().clear();
		const auto &robotKeys = mRobots.keys();
		for (auto &&robotModel : robotKeys) {
			robotModel->clear();
			if (removeRobot) {
				const auto &ports = configuredPorts(robotModel->info().robotId());
				for (auto &&port : ports) {
					deviceConfigurationChanged(robotModel->info().robotId(), port,
						kitBase::robotModel::DeviceInfo(), reason);
				}
			}
		}
	}
}

void TwoDModelScene::reshapeWall(QGraphicsSceneMouseEvent *event)
{
	const QPointF pos = event->scenePos();
	if (mCurrentWall) {
		mCurrentWall->setX2(pos.x());
		mCurrentWall->setY2(pos.y());
		if (SettingsManager::value("2dShowGrid").toBool()) {
			mCurrentWall->reshapeBeginWithGrid(SettingsManager::value("2dDoubleGridCellSize").toReal());
			mCurrentWall->reshapeEndWithGrid(SettingsManager::value("2dDoubleGridCellSize").toReal());
		} else {
			if (event->modifiers() & Qt::ShiftModifier) {
				mCurrentWall->reshapeRectWithShift();
			}
		}
	}
}

void TwoDModelScene::reshapeLine(QGraphicsSceneMouseEvent *event)
{
	const QPointF pos = event->scenePos();
	if (mCurrentLine) {
		mCurrentLine->setX2(pos.x());
		mCurrentLine->setY2(pos.y());
		if (event->modifiers() & Qt::ShiftModifier) {
			mCurrentLine->reshapeRectWithShift();
		}
	}
}

void TwoDModelScene::reshapeCurve(QGraphicsSceneMouseEvent *event)
{
	const QPointF pos = event->scenePos();
	if (mCurrentCurve) {
		mCurrentCurve->setX2(pos.x());
		mCurrentCurve->setY2(pos.y());
		if (event->modifiers() & Qt::ShiftModifier) {
			mCurrentCurve->reshapeRectWithShift();
		}
	}
}

void TwoDModelScene::reshapeStylus(QGraphicsSceneMouseEvent *event)
{
	const QPointF pos = event->scenePos();
	if (mCurrentStylus) {
		mCurrentStylus->addLine(pos.x(), pos.y());
	}
}

void TwoDModelScene::reshapeRectangle(QGraphicsSceneMouseEvent *event)
{
	const QPointF pos = event->scenePos();
	if (mCurrentRectangle) {
		mCurrentRectangle->setX2(pos.x());
		mCurrentRectangle->setY2(pos.y());
		if (event->modifiers() & Qt::ShiftModifier) {
			mCurrentRectangle->reshapeRectWithShift();
		}
	}
}

void TwoDModelScene::reshapeEllipse(QGraphicsSceneMouseEvent *event)
{
	const QPointF pos = event->scenePos();
	if (mCurrentEllipse) {
		mCurrentEllipse->setX2(pos.x());
		mCurrentEllipse->setY2(pos.y());
		if (event->modifiers() & Qt::ShiftModifier) {
			mCurrentEllipse->reshapeRectWithShift();
		}
	}
}

void TwoDModelScene::reshapeComment(QGraphicsSceneMouseEvent *event)
{
	if (mCurrentComment) {
		mCurrentComment->setDragState(AbstractItem::DragState::BottomRight);
		mCurrentComment->resizeItem(event);
	}
}

void TwoDModelScene::registerInUndoStack(AbstractItem *item)
{
	if (item) {
		item->setSelected(true);
		if (mDrawingAction != none && mController) {
			auto *command = new commands::CreateWorldItemCommand(mModel, item->id());
			// Command was already executed when element was drawn by user. So we should create it in redone state.
			command->setRedoEnabled(false);
			mController->execute(command);
			command->setRedoEnabled(true);
		}
	}
}

void TwoDModelScene::subscribeItem(AbstractItem *item)
{
	connect(&*item, &AbstractItem::mouseInteractionStarted, this, [=]() {
		item->savePos();
		if (mDrawingAction == none) {
			QStringList selectedIds;
			for (auto &&item : selectedItems()) {
				if (auto &&itemWithId = dynamic_cast<const AbstractItem *>(item)) {
					selectedIds << itemWithId->id();
				}
			}

			mCurrentReshapeCommand = new commands::ReshapeCommand(*this, mModel, selectedIds);
			mCurrentReshapeCommand->startTracking();
		}
	});

	connect(&*item, &AbstractItem::mouseInteractionStopped, this, [=]() {
		if (mDrawingAction == none) {
			mCurrentReshapeCommand->stopTracking();
			if (mController) {
				mCurrentReshapeCommand->setRedoEnabled(false);
				mController->execute(mCurrentReshapeCommand);
				mCurrentReshapeCommand->setRedoEnabled(true);
			}

			mCurrentReshapeCommand = nullptr;
		}
	});
}

qreal TwoDModelScene::currentZoom() const
{
	return views().isEmpty() ? 1.0 : views().constFirst()->transform().m11();
}

void TwoDModelScene::alignWalls()
{
	if (SettingsManager::value("2dShowGrid").toBool()) {
		for (auto &&wall : mModel.worldModel().walls()) {
			if (items().contains(wall.data())) {
				wall->alignTheWall(SettingsManager::value("2dDoubleGridCellSize").toReal());
			}
		}
	}
}

RobotItem *TwoDModelScene::robot(model::RobotModel &robotModel)
{
	return mRobots.value(&robotModel).data();
}

void TwoDModelScene::centerOnRobot(RobotItem *selectedItem)
{
	auto robots = mRobots.values();
	auto x = std::find(mRobots.begin(), mRobots.end(), selectedItem);
	auto robotItem = (!selectedItem || x == mRobots.end()) ? robots.first() : x.value();

	for (auto &&view : views()) {
		const QRectF viewPortRect = view->mapToScene(view->viewport()->rect()).boundingRect();
		if (!viewPortRect.contains(robotItem->sceneBoundingRect().toRect())) {
			const QRectF requiredViewPort =
				viewPortRect.translated(robotItem->scenePos() - viewPortRect.center());
			setSceneRect(itemsBoundingRect().united(requiredViewPort));
			view->centerOn(robotItem.data());
		}
	}
}

void TwoDModelScene::onEditorModeToggled(bool enable)
{
	if (!mWorldReadOnly && enable) {
		switchToEditorMode(EditorMode::regionEditorMode);
		return;
	}
	switchToEditorMode(EditorMode::defaultMode);
}

void TwoDModelScene::switchToEditorMode(EditorMode mode)
{
	mCurrentEditorMode = mode;

	for (auto &&item : mTwoDSceneItems) {
		if (const auto &itemPtr = item.toStrongRef()) {
			itemPtr->switchToMode(mode);
		}
	}
}

void TwoDModelScene::reinitSensor(RobotItem *robotItem, const kitBase::robotModel::PortInfo &port)
{
	robotItem->removeSensor(port);
	model::RobotModel &robotModel = robotItem->robotModel();

	const kitBase::robotModel::DeviceInfo &device = robotModel.configuration().type(port);
	if (device.isNull() || !device.simulated()) {
		return;
	}

	SensorItem *sensor = device.isA<kitBase::robotModel::robotParts::RangeSensor>()
	                             ? new RangeSensorItem(mModel.worldModel(), &mModel.coordinateMetricSystem(),
					       robotModel.configuration(), port,
					       robotModel.info().rangeSensorAngleAndDistance(device),
					       robotModel.info().sensorImagePath(device),
					       robotModel.info().sensorImageRect(device), &robotModel.info())
	                     : device.isA<kitBase::robotModel::robotParts::LidarSensor>()
	                             ? new LidarSensorItem(mModel.worldModel(), &mModel.coordinateMetricSystem(),
					       robotModel.configuration(), port,
					       robotModel.info().rangeSensorAngleAndDistance(device),
					       robotModel.info().sensorImagePath(device),
					       robotModel.info().sensorImageRect(device), &robotModel.info())
	                             : new SensorItem(&mModel.coordinateMetricSystem(), robotModel.configuration(),
					       port, robotModel.info().sensorImagePath(device),
					       robotModel.info().sensorImageRect(device), &robotModel.info());

	sensor->setEditable(!mSensorsReadOnly);
	subscribeItem(sensor);

	robotItem->addSensor(port, sensor);
}
