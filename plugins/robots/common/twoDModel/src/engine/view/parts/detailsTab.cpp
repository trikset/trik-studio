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

#include "detailsTab.h"

#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QComboBox>

using namespace twoDModel::view;

DetailsTab::DetailsTab(QWidget *parent)
	: QTreeWidget(parent)
	, mDisplayRoot(new QTreeWidgetItem(this))
	, mDevicesRoot(new QTreeWidgetItem(this))
	, mMotorsRoot(new QTreeWidgetItem(this))
	, mGripperRoot(new QTreeWidgetItem(this))
	, mPhysicsRoot(new QTreeWidgetItem(this))
	, mParamsRoot(new QTreeWidgetItem(this))
	, mMetricRoot(new QTreeWidgetItem(this))
	, mDisplayItem(new QTreeWidgetItem(mDisplayRoot))
	, mDevicesItem(new QTreeWidgetItem(mDevicesRoot))
	, mMotorsItem(new QTreeWidgetItem(mMotorsRoot))
	, mGripperItem(new QTreeWidgetItem(mGripperRoot))
	, mPhysicsItem(new QTreeWidgetItem(mPhysicsRoot))
	, mParamsItem(new QTreeWidgetItem(mParamsRoot))
	, mMetricItem(new QTreeWidgetItem(mMetricRoot))
{
	initItem(mDisplayRoot, tr("Display"), true);
	initItem(mDevicesRoot, tr("Ports configuration"), true);
	initItem(mMotorsRoot, tr("Motors"), false);
	initItem(mGripperRoot, tr("Gripper"), false);
	initItem(mPhysicsRoot, tr("Physics"), false);
	initItem(mParamsRoot, tr("Model parameters"), false);
	initItem(mMetricRoot, tr("Metric system"), false);
	// A workaround so that there is a visible indentation between
	// the last child widget to be expanded and the end of the visible area
	auto *emptyRoot = new QTreeWidgetItem(this);
	emptyRoot->setFlags(Qt::NoItemFlags);
	emptyRoot->setSizeHint(0, QSize(0, 20));
}

DetailsTab::~DetailsTab() = default;

void DetailsTab::initItem(QTreeWidgetItem *item, const QString &text, bool expanded)
{
	auto *const widget = new QWidget(this);
	auto *const layout = new QVBoxLayout(widget);
	auto *const label = new QLabel(text, widget);
	layout->addStretch();
	layout->addWidget(label);
	layout->addStretch();
	setItemWidget(item, 0, widget);
	item->setSizeHint(0, QSize(100, 50));
	item->setExpanded(expanded);
}

void DetailsTab::setDisplay(QWidget *widget)
{
	mDisplay = widget;
	mDisplayRoot->setHidden(widget == nullptr);
	setItemWidget(mDisplayItem, 0, widget);
}

void DetailsTab::setDevicesConfigurer(QWidget *widget)
{
	mDevices = widget;
	setItemWidget(mDevicesItem, 0, widget);
	mDevices->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
}

void DetailsTab::setMotorsConfigurer(QWidget *widget)
{
	mMotors = widget;
	setItemWidget(mMotorsItem, 0, widget);
}

void DetailsTab::setGripperConfigurer(QWidget *widget)
{
	mGripper = widget;
	setItemWidget(mGripperItem, 0, widget);
}

void DetailsTab::setPhysicsSettings(QWidget *widget)
{
	mPhysics = widget;
	setItemWidget(mPhysicsItem, 0, widget);
}

void DetailsTab::setParamsSettings(QWidget *widget)
{
	mParams = widget;
	setItemWidget(mParamsItem, 0, widget);
}

void DetailsTab::setMetricSettings(QWidget *widget)
{
	mMetric = widget;
	setItemWidget(mMetricItem, 0, widget);
}

void DetailsTab::setDevicesSectionsVisible(bool visible)
{
	mDevicesRoot->setHidden(!visible);
}

void DetailsTab::setMotorsSectionsVisible(bool visible)
{
	mMotorsRoot->setHidden(!visible);
}

void DetailsTab::setGripperSectionsVisible(bool visible)
{
	mGripperRoot->setHidden(!visible);
}

void DetailsTab::setMetricSectionsVisible(bool visible)
{
	mMetricRoot->setHidden(!visible);
}

void DetailsTab::setPhysicsSectionsVisible(bool visible)
{
	mPhysicsRoot->setHidden(!visible);
}
