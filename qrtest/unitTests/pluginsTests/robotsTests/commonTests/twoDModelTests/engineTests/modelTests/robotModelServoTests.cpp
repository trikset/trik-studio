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

#include "robotModelServoTests.h"

#include <QtXml/QDomDocument>

#include <kitBase/robotModel/portInfo.h>
#include <kitBase/robotModel/robotModelInterfaceMock.h>
#include <twoDModel/engine/model/model.h>
#include <twoDModel/engine/model/robotModel.h>
#include <twoDModel/engine/model/servoAttachmentsConfiguration.h>
#include <twoDModel/robotModel/physicsEngineFactoryMock.h>
#include <twoDModel/robotModel/twoDRobotModelMock.h>

#include "src/engine/items/startPosition.h"

using namespace testing;
using namespace twoDModel::model;
using namespace qrTest;
using namespace qrTest::robotsTests::commonTwoDModelTests;

namespace {

kitBase::robotModel::PortInfo servoPort()
{
	return {"S1", kitBase::robotModel::output};
}

}

void RobotModelServoTests::SetUp()
{
	mModel.reset(new Model(new NiceMock<PhysicsEngineFactoryMock>()));
	mRobotModelInterface.reset(new NiceMock<RobotModelInterfaceMock>());
	mTwoDRobotModel.reset(new NiceMock<TwoDRobotModelMock>(*mRobotModelInterface));
	ON_CALL(*mTwoDRobotModel, robotId()).WillByDefault(Return(QStringLiteral("mockRobot")));
	mModel->addRobotModel(*mTwoDRobotModel);
	mRobot = mModel->robotModels().first();
}

void RobotModelServoTests::TearDown()
{
	mRobot = nullptr;
	for (auto &&robotModel : mModel->robotModels()) {
		delete robotModel->startPositionMarker();
	}
	mModel.reset();
	mTwoDRobotModel.reset();
	mRobotModelInterface.reset();
}

void RobotModelServoTests::deserializeAttachment(const QString &extraAttributes)
{
	QDomDocument doc;
	const auto xml = QStringLiteral("<robot id=\"mockRobot\"><attachments>"
					"<attachment port=\"%1\" kind=\"gripper\" position=\"0:0\" direction=\"0\" %2/>"
					"</attachments></robot>")
	                         .arg(servoPort().toString(), extraAttributes);
	ASSERT_TRUE(doc.setContent(xml));
	mRobot->deserialize(doc.documentElement());
}

// clazy:excludeall=returning-void-expression

TEST_F(RobotModelServoTests, addAttachmentSeedsDefaultStateAndPower)
{
	const auto port = servoPort();
	mRobot->attachmentsConfiguration().addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0);

	EXPECT_DOUBLE_EQ(mRobot->attachmentsConfiguration().state(port), 50.0);
	EXPECT_EQ(mRobot->servoPower(port), 50);
}

TEST_F(RobotModelServoTests, deserializesAttachmentStateAndSeedsServoPower)
{
	const auto port = servoPort();
	deserializeAttachment(QStringLiteral("state=\"35\" minControlRange=\"10\" maxControlRange=\"80\""));

	EXPECT_DOUBLE_EQ(mRobot->attachmentsConfiguration().state(port), 35.0);
	EXPECT_EQ(mRobot->attachmentsConfiguration().minControlRange(port), 10);
	EXPECT_EQ(mRobot->attachmentsConfiguration().maxControlRange(port), 80);
	EXPECT_EQ(mRobot->servoPower(port), 35);
}

TEST_F(RobotModelServoTests, modelDeserializeLoadsAttachmentState)
{
	const auto port = servoPort();
	QDomDocument doc;
	const auto xml = QStringLiteral(
		"<root version=\"20251219\">"
		"<settings realisticPhysics=\"false\" realisticSensors=\"false\" realisticMotors=\"false\"/>"
		"<robots><robot id=\"mockRobot\"><attachments>"
		"<attachment port=\"%1\" kind=\"gripper\" position=\"0:0\" direction=\"0\""
		" state=\"35\" minControlRange=\"10\" maxControlRange=\"80\"/>"
		"</attachments></robot></robots>"
		"</root>")
	                         .arg(port.toString());
	ASSERT_TRUE(doc.setContent(xml));

	mModel->deserialize(doc);

	EXPECT_DOUBLE_EQ(mRobot->attachmentsConfiguration().state(port), 35.0);
	EXPECT_EQ(mRobot->attachmentsConfiguration().minControlRange(port), 10);
	EXPECT_EQ(mRobot->attachmentsConfiguration().maxControlRange(port), 80);
	EXPECT_EQ(mRobot->servoPower(port), 35);
}

