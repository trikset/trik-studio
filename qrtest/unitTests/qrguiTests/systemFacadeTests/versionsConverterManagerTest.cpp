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

#include <gtest/gtest.h>

#include <qrgui/systemFacade/components/versionsConverterManager.h>

using namespace qReal;

namespace {
const Id robotsEditor("RobotsMetamodel"); // clazy:exclude=non-pod-global-static
const Id otherEditor("OtherMetamodel"); // clazy:exclude=non-pod-global-static
}

TEST(VersionsConverterManagerTest, newerSaveVersionDetectsNewerSave)
{
	const QMap<Id, Version> saved {{robotsEditor, Version(2099, 1, 0)}};
	const QMap<Id, Version> installed {{robotsEditor, Version(2024, 1, 0)}};
	EXPECT_EQ(Version(2099, 1, 0), VersionsConverterManager::newerSaveVersion(saved, installed));
}

TEST(VersionsConverterManagerTest, newerSaveVersionIgnoresSameAndOlderSaves)
{
	const QMap<Id, Version> installed {{robotsEditor, Version(2024, 1, 0)}, {otherEditor, Version(3, 0, 0)}};
	const QMap<Id, Version> saved {{robotsEditor, Version(2024, 1, 0)}, {otherEditor, Version(2, 5, 0)}};
	EXPECT_FALSE(VersionsConverterManager::newerSaveVersion(saved, installed).isValid());
}

TEST(VersionsConverterManagerTest, newerSaveVersionIgnoresUnknownVersions)
{
	const QMap<Id, Version> installed {{robotsEditor, Version(2024, 1, 0)}};
	const QMap<Id, Version> savedInvalid {{robotsEditor, Version::fromString("garbage")}};
	EXPECT_FALSE(VersionsConverterManager::newerSaveVersion(savedInvalid, installed).isValid());

	const QMap<Id, Version> savedUnknownEditor {{otherEditor, Version(2099, 0, 0)}};
	EXPECT_FALSE(VersionsConverterManager::newerSaveVersion(savedUnknownEditor, installed).isValid());

	EXPECT_FALSE(VersionsConverterManager::newerSaveVersion({}, installed).isValid());
}
