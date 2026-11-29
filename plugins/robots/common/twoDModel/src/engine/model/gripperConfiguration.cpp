/* Copyright 2007-2026 QReal Research Group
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

#include "twoDModel/engine/model/gripperConfiguration.h"

#include <QtCore/QStringList>

#include "twoDModel/engine/model/metricCoordinateSystem.h"

using namespace twoDModel::model;

GripperConfiguration::GripperConfiguration(MetricCoordinateSystem *metricSystem, QObject *parent)
	: QObject(parent)
	, mMetricSystem(metricSystem)
{
}

bool GripperConfiguration::isGripper(const kitBase::robotModel::PortInfo &port) const
{
	return mGrippers.contains(port);
}

QList<kitBase::robotModel::PortInfo> GripperConfiguration::ports() const
{
	return mGrippers.keys();
}

QPointF GripperConfiguration::position(const kitBase::robotModel::PortInfo &port) const
{
	return mGrippers.value(port).position;
}

qreal GripperConfiguration::direction(const kitBase::robotModel::PortInfo &port) const
{
	return mGrippers.value(port).direction;
}

qreal GripperConfiguration::state(const kitBase::robotModel::PortInfo &port) const
{
	return mGrippers.value(port).state;
}

void GripperConfiguration::addGripper(const kitBase::robotModel::PortInfo &port, QPointF position, qreal direction,
	qreal state)
{
	const bool isNew = !mGrippers.contains(port);
	Info &info = mGrippers[port];
	info.position = position;
	info.direction = direction;
	info.state = state;

	if (isNew) {
		Q_EMIT gripperAdded(port);
	}
}

void GripperConfiguration::removeGripper(const kitBase::robotModel::PortInfo &port)
{
	if (mGrippers.remove(port) > 0) {
		Q_EMIT gripperRemoved(port);
	}
}

void GripperConfiguration::clear()
{
	const auto existingPorts = mGrippers.keys();
	for (auto const &port : existingPorts) {
		removeGripper(port);
	}
}

void GripperConfiguration::setPosition(const kitBase::robotModel::PortInfo &port, QPointF position)
{
	if (mGrippers[port].position != position) {
		mGrippers[port].position = position;
		Q_EMIT positionChanged(port);
	}
}

void GripperConfiguration::setDirection(const kitBase::robotModel::PortInfo &port, qreal direction)
{
	if (mGrippers[port].direction != direction) {
		mGrippers[port].direction = direction;
		Q_EMIT rotationChanged(port);
	}
}

void GripperConfiguration::serialize(QDomElement &robot) const
{
	QDomElement grippersElem = robot.ownerDocument().createElement("grippers");
	robot.appendChild(grippersElem);

	for (auto it = mGrippers.cbegin(); it != mGrippers.cend(); ++it) {
		QDomElement gripperElem = robot.ownerDocument().createElement("gripper");
		grippersElem.appendChild(gripperElem);
		gripperElem.setAttribute("port", it.key().toString());
		if (mMetricSystem) {
			gripperElem.setAttribute("position",
				QString::number(mMetricSystem->toUnit(it.value().position.x())) + ":"
					+ QString::number(mMetricSystem->toUnit(it.value().position.y())));
		}
		gripperElem.setAttribute("direction", QString::number(it.value().direction));
		gripperElem.setAttribute("state", QString::number(it.value().state));
	}
}

void GripperConfiguration::deserialize(const QDomElement &robot)
{
	const auto existingPorts = mGrippers.keys();
	for (auto const &port : existingPorts) {
		removeGripper(port);
	}

	const QDomElement grippersElem = robot.firstChildElement("grippers");
	for (QDomElement gripperElem = grippersElem.firstChildElement("gripper"); !gripperElem.isNull();
		gripperElem = gripperElem.nextSiblingElement("gripper")) {
		const auto port = kitBase::robotModel::PortInfo::fromString(gripperElem.attribute("port"));
		if (!port.isValid()) {
			continue;
		}

		const QString positionStr = gripperElem.attribute("position", "0:0");
		const QStringList splittedStr = positionStr.split(":");
		const auto x = static_cast<qreal>(splittedStr[0].toDouble());
		const auto y = static_cast<qreal>(splittedStr[1].toDouble());
		auto position = QPointF {x, y};
		if (mMetricSystem) {
			position = mMetricSystem->toPx({x, y});
		}

		addGripper(port, position, gripperElem.attribute("direction", "0").toDouble(),
			gripperElem.attribute("state", QString::number(defaultState)).toDouble());
	}
}
