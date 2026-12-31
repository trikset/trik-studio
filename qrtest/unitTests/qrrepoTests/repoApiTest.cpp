/* Copyright 2007-2015 QReal Research Group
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

#include "repoApiTest.h"

#include <QtCore/QFile>
#include <QtCore/QPointF>

#ifdef TS_USE_SYSTEM_QUAZIP
#	include <quazip5/quazip.h>
#	include <quazip5/quazipfile.h>
#else
#	include <quazip/quazip.h>
#	include <quazip/quazipfile.h>
#endif

#include <qrrepo/exceptions/qrrepoException.h>

using namespace qrTest;
using namespace qrRepo;
using namespace qReal;

// clazy:excludeall=returning-void-expression

const Id logicalElement("editor", "diagram", "element", "id"); // clazy:exclude=non-pod-global-static
const Id graphicalElement("editor", "diagram", "element", "graphicalId"); // clazy:exclude=non-pod-global-static

static void addEntryThatCannotBeDecompressed(const QString &saveFile)
{
	QuaZip zip(saveFile);
	ASSERT_TRUE(zip.open(QuaZip::mdAdd));
	QuaZipFile entry(&zip);
	QuaZipNewInfo info("tree/newerFormatEntry");
	const QByteArray reservedBlockTypeDeflateData("\xff\xff\xff\xff", 4);
	info.uncompressedSize = static_cast<quint64>(reservedBlockTypeDeflateData.size());
	ASSERT_TRUE(entry.open(QIODevice::WriteOnly, info, nullptr, 0, Z_DEFLATED, Z_DEFAULT_COMPRESSION, true));
	entry.write(reservedBlockTypeDeflateData);
	entry.close();
	zip.close();
}

void RepoApiTest::SetUp()
{
	mRepoApi = new RepoApi("test.qrs");

	mRepoApi->addChild(Id::rootId(), logicalElement);
	mRepoApi->addChild(Id::rootId(), graphicalElement, logicalElement);
}

void RepoApiTest::TearDown()
{
	delete mRepoApi;
}

TEST_F(RepoApiTest, graphicalPartPropertyTest)
{
	mRepoApi->createGraphicalPart(graphicalElement, 0);
	mRepoApi->setGraphicalPartProperty(graphicalElement, 0, "position", QPointF(10, 20));
	QPointF const position = mRepoApi->graphicalPartProperty(graphicalElement, 0, "position").toPointF();
	ASSERT_FLOAT_EQ(10.0, position.x());
	ASSERT_FLOAT_EQ(20.0, position.y());
}

TEST_F(RepoApiTest, savedMetaInformationTest)
{
	const QString saveFile = "savedMetaInformationTest.qrs";
	mRepoApi->setMetaInformation("RobotsMetamodelVersion", "2099.1.0");
	ASSERT_TRUE(mRepoApi->saveTo(saveFile));

	const QHash<QString, QVariant> metaInformation = mRepoApi->savedMetaInformation(saveFile);
	EXPECT_EQ("2099.1.0", metaInformation.value("RobotsMetamodelVersion").toString());
	QFile::remove(saveFile);
}

TEST_F(RepoApiTest, savedMetaInformationOfBadFileTest)
{
	EXPECT_TRUE(mRepoApi->savedMetaInformation("nonexistentFile.qrs").isEmpty());

	const QString corruptFile = "savedMetaInformationCorrupt.qrs";
	QFile file(corruptFile);
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write("not a save file");
	file.close();
	EXPECT_TRUE(mRepoApi->savedMetaInformation(corruptFile).isEmpty());
	QFile::remove(corruptFile);
}

TEST_F(RepoApiTest, savedMetaInformationOfUnreadableSaveTest)
{
	const QString saveFile = "savedMetaInformationUnreadable.qrs";
	mRepoApi->setMetaInformation("RobotsMetamodelVersion", "2099.1.0");
	ASSERT_TRUE(mRepoApi->saveTo(saveFile));

	ASSERT_NO_FATAL_FAILURE(addEntryThatCannotBeDecompressed(saveFile));

	EXPECT_THROW(mRepoApi->open(saveFile), QrRepoException);
	const QHash<QString, QVariant> metaInformation = mRepoApi->savedMetaInformation(saveFile);
	EXPECT_EQ("2099.1.0", metaInformation.value("RobotsMetamodelVersion").toString());
	QFile::remove(saveFile);
}
