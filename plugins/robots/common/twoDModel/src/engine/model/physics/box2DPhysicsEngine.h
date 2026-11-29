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
#pragma once

#include "physicsEngineBase.h"

#include <QtCore/QHash>

#include <box2d/box2d.h>
#include <qrutils/mathUtils/geometry.h>

#include "twoDModel/engine/model/worldModel.h"

class b2World;
class b2Body;

namespace graphicsUtils {
class AbstractItem;
}

namespace twoDModel {
namespace view {
class TwoDModelScene;
class RobotItem;
class SensorItem;
class GripperItem;
}

namespace model {
namespace physics {

/// Material id assigned to the gripper fixtures. The world friction/restitution callbacks use it to
/// make the gripper pads grip objects strongly and not bounce them away, without affecting other
/// object-object contacts.
constexpr int gripperMaterialId = 7;

namespace parts {
class Box2DRobot;
class Box2DWheel;
class Box2DItem;
}

class Box2DPhysicsEngine : public PhysicsEngineBase
{
	Q_OBJECT
public:
	Box2DPhysicsEngine(const WorldModel &worldModel, const QList<RobotModel *> &robots);
	~Box2DPhysicsEngine() override;
	QVector2D positionShift(RobotModel &robot) const override;
	qreal rotation(RobotModel &robot) const override;
	void addRobot(RobotModel *const robot) override;
	void addRobot(RobotModel *const robot, QPointF pos, qreal angle);
	void removeRobot(RobotModel *const robot) override;
	void recalculateParameters(qreal timeInterval) override;
	void wakeUp() override;
	void nextFrame() override;
	void clearForcesAndStop() override;
	bool isRobotStuck() const override;

	float pxToCm(qreal px) const;
	b2Vec2 pxToCm(QPointF posInPx) const;
	qreal cmToPx(float cm) const;
	QPointF cmToPx(const b2Vec2 posInCm) const;
	float pxToM(qreal px) const;
	qreal mToPx(float m) const;

	b2Vec2 positionToBox2D(QPointF sceneCoords) const;
	b2Vec2 positionToBox2D(float x, float y) const;
	QPointF positionToScene(b2Vec2 boxCoords) const;
	QPointF positionToScene(float x, float y) const;
	float angleToBox2D(qreal sceneAngle) const;
	qreal angleToScene(float boxAngle) const;
	qreal computeDensity(const QPolygonF &shape, qreal mass) const;
	qreal computeDensity(qreal radius, qreal mass) const;

	b2WorldId box2DWorldId();

	static inline qreal countAngle(const qreal previousAngle, const qreal currentAngle)
	{
		qreal deltaAngle = currentAngle - previousAngle;

		if (deltaAngle > mathUtils::pi) {
			deltaAngle -= 2 * mathUtils::pi;
		} else if (deltaAngle < -mathUtils::pi) {
			deltaAngle += 2 * mathUtils::pi;
		}

		return deltaAngle;
	}

public Q_SLOTS:
	void onItemDragged(graphicsUtils::AbstractItem *item);
	void onRobotStartPositionChanged(QPointF newPos, twoDModel::model::RobotModel *robot);
	void onRobotStartAngleChanged(const qreal newAngle, twoDModel::model::RobotModel *robot);
	void onMouseReleased(QPointF newPos, qreal newAngle);
	void onMousePressed();
	void onRecoverRobotPosition(QPointF pos);

protected:
	void onPixelsInCmChanged(qreal value) override;
	void itemAdded(QGraphicsItem *item) override;
	void itemRemoved(QGraphicsItem *const item) override;

private:
	bool mAlreadyConnected = false;
	bool mSyncingItemFromPhysics = false;
	void onPressedReleasedSelectedItems(bool active);

	bool itemTracked(QGraphicsItem *const item);

	twoDModel::view::TwoDModelScene *mScene {}; // Doesn't take ownership
	qreal mPixelsInCm;
	b2WorldId mWorldId {b2_nullWorldId};

	QMap<RobotModel *, parts::Box2DRobot *> mBox2DRobots; // Takes ownership on b2Body instances
	QMap<QGraphicsItem *, parts::Box2DItem *> mBox2DResizableItems; // Takes ownership on b2Body instances
	QMap<QGraphicsItem *, parts::Box2DItem *> mBox2DDynamicItems; // Doesn't take ownership
	QMap<RobotModel *, QSet<twoDModel::view::SensorItem *>> mRobotSensors; // Doesn't take ownership
	/// Per robot, maps a gripper view item (created through the sensor flow) to its concrete type.
	/// Keyed by the base item pointer so removal signals can be handled without dereferencing a
	/// deleted object.
	QMap<RobotModel *, QHash<twoDModel::view::SensorItem *, twoDModel::view::GripperItem *>> mGripperSensors;

	b2Vec2 mPrevPosition;
	float mPrevAngle;
};

}
}
}
