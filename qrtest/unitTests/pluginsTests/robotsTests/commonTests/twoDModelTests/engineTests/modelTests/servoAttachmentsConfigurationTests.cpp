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

#include "servoAttachmentsConfigurationTests.h"

#include <QtXml/QDomDocument>

#include <kitBase/robotModel/portInfo.h>

#include "twoDModel/engine/model/metricCoordinateSystem.h"
#include "twoDModel/engine/model/servoAttachmentsConfiguration.h"

using namespace testing;
using namespace twoDModel::model;
using namespace qrTest::robotsTests::commonTwoDModelTests;

namespace {

kitBase::robotModel::PortInfo servoPort()
{
	return {"S1", kitBase::robotModel::output};
}

QDomElement attachmentElement(const QDomElement &robot)
{
	return robot.firstChildElement("attachments").firstChildElement("attachment");
}

}

void ServoAttachmentsConfigurationTests::SetUp()
{
	mMetricSystem.reset(new MetricCoordinateSystem(nullptr));
	mConfiguration.reset(new ServoAttachmentsConfiguration(mMetricSystem.data()));
}

void ServoAttachmentsConfigurationTests::TearDown()
{
	mConfiguration.reset();
	mMetricSystem.reset();
}

void ServoAttachmentsConfigurationTests::deserializeAttachment(const QString &attachmentXml)
{
	QDomDocument doc;
	ASSERT_TRUE(doc.setContent(QStringLiteral("<robot><attachments>%1</attachments></robot>").arg(attachmentXml)));
	mConfiguration->deserialize(doc.documentElement());
}

// clazy:excludeall=returning-void-expression

TEST_F(ServoAttachmentsConfigurationTests, addAttachmentUsesDefaultStateAndControlRange)
{
	const auto port = servoPort();
	mConfiguration->addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0);

	EXPECT_DOUBLE_EQ(mConfiguration->state(port), 50.0);
	EXPECT_EQ(mConfiguration->minControlRange(port), ServoAttachmentsConfiguration::defaultMinControlRange());
	EXPECT_EQ(mConfiguration->maxControlRange(port), ServoAttachmentsConfiguration::defaultMaxControlRange());
}

TEST_F(ServoAttachmentsConfigurationTests, serializesDefaultAttachmentWithoutControlRange)
{
	const auto port = servoPort();
	mConfiguration->addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0);

	QDomDocument doc;
	QDomElement robot = doc.createElement("robot");
	doc.appendChild(robot);
	mConfiguration->serialize(robot);

	const auto attachment = attachmentElement(robot);
	ASSERT_FALSE(attachment.isNull());
	EXPECT_EQ(attachment.attribute("state"), QStringLiteral("50"));
	EXPECT_FALSE(attachment.hasAttribute("minControlRange"));
	EXPECT_FALSE(attachment.hasAttribute("maxControlRange"));
}

TEST_F(ServoAttachmentsConfigurationTests, serializesCustomControlRangeAndRoundTrips)
{
	const auto port = servoPort();
	mConfiguration->addAttachment(port, ServoAttachmentKind::gripper, QPointF(10, 20), 0, 35.0, 10, 80);

	QDomDocument doc;
	QDomElement robot = doc.createElement("robot");
	doc.appendChild(robot);
	mConfiguration->serialize(robot);

	const auto attachment = attachmentElement(robot);
	ASSERT_FALSE(attachment.isNull());
	EXPECT_EQ(attachment.attribute("state"), QStringLiteral("35"));
	EXPECT_EQ(attachment.attribute("minControlRange"), QStringLiteral("10"));
	EXPECT_EQ(attachment.attribute("maxControlRange"), QStringLiteral("80"));

	ServoAttachmentsConfiguration restored(mMetricSystem.data());
	restored.deserialize(doc.documentElement());
	EXPECT_DOUBLE_EQ(restored.state(port), 35.0);
	EXPECT_EQ(restored.minControlRange(port), 10);
	EXPECT_EQ(restored.maxControlRange(port), 80);
}

TEST_F(ServoAttachmentsConfigurationTests, deserializesMissingValuesToDefaults)
{
	const auto port = servoPort();
	deserializeAttachment(
		QStringLiteral("<attachment port=\"%1\" kind=\"gripper\" position=\"0:0\" direction=\"0\"/>")
			.arg(port.toString()));

	EXPECT_DOUBLE_EQ(mConfiguration->state(port), 50.0);
	EXPECT_EQ(mConfiguration->minControlRange(port), ServoAttachmentsConfiguration::defaultMinControlRange());
	EXPECT_EQ(mConfiguration->maxControlRange(port), ServoAttachmentsConfiguration::defaultMaxControlRange());
}

TEST_F(ServoAttachmentsConfigurationTests, deserializesExplicitValues)
{
	const auto port = servoPort();
	deserializeAttachment(QStringLiteral("<attachment port=\"%1\" kind=\"gripper\" position=\"0:0\" direction=\"0\""
					     " state=\"35\" minControlRange=\"10\" maxControlRange=\"80\"/>")
			.arg(port.toString()));

	EXPECT_DOUBLE_EQ(mConfiguration->state(port), 35.0);
	EXPECT_EQ(mConfiguration->minControlRange(port), 10);
	EXPECT_EQ(mConfiguration->maxControlRange(port), 80);
}
