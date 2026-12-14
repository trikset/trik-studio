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
/// @brief Declares the base class for 2D servo attachments.

#pragma once

#include <QtGui/QPainterPath>

#include "sensorItem.h"
#include "twoDModel/engine/model/servoAttachmentsConfiguration.h"

namespace twoDModel {
namespace view {

/// Base class for a 2D attachment hosted on a servo port (a gripper, a kicker and so on). It keeps the
/// attachment pose in ServoAttachmentsConfiguration and leaves the kind-specific drawing and state to
/// descendants.
class ServoAttachmentItem : public SensorItem
{
	Q_OBJECT

public:
	ServoAttachmentItem(graphicsUtils::AbstractCoordinateSystem *metricSystem,
		model::SensorsConfiguration &configuration,
		model::ServoAttachmentsConfiguration &attachmentsConfiguration,
		const kitBase::robotModel::PortInfo &port, const QString &pathToImage, QRect imageRect);

	/// Port the attachment is configured on.
	kitBase::robotModel::PortInfo port() const;

	/// Kind of this attachment.
	model::ServoAttachmentKind kind() const;

	/// Footprint used for scene conflict checks at the current rendered state.
	virtual QPainterPath conflictShape() const = 0;

	/// Snaps the rendered state to the design-time servo state (used by "return to start").
	virtual void resetToDesignState() = 0;

protected:
	QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;

	model::ServoAttachmentsConfiguration &mAttachmentsConfiguration;
};

}
}
