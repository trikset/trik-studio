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
#include "src/engine/view/scene/gripperItem.h"
#include "src/engine/items/wallItem.h"
#include "src/engine/items/skittleItem.h"
#include "src/engine/items/ballItem.h"
#include "src/engine/items/cubeItem.h"
#include "src/engine/items/startPosition.h"
#include "qrutils/mathUtils/math.h"
#include "parts/box2DWheel.h"
#include "parts/box2DRobot.h"
#include "parts/box2DItem.h"

using namespace twoDModel::model::physics;
using namespace parts;
using namespace mathUtils;

constexpr auto scaleFactor = 0.1f;

namespace {

/// Contacts involving the gripper material are non-bouncy regardless of the other surface's material.
/// The friction is not overridden here: it is mixed from the gripper item's own friction and the
/// other body's, exactly like every other pair of objects.
constexpr float gripperContactRestitution = 0.0f;

}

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
	constexpr float contactSpeed = 10.0f;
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

			connect(mScene->robot(*robot), &view::RobotItem::mouseInteractionStopped, this, [=]() {
				view::RobotItem *rItem = mScene->robot(*robot);
				if (rItem != nullptr) {
					onMouseReleased(rItem->pos(), rItem->rotation());
				}
			});

			connect(mScene->robot(*robot), &view::RobotItem::mouseInteractionStarted, this,
				&Box2DPhysicsEngine::onMousePressed);

			connect(mScene->robot(*robot), &view::RobotItem::recoverRobotPosition, this,
				&Box2DPhysicsEngine::onRecoverRobotPosition);

			connect(mScene->robot(*robot), &view::RobotItem::sensorAdded, this,
				[&](twoDModel::view::SensorItem *sensor) {
				auto rItem = qobject_cast<view::RobotItem *>(sender());
				auto model = &rItem->robotModel();
				if (auto *gripper = dynamic_cast<view::GripperItem *>(sensor)) {
					// A gripper is created through the same sensor configuration flow but is handled
					// by the dedicated gripper physics, not as a sensor.
					mGripperSensors[model].insert(sensor, gripper);
					auto robotIt = mBox2DRobots.constFind(model);
					if (robotIt != mBox2DRobots.constEnd()) {
						robotIt.value()->addGripper(gripper);
					}
					return;
				}
				mRobotSensors[model].insert(sensor);
				auto it = mBox2DRobots.constFind(model);
				if (it != mBox2DRobots.constEnd()) {
					it.value()->addSensor(sensor);
				}
			});
			connect(mScene->robot(*robot), &view::RobotItem::sensorRemoved, this,
				[&](twoDModel::view::SensorItem *sensor) {
				auto rItem = qobject_cast<view::RobotItem *>(sender());
				auto model = &rItem->robotModel();
				auto gripperIt = mGripperSensors.find(model);
				if (gripperIt != mGripperSensors.end() && gripperIt->contains(sensor)) {
					const auto gripper = gripperIt->take(sensor);
					auto it = mBox2DRobots.constFind(model);
					if (it != mBox2DRobots.constEnd()) {
						it.value()->removeGripper(gripper);
					}
					return;
				}
				mRobotSensors[model].remove(sensor);
				auto it = mBox2DRobots.constFind(model);
				if (it != mBox2DRobots.constEnd()) {
					it.value()->removeSensor(sensor);
				}
			});
			connect(mScene->robot(*robot), &view::RobotItem::sensorUpdated, this,
				[&](twoDModel::view::SensorItem *sensor) {
				auto rItem = qobject_cast<view::RobotItem *>(sender());
				auto model = &rItem->robotModel();
				auto it = mBox2DRobots.constFind(model);
				if (it != mBox2DRobots.constEnd()) {
					it.value()->reinitSensor(sensor);
				}
			});
			connect(mScene->robot(*robot), &view::RobotItem::gripperUpdated, this,
				[&](twoDModel::view::SensorItem *gripper) {
				auto rItem = qobject_cast<view::RobotItem *>(sender());
				auto model = &rItem->robotModel();
				auto it = mBox2DRobots.constFind(model);
				if (it != mBox2DRobots.constEnd()) {
					if (auto *gripperItem = dynamic_cast<view::GripperItem *>(gripper)) {
						it.value()->reinitGripper(gripperItem);
					}
				}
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
	if (mBox2DRobots.contains(robot)) {
		delete mBox2DRobots[robot];
	}
	mRobotSensors.remove(robot);
	mGripperSensors.remove(robot);
	mBox2DRobots.remove(robot);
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

	mBox2DRobots[robot]->prepareGrippers(secondsInterval);

	// The gear-type jaw synchronization is a velocity projection, so it has to be applied between
	// solver steps (Box2D offers no per-substep hook). When a gripper is present, or advanced physics
	// is explicitly enabled, split the tick into several b2World_Step calls and project the jaws
	// before each. Otherwise step the physics once, which is the cheap legacy behaviour.
	const bool advancedPhysics = qReal::SettingsManager::value("2dAdvancedPhysics", false).toBool();
	constexpr int outerStepCount = 5;
	if ((mBox2DRobots[robot]->hasGrippers() || advancedPhysics) && outerStepCount > 1) {
		const auto subStepsPerCall = qMax(1, subStepCount / outerStepCount);
		const auto outerSeconds = static_cast<float>(secondsInterval) / outerStepCount;
		const auto subStepSeconds = outerSeconds / subStepsPerCall;
		for (int i = 0; i < outerStepCount; ++i) {
			mBox2DRobots[robot]->synchronizeGrippers(subStepSeconds);
			b2World_Step(mWorldId, outerSeconds, subStepsPerCall);
		}
	} else {
		b2World_Step(mWorldId, static_cast<float>(secondsInterval), subStepCount);
	}

	mBox2DRobots[robot]->readbackGrippers();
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

	// Gripper jaws are kinematic and are not synced like solid items above, so push their angles read
	// back from physics into their view items once per frame.
	for (parts::Box2DRobot *robot : mBox2DRobots) {
		if (robot) {
			robot->syncGripperItems();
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
