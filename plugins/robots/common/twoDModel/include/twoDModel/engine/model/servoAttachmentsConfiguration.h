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

	/// Returns the default minimal control value accepted by a servo attached to the robot.
	static int defaultMinControlRange();
	/// Returns the default maximal control value accepted by a servo attached to the robot.
	static int defaultMaxControlRange();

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
	/// Attachment state in percent, on the same scale as the servo power (0 = fully open, 100 = fully closed).
	/// The value is persisted in the project file; a missing value falls back to the default state.
	qreal state(const kitBase::robotModel::PortInfo &port) const;
	/// Returns the minimal control value accepted by the servo on @a port.
	/// A missing attachment falls back to the default control range.
	int minControlRange(const kitBase::robotModel::PortInfo &port) const;
	/// Returns the maximal control value accepted by the servo on @a port.
	/// A missing attachment falls back to the default control range.
	int maxControlRange(const kitBase::robotModel::PortInfo &port) const;

	/// Adds an attachment of @a kind on @a port (or updates an existing one) using the default state.
	/// Emits attachmentAdded() for a new port.
	void addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentKind kind, QPointF position,
		qreal direction);

	/// Adds an attachment of @a kind on @a port (or updates an existing one) with the given @a state.
	/// Emits attachmentAdded() for a new port.
	void addAttachment(const kitBase::robotModel::PortInfo &port, ServoAttachmentKind kind, QPointF position,
		qreal direction, qreal state, int minControlRange, int maxControlRange);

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
	static constexpr int defaultMinControlRangeValue = 0;
	static constexpr int defaultMaxControlRangeValue = 100;

	struct AttachmentInfo {
		ServoAttachmentKind kind = ServoAttachmentKind::gripper;
		QPointF position;
		qreal direction = 0;
		qreal state = 0;
		int minControlRange = defaultMinControlRangeValue;
		int maxControlRange = defaultMaxControlRangeValue;
	};

	MetricCoordinateSystem *mMetricSystem; // Does not have ownership.
	QHash<kitBase::robotModel::PortInfo, AttachmentInfo> mAttachments;
};

}
}
