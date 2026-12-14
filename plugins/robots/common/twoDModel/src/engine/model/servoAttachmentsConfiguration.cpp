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
/// @brief Implements the 2D-only servo attachments configuration.

#include "twoDModel/engine/model/servoAttachmentsConfiguration.h"

#include <QtCore/QStringList>

#include "twoDModel/engine/model/metricCoordinateSystem.h"

using namespace twoDModel::model;

namespace {

/// Default state of a newly created attachment: half open keeps it visually open but ready to move.
constexpr qreal defaultState = 50.0;

QString kindToString(ServoAttachmentKind kind)
{
	switch (kind) {
	case ServoAttachmentKind::gripper:
		return QStringLiteral("gripper");
	case ServoAttachmentKind::unknown:
		return QStringLiteral("unknown");
	}

	return QStringLiteral("unknown");
}

ServoAttachmentKind kindFromString(const QString &kind)
{
	if (kind == QStringLiteral("gripper")) {
		return ServoAttachmentKind::gripper;
	}

	return ServoAttachmentKind::unknown;
}

}

ServoAttachmentsConfiguration::ServoAttachmentsConfiguration(MetricCoordinateSystem *metricSystem, QObject *parent)
	: QObject(parent)
	, mMetricSystem(metricSystem)
{
}

int ServoAttachmentsConfiguration::defaultMinControlRange()
{
	return defaultMinControlRangeValue;
}

int ServoAttachmentsConfiguration::defaultMaxControlRange()
{
	return defaultMaxControlRangeValue;
}

QList<kitBase::robotModel::PortInfo> ServoAttachmentsConfiguration::ports() const
{
	return mAttachments.keys();
}

kitBase::robotModel::PortInfo ServoAttachmentsConfiguration::portOfKind(ServoAttachmentKind kind) const
{
	for (auto it = mAttachments.cbegin(); it != mAttachments.cend(); ++it) {
		if (it.value().kind == kind) {
			return it.key();
		}
	}

	return {};
}

QPointF ServoAttachmentsConfiguration::position(const kitBase::robotModel::PortInfo &port) const
{
	return mAttachments.value(port).position;
}

qreal ServoAttachmentsConfiguration::direction(const kitBase::robotModel::PortInfo &port) const
{
	return mAttachments.value(port).direction;
}

ServoAttachmentKind ServoAttachmentsConfiguration::kind(const kitBase::robotModel::PortInfo &port) const
{
	return mAttachments.value(port).kind;
}

qreal ServoAttachmentsConfiguration::state(const kitBase::robotModel::PortInfo &port) const
{
	return mAttachments.value(port).state;
}

int ServoAttachmentsConfiguration::minControlRange(const kitBase::robotModel::PortInfo &port) const
{
	return mAttachments.value(port).minControlRange;
}

int ServoAttachmentsConfiguration::maxControlRange(const kitBase::robotModel::PortInfo &port) const
{
	return mAttachments.value(port).maxControlRange;
}

void ServoAttachmentsConfiguration::addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentKind kind,
	QPointF position, qreal direction)
{
	addAttachment(port, kind, position, direction, defaultState, defaultMinControlRangeValue,
		defaultMaxControlRangeValue);
}

void ServoAttachmentsConfiguration::addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentKind kind,
	QPointF position, qreal direction, qreal state, int minControlRange, int maxControlRange)
{
	const auto isNew = !mAttachments.contains(port);
	auto &info = mAttachments[port];
	info.kind = kind;
	info.position = position;
	info.direction = direction;
	info.state = state;
	info.minControlRange = minControlRange;
	info.maxControlRange = maxControlRange;

	if (isNew) {
		Q_EMIT attachmentAdded(port);
	}
}

void ServoAttachmentsConfiguration::removeAttachment(const kitBase::robotModel::PortInfo &port)
{
	if (mAttachments.remove(port) > 0) {
		Q_EMIT attachmentRemoved(port);
	}
}

