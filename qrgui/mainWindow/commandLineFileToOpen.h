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

#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

namespace qReal {

inline QString commandLineFileToOpen(const QStringList &arguments)
{
	const auto hasExtension = [](const QString &argument, const QString &extension) {
		const QString suffix = "." + extension;
		return argument.endsWith(suffix) || argument.endsWith(suffix + "'") || argument.endsWith(suffix + "\"");
	};

	for (const QString &argument : arguments) {
		if (hasExtension(argument, "qrs")) {
			return argument;
		}
	}

	for (int i = 1; i < arguments.size(); ++i) {
		if (arguments.at(i - 1) == "--config") {
			continue;
		}

		if (hasExtension(arguments.at(i), "js") || hasExtension(arguments.at(i), "py")) {
			return arguments.at(i);
		}
	}

	return {};
}

}
