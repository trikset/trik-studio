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
/// @brief Declares unit tests for servo attachments in RobotModel.

#pragma once

#include <gtest/gtest.h>
#include <QtCore/QScopedPointer>
#include <QtCore/QString>

namespace twoDModel {
namespace model {
class Model;
class RobotModel;
}
}

namespace qrTest {

class RobotModelInterfaceMock;
class TwoDRobotModelMock;

namespace robotsTests {
namespace commonTwoDModelTests {

/// Tests for attachment state seeding, deserialization and return-to-start in RobotModel.
class RobotModelServoTests : public testing::Test
{
protected:
	void SetUp() override;
	void TearDown() override;

	/// Deserializes a gripper attachment with the given attributes into mRobot.
	void deserializeAttachment(const QString &extraAttributes);

	QScopedPointer<twoDModel::model::Model> mModel;
	QScopedPointer<RobotModelInterfaceMock> mRobotModelInterface;
	QScopedPointer<TwoDRobotModelMock> mTwoDRobotModel;
	twoDModel::model::RobotModel *mRobot = nullptr;
};

}
}
}
