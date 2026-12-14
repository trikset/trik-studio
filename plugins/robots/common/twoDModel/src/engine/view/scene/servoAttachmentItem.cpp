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
/// @brief Implements the base class for 2D servo attachments.

#include "servoAttachmentItem.h"

using namespace twoDModel::view;

ServoAttachmentItem::ServoAttachmentItem(graphicsUtils::AbstractCoordinateSystem *metricSystem,
	model::SensorsConfiguration &configuration, model::ServoAttachmentsConfiguration &attachmentsConfiguration,
	const kitBase::robotModel::PortInfo &port, const QString &pathToImage, QRect imageRect)
	: SensorItem(metricSystem, configuration, port, pathToImage, imageRect)
	, mAttachmentsConfiguration(attachmentsConfiguration)
{
	setPos(attachmentsConfiguration.position(port));
	setRotation(attachmentsConfiguration.direction(port));
}

kitBase::robotModel::PortInfo ServoAttachmentItem::port() const
{
	return mPort;
}

twoDModel::model::ServoAttachmentKind ServoAttachmentItem::kind() const
{
	return mAttachmentsConfiguration.kind(mPort);
}

QVariant ServoAttachmentItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
	if (change == ItemPositionHasChanged) {
		mAttachmentsConfiguration.setPosition(mPort, value.toPointF());
	} else if (change == ItemRotationHasChanged) {
		mAttachmentsConfiguration.setDirection(mPort, value.toReal());
	}

	// Deliberately bypass SensorItem::itemChange: attachments are stored in ServoAttachmentsConfiguration,
	// not in SensorsConfiguration, so the sensor position/direction bookkeeping must not run here.
	// NOLINTNEXTLINE(bugprone-parent-virtual-call)
	return graphicsUtils::RotateItem::itemChange(change, value);
}