void ServoAttachmentsConfiguration::clear()
{
	const auto existingPorts = mAttachments.keys();
	for (auto const &port : existingPorts) {
		removeAttachment(port);
	}
}

void ServoAttachmentsConfiguration::setPosition(const kitBase::robotModel::PortInfo &port, QPointF position)
{
	const auto it = mAttachments.find(port);
	if (it == mAttachments.end() || it->position == position) {
		return;
	}

	it->position = position;
	Q_EMIT positionChanged(port);
}

void ServoAttachmentsConfiguration::setDirection(const kitBase::robotModel::PortInfo &port, qreal direction)
{
	const auto it = mAttachments.find(port);
	if (it == mAttachments.end() || it->direction == direction) {
		return;
	}

	it->direction = direction;
	Q_EMIT rotationChanged(port);
}

void ServoAttachmentsConfiguration::serialize(QDomElement &robot) const
{
	QDomElement attachmentsElem = robot.ownerDocument().createElement("attachments");
	robot.appendChild(attachmentsElem);

	for (auto it = mAttachments.cbegin(); it != mAttachments.cend(); ++it) {
		QDomElement attachmentElem = robot.ownerDocument().createElement("attachment");
		attachmentsElem.appendChild(attachmentElem);
		attachmentElem.setAttribute("port", it.key().toString());
		attachmentElem.setAttribute("kind", kindToString(it.value().kind));
		if (mMetricSystem) {
			attachmentElem.setAttribute("position",
				QString::number(mMetricSystem->toUnit(it.value().position.x())) + ":"
					+ QString::number(mMetricSystem->toUnit(it.value().position.y())));
		}
		attachmentElem.setAttribute("direction", QString::number(it.value().direction));
		attachmentElem.setAttribute("state", QString::number(it.value().state));
		if (it.value().minControlRange != defaultMinControlRangeValue) {
			attachmentElem.setAttribute("minControlRange", QString::number(it.value().minControlRange));
		}
		if (it.value().maxControlRange != defaultMaxControlRangeValue) {
			attachmentElem.setAttribute("maxControlRange", QString::number(it.value().maxControlRange));
		}
	}
}

void ServoAttachmentsConfiguration::deserialize(const QDomElement &robot)
{
	const auto existingPorts = mAttachments.keys();
	for (auto const &port : existingPorts) {
		removeAttachment(port);
	}

	const auto attachmentsElem = robot.firstChildElement("attachments");
	for (auto attachmentElem = attachmentsElem.firstChildElement("attachment"); !attachmentElem.isNull();
		attachmentElem = attachmentElem.nextSiblingElement("attachment")) {
		const auto port = kitBase::robotModel::PortInfo::fromString(attachmentElem.attribute("port"));
		if (!port.isValid()) {
			continue;
		}

		const auto kind = kindFromString(attachmentElem.attribute("kind"));
		if (kind == ServoAttachmentKind::unknown) {
			continue;
		}

		const auto &positionStr = attachmentElem.attribute("position", "0:0");
		const auto splittedStr = positionStr.split(":");
		const auto x = static_cast<qreal>(splittedStr[0].toDouble());
		const auto y = static_cast<qreal>(splittedStr[1].toDouble());
		auto position = QPointF {x, y};
		if (mMetricSystem) {
			position = mMetricSystem->toPx({x, y});
		}

		bool stateIsValid = false;
		const auto state = attachmentElem.attribute("state").toDouble(&stateIsValid);
		const auto minControlRange =
			attachmentElem.attribute("minControlRange", QString::number(defaultMinControlRangeValue))
				.toInt();
		const auto maxControlRange =
			attachmentElem.attribute("maxControlRange", QString::number(defaultMaxControlRangeValue))
				.toInt();
		addAttachment(port, kind, position, attachmentElem.attribute("direction", "0").toDouble(),
			stateIsValid ? state : defaultState, minControlRange, maxControlRange);
	}
}