TEST_F(RobotModelServoTests, modelDeserializeWithoutRobotClearsAttachments)
{
	const auto port = servoPort();
	mRobot->attachmentsConfiguration().addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0);
	ASSERT_FALSE(mRobot->attachmentsConfiguration().ports().isEmpty());
	ASSERT_EQ(mRobot->servoPower(port), 50);

	QDomDocument doc;
	const auto xml = QStringLiteral(
		"<root version=\"20251219\">"
		"<settings realisticPhysics=\"false\" realisticSensors=\"false\" realisticMotors=\"false\"/>"
		"<world/>"
		"<robots/>"
		"</root>");
	ASSERT_TRUE(doc.setContent(xml));

	mModel->deserialize(doc);

	EXPECT_TRUE(mRobot->attachmentsConfiguration().ports().isEmpty());
	EXPECT_EQ(mRobot->servoPower(port), 0);
}

TEST_F(RobotModelServoTests, deserializesAttachmentWithoutStateAndRangeToDefaults)
{
	const auto port = servoPort();
	deserializeAttachment(QString());

	EXPECT_DOUBLE_EQ(mRobot->attachmentsConfiguration().state(port), 50.0);
	EXPECT_EQ(mRobot->attachmentsConfiguration().minControlRange(port),
		ServoAttachmentsConfiguration::defaultMinControlRange());
	EXPECT_EQ(mRobot->attachmentsConfiguration().maxControlRange(port),
		ServoAttachmentsConfiguration::defaultMaxControlRange());
	EXPECT_EQ(mRobot->servoPower(port), 50);
}

TEST_F(RobotModelServoTests, returnToStartRestoresDefaultDesignState)
{
	const auto port = servoPort();
	mRobot->attachmentsConfiguration().addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0);
	mRobot->setServoPower(port, 10);
	ASSERT_EQ(mRobot->servoPower(port), 10);

	mRobot->returnToStartMarker();

	EXPECT_EQ(mRobot->servoPower(port), 50);
}

TEST_F(RobotModelServoTests, returnToStartRestoresDeserializedDesignState)
{
	const auto port = servoPort();
	deserializeAttachment(QStringLiteral("state=\"35\" minControlRange=\"10\" maxControlRange=\"80\""));
	mRobot->setServoPower(port, 90);
	ASSERT_EQ(mRobot->servoPower(port), 80);

	mRobot->returnToStartMarker();

	EXPECT_EQ(mRobot->servoPower(port), 35);
}

TEST_F(RobotModelServoTests, clampsPowerToDeserializedControlRange)
{
	const auto port = servoPort();
	deserializeAttachment(QStringLiteral("state=\"35\" minControlRange=\"10\" maxControlRange=\"80\""));

	mRobot->setServoPower(port, 100);
	EXPECT_EQ(mRobot->servoPower(port), 80);

	mRobot->setServoPower(port, -50);
	EXPECT_EQ(mRobot->servoPower(port), 10);
}

TEST_F(RobotModelServoTests, serializesDefaultAttachmentWithoutControlRange)
{
	const auto port = servoPort();
	mRobot->attachmentsConfiguration().addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0);

	QDomDocument doc;
	QDomElement robots = doc.createElement("robots");
	doc.appendChild(robots);
	mRobot->serialize(robots);

	const auto attachment =
		robots.firstChildElement("robot").firstChildElement("attachments").firstChildElement("attachment");
	ASSERT_FALSE(attachment.isNull());
	EXPECT_EQ(attachment.attribute("state"), QStringLiteral("50"));
	EXPECT_FALSE(attachment.hasAttribute("minControlRange"));
	EXPECT_FALSE(attachment.hasAttribute("maxControlRange"));
}

TEST_F(RobotModelServoTests, serializesCustomControlRangeAndDeserializesBack)
{
	const auto port = servoPort();
	mRobot->attachmentsConfiguration().addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0, 35.0,
		10, 80);

	QDomDocument doc;
	QDomElement robots = doc.createElement("robots");
	doc.appendChild(robots);
	mRobot->serialize(robots);

	const auto attachment =
		robots.firstChildElement("robot").firstChildElement("attachments").firstChildElement("attachment");
	ASSERT_FALSE(attachment.isNull());
	EXPECT_EQ(attachment.attribute("state"), QStringLiteral("35"));
	EXPECT_EQ(attachment.attribute("minControlRange"), QStringLiteral("10"));
	EXPECT_EQ(attachment.attribute("maxControlRange"), QStringLiteral("80"));

	mRobot->attachmentsConfiguration().clear();
	ASSERT_EQ(mRobot->servoPower(port), 0);
	mRobot->deserialize(robots.firstChildElement("robot"));

	EXPECT_DOUBLE_EQ(mRobot->attachmentsConfiguration().state(port), 35.0);
	EXPECT_EQ(mRobot->attachmentsConfiguration().minControlRange(port), 10);
	EXPECT_EQ(mRobot->attachmentsConfiguration().maxControlRange(port), 80);
	EXPECT_EQ(mRobot->servoPower(port), 35);
}
