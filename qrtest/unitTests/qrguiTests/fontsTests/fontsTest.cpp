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

#include "fontsTest.h"

#include <QtCore/QStringList>
#include <QtGui/QFontDatabase>

#include <qrkernel/settingsManager.h>
#include <qrgui/brandManager/fonts.h>

using namespace qReal;

namespace {

const QStringList &fontSettingsKeys()
{
	static const QStringList keys = {
		QStringLiteral("Fonts/SceneLabels/Families"),
		QStringLiteral("Fonts/SceneLabels/Font"),
		QStringLiteral("Fonts/CodeEditor/Families"),
		QStringLiteral("Fonts/CodeEditor/Font"),
		QStringLiteral("Fonts/StartPage/Families"),
		QStringLiteral("Fonts/StartPage/Font"),
	};
	return keys;
}

}

void FontsTest::SetUp()
{
	for (const auto &key : fontSettingsKeys()) {
		mOldValues.insert(key, SettingsManager::value(key));
	}
}

void FontsTest::TearDown()
{
	for (auto it = mOldValues.cbegin(); it != mOldValues.cend(); ++it) {
		SettingsManager::setValue(it.key(), it.value());
	}
}

TEST_F(FontsTest, commaSeparatedFamiliesAreNormalized)
{
	SettingsManager::setValue(QStringLiteral("Fonts/SceneLabels/Families"), QStringLiteral("FamilyA,FamilyB"));
	const Fonts fonts;
	const auto fromString = fonts.font(FontRole::SceneLabels).families();

	SettingsManager::setValue(QStringLiteral("Fonts/SceneLabels/Families"), QStringList {"FamilyA", "FamilyB"});
	const auto fromList = fonts.font(FontRole::SceneLabels).families();

	EXPECT_EQ(fromString, fromList);
	EXPECT_TRUE(fromString.contains(QStringLiteral("FamilyA")));
	EXPECT_TRUE(fromString.contains(QStringLiteral("FamilyB")));
}

TEST_F(FontsTest, systemFamilyIsAppended)
{
	SettingsManager::setValue(QStringLiteral("Fonts/SceneLabels/Families"), QStringList {"NoSuchFamily"});
	const Fonts fonts;
	const auto families = fonts.font(FontRole::SceneLabels).families();
	const auto systemFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();

	EXPECT_TRUE(families.contains(QStringLiteral("NoSuchFamily")));
	if (!systemFamily.isEmpty()) {
		EXPECT_TRUE(families.contains(systemFamily));
	}
}

TEST_F(FontsTest, configuredFamiliesKeepOrderBeforeSystemFallback)
{
	SettingsManager::setValue(QStringLiteral("Fonts/SceneLabels/Families"),
		QStringList {"FirstFamily", "SecondFamily"});
	const Fonts fonts;
	const auto families = fonts.font(FontRole::SceneLabels).families();
	const auto first = families.indexOf(QStringLiteral("FirstFamily"));
	const auto second = families.indexOf(QStringLiteral("SecondFamily"));

	EXPECT_NE(first, -1);
	EXPECT_NE(second, -1);
	EXPECT_LT(first, second);

	const auto systemFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
	if (!systemFamily.isEmpty() && systemFamily != QStringLiteral("FirstFamily")
		&& systemFamily != QStringLiteral("SecondFamily")) {
		EXPECT_GT(families.indexOf(systemFamily), second);
	}
}

TEST_F(FontsTest, startPageUsesGeneralSystemFamily)
{
	SettingsManager::setValue(QStringLiteral("Fonts/StartPage/Families"), QStringList {});
	const Fonts fonts;
	const auto families = fonts.font(FontRole::StartPage).families();
	const auto systemFamily = QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();

	if (!systemFamily.isEmpty()) {
		EXPECT_TRUE(families.contains(systemFamily));
	}
}

TEST_F(FontsTest, emptyFamiliesUseSystemFamily)
{
	SettingsManager::setValue(QStringLiteral("Fonts/SceneLabels/Families"), QStringList {});
	const Fonts fonts;
	const auto families = fonts.font(FontRole::SceneLabels).families();
	const auto systemFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();

	if (!systemFamily.isEmpty()) {
		EXPECT_TRUE(families.contains(systemFamily));
	}
}

TEST_F(FontsTest, setUserFontStoresFamilyAndAttributes)
{
	const Fonts fonts;
	QFont font(QStringLiteral("TestFamily"), 13);
	font.setBold(true);

	fonts.setUserFont(FontRole::SceneLabels, font);

	EXPECT_EQ(SettingsManager::value(QStringLiteral("Fonts/SceneLabels/Families")).toStringList(),
		QStringList {QStringLiteral("TestFamily")});

	const auto attributes =
		SettingsManager::value(QStringLiteral("Fonts/SceneLabels/Font")).toStringList().join(',');
	QFont parsed;
	ASSERT_TRUE(parsed.fromString(QStringLiteral("TestFamily,") + attributes));
	EXPECT_EQ(parsed.pointSize(), 13);
	EXPECT_TRUE(parsed.bold());
}
