/* Copyright 2017-2018 Dmitry Mordvinov, Gleb Zakharov, CyberTech Labs Ltd.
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
#include "box2DPhysicsEngine.h"

#include <QtCore/QScopedValueRollback>
#include <QtCore/QtGlobal>

#include <box2d/box2d.h>
#include <qrkernel/settingsManager.h>
#include <qrutils/graphicsUtils/abstractItem.h>

#include "twoDModel/engine/model/robotModel.h"
#include "twoDModel/engine/model/constants.h"
#include "twoDModel/engine/model/worldModel.h"
#include "twoDModel/engine/model/twoDModelRobotParameters.h"
#include "src/engine/view/scene/twoDModelScene.h"
#include "src/engine/view/scene/robotItem.h"
#include "src/engine/view/scene/sensorItem.h"
#include "src/engine/view/scene/servoAttachmentItem.h"
#include "src/engine/items/wallItem.h"
#include "src/engine/items/skittleItem.h"
#include "src/engine/items/ballItem.h"
#include "src/engine/items/cubeItem.h"
#include "src/engine/items/startPosition.h"
#include "qrutils/mathUtils/math.h"
#include "parts/box2DWheel.h"
#include "parts/box2DRobot.h"
#include "parts/box2DGripper.h"
#include "parts/box2DItem.h"

using namespace twoDModel::model::physics;
using namespace parts;
using namespace mathUtils;

constexpr auto scaleFactor = 0.1f;

Box2DPhysicsEngine::Box2DPhysicsEngine(const WorldModel &worldModel, const QList<RobotModel *> &robots)
	: PhysicsEngineBase(worldModel, robots)
	, mPixelsInCm(scaleFactor * worldModel.pixelsInCm())
	, mPrevPosition(b2Vec2 {0, 0})
	, mPrevAngle(0)
{
	b2WorldDef worldDef = b2DefaultWorldDef();
	worldDef.gravity = b2Vec2 {0, 0};

	// Contact resolution. The Box2D default contactSpeed (3 m/s) is lower than the fast-closing jaw
	// tip speed, so the solver cannot push an object out fast enough and the jaw eats into it. Only
	// this speed cap is raised; stiffness and damping stay at the Box2D defaults.
	constexpr auto contactSpeed = 10.0f;
	worldDef.contactSpeed = contactSpeed;

	mWorldId = b2CreateWorld(&worldDef);
	connect(&worldModel, &model::WorldModel::wallAdded, this,
		[this](const QSharedPointer<QGraphicsItem> &i) { itemAdded(i.data()); });
	connect(&worldModel, &model::WorldModel::skittleAdded, this,
		[this](const QSharedPointer<QGraphicsItem> &i) { itemAdded(i.data()); });
	connect(&worldModel, &model::WorldModel::ballAdded, this,
		[this](const QSharedPointer<QGraphicsItem> &i) { itemAdded(i.data()); });
	connect(&worldModel, &model::WorldModel::cubeAdded, this,
		[this](const QSharedPointer<QGraphicsItem> &i) { itemAdded(i.data()); });
	connect(&worldModel, &model::WorldModel::itemRemoved, this,
		[this](const QSharedPointer<QGraphicsItem> &i) { itemRemoved(i.data()); });
	constexpr qreal restitutionThreshold = 0.05f;
	b2World_SetRestitutionThreshold(mWorldId, restitutionThreshold);

	// Gripper contacts ignore the other surface's restitution: no bounce.
	b2World_SetRestitutionCallback(mWorldId,
		[](float restitutionA, int materialA, float restitutionB, int materialB) {
		if (materialA == gripperMaterialId || materialB == gripperMaterialId) {
			return gripperContactRestitution;
		}
		return b2MaxFloat(restitutionA, restitutionB);
	});
}

Box2DPhysicsEngine::~Box2DPhysicsEngine()
{
	qDeleteAll(mBox2DRobots);
	qDeleteAll(mBox2DResizableItems);
	b2DestroyWorld(mWorldId);
	mWorldId = b2_nullWorldId;
}

QVector2D Box2DPhysicsEngine::positionShift(model::RobotModel &robot) const
{
	if (!mBox2DRobots.contains(&robot)) {
		return {};
	}
	return QVector2D(positionToScene(b2Body_GetPosition(mBox2DRobots[&robot]->getBodyId()) - mPrevPosition));
}

qreal Box2DPhysicsEngine::rotation(model::RobotModel &robot) const
{
	if (!mBox2DRobots.contains(&robot)) {
		return 0;
	}

	auto currentAngle = b2Rot_GetAngle(b2Body_GetRotation(mBox2DRobots[&robot]->getBodyId()));
	const auto angle = countAngle(mPrevAngle, currentAngle);
	return angleToScene(static_cast<float>(angle));
}

void Box2DPhysicsEngine::onPressedReleasedSelectedItems(bool active)
{
	for (auto &&item : mScene->selectedItems()) {
		Box2DItem *bItem = mBox2DDynamicItems.value(item, nullptr);
		if (bItem) {
			if (active) {
				b2Body_Enable(bItem->getBodyId());
			} else {
				b2Body_Disable(bItem->getBodyId());
			}
		}
	}
}

bool Box2DPhysicsEngine::itemTracked(QGraphicsItem *const item)
{
	return mBox2DResizableItems.contains(item) || mBox2DDynamicItems.contains(item);
}

void Box2DPhysicsEngine::addRobot(model::RobotModel *const robot)
{
	addRobot(robot, robot->robotCenter(), robot->rotation());
	PhysicsEngineBase::addRobot(robot);
	auto it = mBox2DRobots.constFind(robot);
	if (it == mBox2DRobots.constEnd()) {
		return;
	}
	auto bodyId = it.value()->getBodyId();
	mPrevPosition = b2Body_GetPosition(bodyId);
	mPrevAngle = b2Rot_GetAngle(b2Body_GetRotation(bodyId));

	if (!mAlreadyConnected) {
		connect(robot, &model::RobotModel::positionChanged, this, [&](QPointF newPos) {
			onRobotStartPositionChanged(newPos, qobject_cast<model::RobotModel *>(sender()));
		});

		connect(robot, &model::RobotModel::rotationChanged, this, [&](const qreal newAngle) {
			onRobotStartAngleChanged(newAngle, qobject_cast<model::RobotModel *>(sender()));
		});

		QTimer::singleShot(10, this, [this, robot]() {
			mScene = qobject_cast<view::TwoDModelScene *>(robot->startPositionMarker()->scene());
			auto *robotItem = mScene->robot(*robot);

			connect(robotItem, &view::RobotItem::mouseInteractionStopped, this, [this, robot]() {
				view::RobotItem *rItem = mScene->robot(*robot);
				if (rItem != nullptr) {
					onMouseReleased(rItem->pos(), rItem->rotation());
				}
			});

			connect(robotItem, &view::RobotItem::mouseInteractionStarted, this,
				&Box2DPhysicsEngine::onMousePressed);

			connect(robotItem, &view::RobotItem::recoverRobotPosition, this,
				&Box2DPhysicsEngine::onRecoverRobotPosition);

			const auto connectChild = [this, robot, robotItem](auto signal, auto handler) {
				connect(robotItem, signal, this, [this, robot, handler](auto *item) {
					const auto it = mBox2DRobots.constFind(robot);
					if (it != mBox2DRobots.constEnd()) {
						handler(it.value(), item);
					}
				});
			};

			connectChild(&view::RobotItem::sensorAdded,
				[this, robot](parts::Box2DRobot *box2dRobot, view::SensorItem *sensor) {
				mRobotSensors[robot].insert(sensor);
				box2dRobot->addSensor(sensor);
			});
			connectChild(&view::RobotItem::sensorRemoved,
				[this, robot](parts::Box2DRobot *box2dRobot, view::SensorItem *sensor) {
				mRobotSensors[robot].remove(sensor);
				box2dRobot->removeSensor(sensor);
			});
			connectChild(&view::RobotItem::sensorUpdated,
				[](parts::Box2DRobot *box2dRobot, view::SensorItem *sensor) {
				box2dRobot->reinitSensor(sensor);
			});
			connectChild(&view::RobotItem::attachmentAdded,
				[this, robot](parts::Box2DRobot *box2dRobot, view::ServoAttachmentItem *attachment) {
				if (parts::Box2DGripper *gripper = box2dRobot->addAttachment(attachment)) {
					mRobotAttachments[robot][attachment] = gripper;
				}
			});
			connectChild(&view::RobotItem::attachmentRemoved,
				[this, robot](parts::Box2DRobot *box2dRobot, view::ServoAttachmentItem *attachment) {
				mRobotAttachments[robot].remove(attachment);
				box2dRobot->removeAttachment(attachment);
			});
			connectChild(&view::RobotItem::attachmentUpdated,
				[](parts::Box2DRobot *box2dRobot, view::ServoAttachmentItem *attachment) {
				box2dRobot->reinitAttachment(attachment);
			});
			connectChild(&view::RobotItem::attachmentStateChanged,
				[](parts::Box2DRobot *box2dRobot, view::ServoAttachmentItem *attachment) {
				box2dRobot->resetAttachmentState(attachment);
			});

			connect(robot, &model::RobotModel::deserialized, this, [this](QPointF newPos, qreal newAngle) {
				addRobot(qobject_cast<model::RobotModel *>(sender()));
				Box2DPhysicsEngine::onMouseReleased(newPos, newAngle);
			});
		});
		mAlreadyConnected = true;
	}
}

void Box2DPhysicsEngine::addRobot(model::RobotModel *const robot, QPointF pos, qreal angle)
{
	if (mBox2DRobots.contains(robot)) {
		removeRobot(robot);
	}

	mBox2DRobots[robot] = new Box2DRobot(this, robot, positionToBox2D(pos), angleToBox2D(angle));
}

void Box2DPhysicsEngine::onRobotStartPositionChanged(QPointF newPos, model::RobotModel *robot)
{
	if (!mBox2DRobots.contains(robot)) {
		return;
	}

	QPointF robotCenter(robot->parameters()->size().width() / 2, robot->parameters()->size().height() / 2);
	mBox2DRobots[robot]->moveToPoint(positionToBox2D(newPos + robotCenter));
}

void Box2DPhysicsEngine::onRobotStartAngleChanged(const qreal newAngle, model::RobotModel *robot)
{
	if (!mBox2DRobots.contains(robot)) {
		return;
	}

	mBox2DRobots[robot]->setRotation(angleToBox2D(newAngle));
}

void Box2DPhysicsEngine::onMouseReleased(QPointF newPos, qreal newAngle)
{
	Box2DRobot *robot = mBox2DRobots.first();

	robot->finishStopping();
	onRobotStartPositionChanged(newPos, robot->getRobotModel());
	onRobotStartAngleChanged(newAngle, robot->getRobotModel());

	onPressedReleasedSelectedItems(true);
}

void Box2DPhysicsEngine::onMousePressed()
{
	for (auto &&robot : mBox2DRobots) {
		robot->startStopping();
	}

	onPressedReleasedSelectedItems(false);
}

void Box2DPhysicsEngine::onRecoverRobotPosition(QPointF pos)
{
	clearForcesAndStop();
	mBox2DRobots.first()->stop();

	if (!mBox2DRobots.isEmpty()) {
		if (auto &&firstRobot = mBox2DRobots.firstKey()) {
			if (auto &&spm = firstRobot->startPositionMarker()) {
				onMouseReleased(pos, spm->rotation());
			}
		}
	}
}

void Box2DPhysicsEngine::removeRobot(model::RobotModel *const robot)
{
	PhysicsEngineBase::removeRobot(robot);
	mRobotSensors.remove(robot);
	mRobotAttachments.remove(robot);
	if (mBox2DRobots.contains(robot)) {
		delete mBox2DRobots[robot];
	}
	mBox2DRobots.remove(robot);
}

const QMap<twoDModel::view::ServoAttachmentItem *, parts::Box2DGripper *> *Box2DPhysicsEngine::attachmentsFor(
	RobotModel *robot) const
{
	const auto it = mRobotAttachments.constFind(robot);
	return it == mRobotAttachments.constEnd() ? nullptr : &it.value();
}

void Box2DPhysicsEngine::prepareAttachments(RobotModel *robot, qreal secondsInterval)
{
	const auto *attachments = attachmentsFor(robot);
	if (!attachments) {
		return;
	}

	for (auto it = attachments->cbegin(); it != attachments->cend(); ++it) {
		it.value()->prepareStep(secondsInterval, robot->servoPower(it.key()->port()));
	}
}

void Box2DPhysicsEngine::synchronizeAttachments(RobotModel *robot, float substepSeconds)
{
	const auto *attachments = attachmentsFor(robot);
	if (!attachments) {
		return;
	}

	for (auto it = attachments->cbegin(); it != attachments->cend(); ++it) {
		it.value()->synchronizeSubstep(substepSeconds);
	}
}

void Box2DPhysicsEngine::readbackAttachments(RobotModel *robot)
{
	const auto *attachments = attachmentsFor(robot);
	if (!attachments) {
		return;
	}

	for (auto it = attachments->cbegin(); it != attachments->cend(); ++it) {
		it.value()->readback();
	}
}

bool Box2DPhysicsEngine::hasAttachments(RobotModel *robot) const
{
	const auto *attachments = attachmentsFor(robot);
	return attachments && !attachments->isEmpty();
}

void Box2DPhysicsEngine::recalculateParameters(qreal timeInterval)
{
	constexpr int subStepCount = 10;

	model::RobotModel *const robot = mRobots.first();
	if (!mBox2DRobots[robot]) {
		return;
	}

	const auto rBodyId = mBox2DRobots[robot]->getBodyId();
	const auto secondsInterval = timeInterval / 1000.0f;

	if (mBox2DRobots[robot]->isStopping()) {
		mBox2DRobots[robot]->stop();
	} else {
		// sAdpt is the speed adaptation coefficient for physics engines
		constexpr int sAdpt = 10;
		const auto speed1 = pxToM(wheelLinearSpeed(*robot, robot->leftWheel())) / secondsInterval * sAdpt;
		const auto speed2 = pxToM(wheelLinearSpeed(*robot, robot->rightWheel())) / secondsInterval * sAdpt;

		if (qAbs(speed1) + qAbs(speed2) < FLT_EPSILON) {
			mBox2DRobots[robot]->stop();
		} else {
			mBox2DRobots[robot]->keepConstantSpeed(static_cast<float>(speed1), static_cast<float>(speed2));
		}
	}

	mPrevPosition = b2Body_GetPosition(rBodyId);
	mPrevAngle = b2Rot_GetAngle(b2Body_GetRotation(rBodyId));

	prepareAttachments(robot, secondsInterval);

	// The attachment constraint is a velocity projection, so it has to be applied between solver steps
	// (Box2D offers no per-substep hook). When an attachment is present, or advanced physics is explicitly
	// enabled, split the tick into several b2World_Step calls and project before each. Otherwise step the
	// physics once, which is the cheap legacy behaviour.
	const bool advancedPhysics = qReal::SettingsManager::value("2dAdvancedPhysics", false).toBool();
	constexpr int outerStepCount = 5;
	if ((hasAttachments(robot) || advancedPhysics) && outerStepCount > 1) {
		const auto subStepsPerCall = qMax(1, subStepCount / outerStepCount);
		const auto outerSeconds = static_cast<float>(secondsInterval) / outerStepCount;
		const auto subStepSeconds = outerSeconds / subStepsPerCall;
		for (int i = 0; i < outerStepCount; ++i) {
			synchronizeAttachments(robot, subStepSeconds);
			b2World_Step(mWorldId, outerSeconds, subStepsPerCall);
		}
	} else {
		b2World_Step(mWorldId, static_cast<float>(secondsInterval), subStepCount);
	}

	readbackAttachments(robot);

	static volatile auto sThisFlagHelpsToAvoidClangError = true;
	if ("If you want debug BOX2D, fix this expression to be false" && sThisFlagHelpsToAvoidClangError) {
		return;
	}

	QPainterPath path;
	for (auto it = mBox2DDynamicItems.cbegin(); it != mBox2DDynamicItems.cend(); ++it) {
		const auto item = it.key();
		if (auto solidItem = dynamic_cast<items::SolidItem *>(item)) {
			QPolygonF localCollidingPolygon = solidItem->collidingPolygon();
			const auto value = it.value();
			qreal lsceneAngle = angleToScene(value->getRotation());
			QMatrix m;
			m.rotate(lsceneAngle);

			QPointF firstP = localCollidingPolygon.at(0);
			localCollidingPolygon.translate(-firstP.x(), -firstP.y());

			QPainterPath lpath;
			lpath.addPolygon(localCollidingPolygon);
			QPainterPath lpathTR = m.map(lpath);
			lpathTR.translate(firstP.x(), firstP.y());

			path.addPath(lpathTR);
		}
	}

	auto bodyId = mBox2DRobots[robot]->getBodyId();
	auto angle = b2Rot_GetAngle(b2Body_GetRotation(bodyId));
	auto position = b2Body_GetPosition(bodyId);

	qreal angleRobot = angleToScene(angle);
	QPointF posRobot = positionToScene(position);
	auto *rect1 = new QGraphicsRectItem(-25, -25, 60, 50);
	auto *rect2 = new QGraphicsRectItem(-10, -6, 20, 10);
	auto *rect3 = new QGraphicsRectItem(-10, -6, 20, 10);

	rect1->setTransformOriginPoint(0, 0);
	rect1->setRotation(angleRobot);
	rect1->setPos(posRobot);
	rect2->setTransformOriginPoint(0, 0);

	auto wheelBodyId = mBox2DRobots[robot]->getWheelAt(0)->getBodyId();
	auto wheelBodyAngle = b2Rot_GetAngle(b2Body_GetRotation(wheelBodyId));
	auto wheelBodyPosition = b2Body_GetPosition(wheelBodyId);

	auto wheel1BodyId = mBox2DRobots[robot]->getWheelAt(1)->getBodyId();
	auto wheel1BodyAngle = b2Rot_GetAngle(b2Body_GetRotation(wheel1BodyId));
	auto wheel1BodyPosition = b2Body_GetPosition(wheel1BodyId);

	rect2->setRotation(angleToScene(wheelBodyAngle));
	rect2->setPos(positionToScene(wheelBodyPosition));
	rect3->setTransformOriginPoint(0, 0);
	rect3->setRotation(angleToScene(wheel1BodyAngle));
	rect3->setPos(positionToScene(wheel1BodyPosition));
	mScene->addItem(rect1);
	mScene->addItem(rect2);
	mScene->addItem(rect3);
	QTimer::singleShot(20, this, [this, rect1, rect2, rect3]() {
		for (auto &&rect : {rect1, rect2, rect3}) {
			mScene->removeItem(rect);
			delete rect;
		}
	});

	//		 uncomment it for watching mutual position of robot and wheels (polygon form)
	//		path.addPolygon(mBox2DRobots[robot]->getDebuggingPolygon());
	//		path.addPolygon(mBox2DRobots[robot]->getWheelAt(0)->mDebuggingDrawPolygon);
	//		path.addPolygon(mBox2DRobots[robot]->getWheelAt(1)->mDebuggingDrawPolygon);

	const auto &sensors = mBox2DRobots[robot]->getSensors();
	for (auto &&sensor : sensors) {
		const b2Vec2 position = b2Body_GetPosition(sensor.second->getBodyId());
		QPointF scenePos = positionToScene(position);
		path.addEllipse(scenePos, 10, 10);
	}

	static QGraphicsPathItem *debugPathBox2D = nullptr;
	if (debugPathBox2D) {
		mScene->removeItem(debugPathBox2D);
		delete debugPathBox2D;
	}
	debugPathBox2D = new QGraphicsPathItem(path);
	debugPathBox2D->setBrush(Qt::blue);
	debugPathBox2D->setPen(QPen(QColor(Qt::red)));
	debugPathBox2D->setZValue(101);
	mScene->addItem(debugPathBox2D);
	mScene->update();
}

void Box2DPhysicsEngine::wakeUp()
{
	for (auto &&robot : mBox2DRobots) {
		onRobotStartPositionChanged(robot->getRobotModel()->position(), robot->getRobotModel());
		onRobotStartAngleChanged(robot->getRobotModel()->rotation(), robot->getRobotModel());
	}
}

void Box2DPhysicsEngine::nextFrame()
{
	for (auto it = mBox2DDynamicItems.cbegin(); it != mBox2DDynamicItems.cend(); ++it) {
		auto *item = it.key();
		auto isEnabled = b2Body_IsEnabled(mBox2DDynamicItems[item]->getBodyId());
		if (isEnabled && mBox2DDynamicItems[item]->angleOrPositionChanged()) {
			// Moving the item emits positionChanged, and the engine is subscribed to it (onItemDragged).
			// Without this guard the physics would be overwritten from the old graphics pose (rotation
			// would freeze), but unlike QSignalBlocker we keep the signal for all other listeners.
			QScopedValueRollback<bool> guard(mSyncingItemFromPhysics, true);
			QPointF scenePos = positionToScene(mBox2DDynamicItems[item]->getPosition());
			item->setPos(scenePos - item->boundingRect().center());
			item->setRotation(angleToScene(mBox2DDynamicItems[item]->getRotation()));
		}
	}

	// Attachments are read back from the physics each tick, but the view follows them once per frame.
	for (const auto &attachments : mRobotAttachments) {
		for (parts::Box2DGripper *attachment : attachments) {
			attachment->updateViewItem();
		}
	}
}

void Box2DPhysicsEngine::clearForcesAndStop()
{
	for (auto &&item : mBox2DDynamicItems) {
		b2BodyId bodyId = item->getBodyId();
		b2Body_SetLinearVelocity(bodyId, {0, 0});
		b2Body_SetAngularVelocity(bodyId, 0);
	}
}

bool Box2DPhysicsEngine::isRobotStuck() const
{
	return false;
}

void Box2DPhysicsEngine::onPixelsInCmChanged(qreal value)
{
	mPixelsInCm = value;
}

void Box2DPhysicsEngine::itemAdded(QGraphicsItem *item)
{
	if (auto abstractItem = dynamic_cast<graphicsUtils::AbstractItem *>(item)) {
		auto onItemDraggedLambda = [&] {
			onItemDragged(qobject_cast<graphicsUtils::AbstractItem *>(sender()));
		};

		connect(abstractItem, &graphicsUtils::AbstractItem::x1Changed, this, onItemDraggedLambda);
		connect(abstractItem, &graphicsUtils::AbstractItem::x2Changed, this, onItemDraggedLambda);
		connect(abstractItem, &graphicsUtils::AbstractItem::y1Changed, this, onItemDraggedLambda);
		connect(abstractItem, &graphicsUtils::AbstractItem::y2Changed, this, onItemDraggedLambda);
		connect(abstractItem, &graphicsUtils::AbstractItem::positionChanged, this, onItemDraggedLambda);

		connect(abstractItem, &graphicsUtils::AbstractItem::mouseInteractionStarted, this,
			[=]() { onPressedReleasedSelectedItems(false); });

		connect(abstractItem, &graphicsUtils::AbstractItem::mouseInteractionStopped, this,
			[=]() { onPressedReleasedSelectedItems(true); });

		onItemDragged(abstractItem);
	}
}

void Box2DPhysicsEngine::onItemDragged(graphicsUtils::AbstractItem *item)
{
	if (mSyncingItemFromPhysics) {
		return;
	}

	// for items, that allows resizing/growing/reshaping, we should recreate box2d object
	if (auto wallItem = qobject_cast<items::WallItem *>(item)) {
		itemRemoved(item);
		QPolygonF collidingPolygon = wallItem->collidingPolygon();
		if (collidingPolygon.boundingRect().isEmpty() || collidingPolygon.size() < 3) {
			return;
		}

		const auto pos = positionToBox2D(collidingPolygon.boundingRect().center());
		auto *box2dItem = new Box2DItem(this, wallItem, pos, angleToBox2D(item->rotation()));
		mBox2DResizableItems[item] = box2dItem;
		return;
	} else if (auto solidItem = dynamic_cast<items::SolidItem *>(item)) { // clazy:exclude=unneeded-cast
		QPolygonF collidingPolygon = solidItem->collidingPolygon();
		if (itemTracked(item)) {
			if (solidItem->bodyType() == items::SolidItem::BodyType::DYNAMIC) {
				auto *bItem = mBox2DDynamicItems[item];
				qreal localRotation = item->rotation();
				item->setRotation(0);
				QPointF localScenePos = item->scenePos();
				item->setRotation(localRotation);
				QRectF localBoundingRect = item->boundingRect();
				QPointF localCenter = localBoundingRect.center();
				bItem->setRotation(0);
				bItem->moveToPosition(positionToBox2D(localScenePos + localCenter));
				bItem->setRotation(angleToBox2D(localRotation));
			}
		} else {
			const auto pos = positionToBox2D(collidingPolygon.boundingRect().center());
			auto *box2dItem = new Box2DItem(this, solidItem, pos, angleToBox2D(item->rotation()));
			mBox2DResizableItems[item] = box2dItem;
			if (solidItem->bodyType() == items::SolidItem::BodyType::DYNAMIC) {
				mBox2DDynamicItems[item] = box2dItem;
			}
		}
	} else {
		/* Nothing */
	}
}

