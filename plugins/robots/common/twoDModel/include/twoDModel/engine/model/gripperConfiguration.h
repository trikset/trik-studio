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

#pragma once

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtXml/QDomElement>

#include <kitBase/robotModel/portInfo.h>

#include "twoDModel/twoDModelDeclSpec.h"

namespace twoDModel {
namespace model {

class MetricCoordinateSystem;

/// Holds 2D-only gripper attachments: which servo ports host a gripper and where it is placed on the robot.
/// The robot model itself only knows motors; this object is the single source of truth for the gripper role.
class TWO_D_MODEL_EXPORT GripperConfiguration : public QObject
{
	Q_OBJECT

public:
	explicit GripperConfiguration(MetricCoordinateSystem *metricSystem, QObject *parent = nullptr);

	/// Returns true if \a port hosts a gripper.
	bool isGripper(const kitBase::robotModel::PortInfo &port) const;

	/// Returns all ports that currently host a gripper.
	QList<kitBase::robotModel::PortInfo> ports() const;

	QPointF position(const kitBase::robotModel::PortInfo &port) const;
	qreal direction(const kitBase::robotModel::PortInfo &port) const;
	/// Initial jaw state in percent, on the same scale as the servo power (0 = fully open, 100 = fully
	/// closed). It is intentionally not stored in the project file, so loaded grippers use defaultState.
	qreal state(const kitBase::robotModel::PortInfo &port) const;

	/// Default jaw state (percent, 0 = fully open, 100 = fully closed) of a newly created gripper.
	/// Half open keeps the gripper visually open but ready to close.
	static constexpr qreal defaultState = 50.0;

	/// Adds a gripper on \a port (or updates an existing one). Emits gripperAdded() for a new port.
	void addGripper(const kitBase::robotModel::PortInfo &port, QPointF position, qreal direction,
		qreal state = defaultState);

	/// Removes the gripper from \a port. Emits gripperRemoved() if there was one.
	void removeGripper(const kitBase::robotModel::PortInfo &port);

	/// Removes all grippers.
	void clear();

	void setPosition(const kitBase::robotModel::PortInfo &port, QPointF position);
	void setDirection(const kitBase::robotModel::PortInfo &port, qreal direction);

	void serialize(QDomElement &robot) const;
	void deserialize(const QDomElement &robot);

Q_SIGNALS:
	void gripperAdded(const kitBase::robotModel::PortInfo &port);
	void gripperRemoved(const kitBase::robotModel::PortInfo &port);
	void positionChanged(const kitBase::robotModel::PortInfo &port);
	void rotationChanged(const kitBase::robotModel::PortInfo &port);

private:
	struct Info {
		QPointF position;
		qreal direction = 0;
		qreal state = 0;
	};

	MetricCoordinateSystem *mMetricSystem; // Does not have ownership.
	QHash<kitBase::robotModel::PortInfo, Info> mGrippers;
};

}
}
