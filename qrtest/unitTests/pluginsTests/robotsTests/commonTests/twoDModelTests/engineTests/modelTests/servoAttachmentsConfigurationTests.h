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
/// @brief Declares unit tests for the servo attachments configuration.

#pragma once

#include <gtest/gtest.h>
#include <QtCore/QScopedPointer>
#include <QtCore/QString>

namespace twoDModel {
namespace model {
class MetricCoordinateSystem;
class ServoAttachmentsConfiguration;
}
}

namespace qrTest {
namespace robotsTests {
namespace commonTwoDModelTests {

/// Tests for ServoAttachmentsConfiguration defaults, serialization and deserialization.
class ServoAttachmentsConfigurationTests : public testing::Test
{
protected:
	void SetUp() override;
	void TearDown() override;

	/// Deserializes an @a attachmentXml element placed under an empty robot element.
	void deserializeAttachment(const QString &attachmentXml);

	QScopedPointer<twoDModel::model::MetricCoordinateSystem> mMetricSystem;
	QScopedPointer<twoDModel::model::ServoAttachmentsConfiguration> mConfiguration;
};

}
}
}