void Box2DPhysicsEngine::itemRemoved(QGraphicsItem *const item)
{
	delete mBox2DResizableItems.value(item);
	mBox2DResizableItems.remove(item);
	mBox2DDynamicItems.remove(item);
}

b2WorldId Box2DPhysicsEngine::box2DWorldId()
{
	return mWorldId;
}

float Box2DPhysicsEngine::pxToCm(qreal px) const
{
	return static_cast<float>(px / mPixelsInCm);
}

b2Vec2 Box2DPhysicsEngine::pxToCm(QPointF posInPx) const
{
	return b2Vec2 {pxToCm(posInPx.x()), pxToCm(posInPx.y())};
}

qreal Box2DPhysicsEngine::cmToPx(float cm) const
{
	return static_cast<qreal>(cm * static_cast<float>(mPixelsInCm));
}

QPointF Box2DPhysicsEngine::cmToPx(const b2Vec2 posInCm) const
{
	return {cmToPx(posInCm.x), cmToPx(posInCm.y)};
}

b2Vec2 Box2DPhysicsEngine::positionToBox2D(QPointF sceneCoords) const
{
	return positionToBox2D(static_cast<float>(sceneCoords.x()), static_cast<float>(sceneCoords.y()));
}

b2Vec2 Box2DPhysicsEngine::positionToBox2D(float x, float y) const
{
	QPointF invertedCoords = QPointF(x, -y);
	return 0.01f * pxToCm(invertedCoords);
}

