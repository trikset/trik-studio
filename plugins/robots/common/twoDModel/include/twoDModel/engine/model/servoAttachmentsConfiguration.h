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
/// @brief Declares the 2D-only servo attachments configuration.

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

/// Kind of a 2D attachment hosted on a servo port. Add new kinds here together with their view and physics
/// implementations.
enum class ServoAttachmentKind { gripper, unknown };

/// Holds 2D-only attachments hosted on servo ports: which port hosts an attachment of which kind and where it is
/// placed on the robot. The robot model itself only knows motors; this object is the single source of truth for
/// the attachment role.
class TWO_D_MODEL_EXPORT ServoAttachmentsConfiguration : public QObject
{
	Q_OBJECT

public:
	explicit ServoAttachmentsConfiguration(MetricCoordinateSystem *metricSystem, QObject *parent = nullptr);

	/// Returns all ports that currently host an attachment.
	QList<kitBase::robotModel::PortInfo> ports() const;

	/// Returns the port of the first attachment of @a kind, or an invalid PortInfo if there is none.
	kitBase::robotModel::PortInfo portOfKind(ServoAttachmentKind kind) const;

	/// Returns the attachment position on @a port, in scene pixels.
	QPointF position(const kitBase::robotModel::PortInfo &port) const;
	/// Returns the attachment rotation on @a port, in degrees.
	qreal direction(const kitBase::robotModel::PortInfo &port) const;
	/// Returns the kind of the attachment on @a port.
	ServoAttachmentKind kind(const kitBase::robotModel::PortInfo &port) const;
	/// Initial attachment state in percent, on the same scale as the servo power (0 = fully open, 100 = fully
	/// closed). It is intentionally not stored in the project file, so loaded attachments use defaultState.
	qreal state(const kitBase::robotModel::PortInfo &port) const;

	/// Default state (percent, 0 = fully open, 100 = fully closed) of a newly created attachment.
	/// Half open keeps the attachment visually open but ready to move.
	static constexpr qreal defaultState = 50.0;

	/// Adds an attachment of @a kind on @a port (or updates an existing one). Emits attachmentAdded() for a new port.
	void addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentKind kind, QPointF position,
		qreal direction, qreal state = defaultState);

	/// Removes the attachment from @a port. Emits attachmentRemoved() if there was one.
	void removeAttachment(const kitBase::robotModel::PortInfo &port);

	/// Removes all attachments.
	void clear();

	/// Moves the attachment on @a port and emits positionChanged() when the position actually changes.
	void setPosition(const kitBase::robotModel::PortInfo &port, QPointF position);
	/// Rotates the attachment on @a port and emits rotationChanged() when the direction actually changes.
	void setDirection(const kitBase::robotModel::PortInfo &port, qreal direction);

	/// Appends the attachment configuration to the given robot XML element.
	void serialize(QDomElement &robot) const;
	/// Restores the attachment configuration from the given robot XML element.
	void deserialize(const QDomElement &robot);

Q_SIGNALS:
	void attachmentAdded(const kitBase::robotModel::PortInfo &port);
	void attachmentRemoved(const kitBase::robotModel::PortInfo &port);
	void positionChanged(const kitBase::robotModel::PortInfo &port);
	void rotationChanged(const kitBase::robotModel::PortInfo &port);

private:
	struct AttachmentInfo {
		ServoAttachmentKind kind = ServoAttachmentKind::gripper;
		QPointF position;
		qreal direction = 0;
		qreal state = 0;
	};

	MetricCoordinateSystem *mMetricSystem; // Does not have ownership.
	QHash<kitBase::robotModel::PortInfo, AttachmentInfo> mAttachments;
};

}
}