QPointF Box2DPhysicsEngine::positionToScene(b2Vec2 boxCoords) const
{
	return positionToScene(boxCoords.x, boxCoords.y);
}

QPointF Box2DPhysicsEngine::positionToScene(float x, float y) const
{
	auto invertedCoords = b2Vec2 {x, -y};
	return cmToPx(100.0f * invertedCoords);
}

float Box2DPhysicsEngine::angleToBox2D(qreal sceneAngle) const
{
	return static_cast<float>(-sceneAngle * mathUtils::pi / 180);
}

qreal Box2DPhysicsEngine::angleToScene(float boxAngle) const
{
	return -boxAngle / mathUtils::pi * 180;
}

float Box2DPhysicsEngine::pxToM(qreal px) const
{
	return pxToCm(px) / 100.0f;
}

qreal Box2DPhysicsEngine::mToPx(float m) const
{
	return cmToPx(100.0f * m);
}

qreal Box2DPhysicsEngine::computeDensity(const QPolygonF &shape, qreal mass) const
{
	return mass / pxToM(pxToM(mathUtils::Geometry::square(shape)));
}

qreal Box2DPhysicsEngine::computeDensity(qreal radius, qreal mass) const
{
	return mass / pxToM(pxToM(mathUtils::pi * radius * radius));
}
