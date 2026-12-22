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

#include "twoDModel/engine/model/model.h"
#include "twoDModel/engine/model/metricCoordinateSystem.h"
#include "twoDModel/engine/model/twoDModelRobotParameters.h"
#include <qrkernel/settingsManager.h>
#include <qrutils/xmlUtils.h>
#include <qrgui/plugins/toolPluginInterface/usedInterfaces/errorReporterInterface.h>
#include <qrgui/plugins/toolPluginInterface/usedInterfaces/logicalModelAssistInterface.h>
#include <kitBase/interpreterControlInterface.h>

#include "src/engine/constraints/constraintsChecker.h"
#include "src/engine/templates/templateParserApi.h"
#include "src/robotModel/nullTwoDRobotModel.h"
#include "src/engine/items/startPosition.h"
#include "physics/physicsEngineFactory.h"
#include "physics/simplePhysicsEngine.h"
#include "physics/box2DPhysicsEngine.h"

using namespace twoDModel::model;

static auto XML_VERSION = "20251219";

Model::Model(physics::PhysicsEngineFactory *engineFactory, QObject *parent)
	: QObject(parent)
	, mSettings(new Settings(this))
	, mMetricCoordinateSystem(new MetricCoordinateSystem(mSettings->sizeUnit(), this))
	, mWorldModel(mSettings.data(), mMetricCoordinateSystem.data())
	, mChecker(nullptr)
	, mTemplatesParserApi(nullptr)
	, mErrorReporter(nullptr)
	, mLogicalModel(nullptr)
	, mEngineFactory(engineFactory)
	, mRealisticPhysicsEngine(nullptr)
	, mSimplePhysicsEngine(nullptr)
{
	initPhysics();
	connect(mSettings.data(), &Settings::physicsChanged, this, &Model::resetPhysics);
	resetPhysics();
}

Model::~Model()
{
	delete mRealisticPhysicsEngine;
	delete mSimplePhysicsEngine;
	delete mRobotModel;
}

void Model::init(qReal::ErrorReporterInterface &errorReporter, kitBase::InterpreterControlInterface &interpreterControl,
	qReal::LogicalModelAssistInterface &logicalModel)
{
	mErrorReporter = &errorReporter;
	mLogicalModel = &logicalModel;
	mWorldModel.init(errorReporter);
	connect(&timeline(), &Timeline::started, this, [&]() { mStartTimestamp = timeline().timestamp(); });
	mTemplatesParserApi.reset(new templates::TemplatesParserApi(errorReporter));
	mTemplatesParserApi->parseSystemTemplates();
	mChecker.reset(new constraints::ConstraintsChecker(errorReporter, *this));
	connect(mChecker.data(), &constraints::ConstraintsChecker::success, this, [&]() {
		errorReporter.addInformation(tr("The task was accomplished in %1 sec!")
				.arg(QString::number(
					static_cast<double>((timeline().timestamp() - mStartTimestamp)) / 1000.0)));
		// Stopping cannot be performed immediately because we still have constraints to check in event loop
		// and they need scene to be alive (in checker stopping interpretation means deleting all).
		QTimer::singleShot(0, &interpreterControl, [&interpreterControl]() {
			Q_EMIT interpreterControl.stopAllInterpretation(qReal::interpretation::StopReason::finished);
		});
		mChecker->dumpVariables();
	});
	connect(mChecker.data(), &constraints::ConstraintsChecker::fail, this, [&](const QString &message) {
		errorReporter.addError(message);
		// Stopping cannot be performed immediately because we still have constraints to check in event loop
		// and they need scene to be alive (in checker stopping interpretation means deleting all).
		QTimer::singleShot(0, &interpreterControl,
			[&interpreterControl]() { Q_EMIT interpreterControl.stopAllInterpretation(); });
		mChecker->dumpVariables();
	});
	connect(mChecker.data(), &constraints::ConstraintsChecker::message, this,
		[&](const QString &message) { errorReporter.addInformation(message); });
	connect(mChecker.data(), &constraints::ConstraintsChecker::log, this,
		[&](const QString &message) { errorReporter.addLog(message); });
	connect(mChecker.data(), &constraints::ConstraintsChecker::checkerError, this,
		[&errorReporter](const QString &message) {
		errorReporter.addCritical(tr("Error in checker: %1").arg(message));
	});
}

WorldModel &Model::worldModel()
{
	return mWorldModel;
}

Timeline &Model::timeline()
{
	return mTimeline;
}

QList<RobotModel *> Model::robotModels() const
{
	if (mRobotModel) {
		return {mRobotModel};
	} else {
		return {};
	}
}

Settings &Model::settings()
{
	return *mSettings;
}

MetricCoordinateSystem &Model::coordinateMetricSystem()
{
	return *mMetricCoordinateSystem;
}

qReal::ErrorReporterInterface *Model::errorReporter()
{
	return mErrorReporter;
}

QDomDocument Model::serialize() const
{
	QDomDocument save;
	QDomElement root = save.createElement("root");
	save.appendChild(root);
	root.setAttribute("version", XML_VERSION);

	mWorldModel.serializeWorld(root);

	QDomElement robots;
	const QString xml = mLogicalModel->logicalRepoApi().metaInformation("worldModel").toString();
	QDomDocument worldModel;
	if (!xml.isEmpty() && worldModel.setContent(xml)) {
		robots = worldModel.firstChildElement("root").firstChildElement("robots");
	} else {
		robots = save.createElement("robots");
	}
	if (mRobotModel) {
		mRobotModel->serialize(robots);
	}
	root.appendChild(robots);

	mSettings->serialize(root);
	mChecker->serializeConstraints(root);

	return save;
}

QHash<QString, QDomDocument> Model::generateTemplates(const QString &path)
{
	return mTemplatesParserApi->generateTemplatesFromDirectory(path);
}

void Model::loadTemplates()
{
	const auto &keys = mLogicalModel->logicalRepoApi().metaInformationKeys();
	for (auto &&key : keys) {
		if (!key.startsWith("templates.")) {
			continue;
		}
		const QString templatesXml = mLogicalModel->logicalRepoApi().metaInformation(key).toString();
		QDomDocument templates;
		QString errorMessage;
		int errorLine;
		int errorColumn;
		if (!templatesXml.isEmpty()
			&& !templates.setContent(templatesXml, &errorMessage, &errorLine, &errorColumn)) {
			mErrorReporter->addError(QString("%1:%2: %3")
					.arg(QString::number(errorLine), QString::number(errorColumn), errorMessage));
			return;
		}
		mTemplatesParserApi->parseTemplates(templates);
	}
}

void Model::deserialize(const QDomDocument &model)
{
	auto &&root = model.documentElement();
	// TODO: Consider an xml model version converter
	if (!root.isNull()) {
		auto &&version = root.attribute("version", "");
		if (version.isEmpty()) {
			if (mErrorReporter) {
				mErrorReporter->addWarning(
					tr(R"(The "version" field of the "root" tag must not be empty.)"));
			}
		}

		if (version != XML_VERSION) {
			if (mErrorReporter) {
				mErrorReporter->addInformation(
					tr("The world model has version %1. The current version is %2."
					   " Please check that the world model behaves as expected.")
						.arg(version, XML_VERSION));
			}
		}
	}

	const auto &settings = model.documentElement().firstChildElement("settings");
	mSettings->deserialize(settings);

	if (mChecker && mTemplatesParserApi) {
		/// @todo: should we handle if it returned false?
		const auto &constraints = model.documentElement().firstChildElement("constraints");
		// We need to have two nodes. One for saving constraints
		// (version before preprocessing) and for parsing (after)
		QDomDocument constraintsDocument;
		const auto &constraintsString = utils::xmlUtils::getTagContent(constraints, true);
		constraintsDocument.setContent(constraintsString);
		const auto &importedNode = constraintsDocument.firstChildElement("constraints");
		auto result = mTemplatesParserApi->proccessTemplates(importedNode);
		if (result) {
			mChecker->parseConstraints(constraints, importedNode);
		}
	}

	const auto &worldList = model.elementsByTagName("world");
	const auto &world = worldList.isEmpty() ? QDomElement() : worldList.at(0).toElement();
	const auto &blobsList = model.elementsByTagName("blobs");
	mRobotModel->reinit();
	mWorldModel.deserialize(world, blobsList.isEmpty() ? QDomElement() : blobsList.at(0).toElement());
	const auto &robotsList = model.elementsByTagName("robots");
	if (!mRobotModel) {
		return;
	}
	if (!robotsList.isEmpty()) {
		for (QDomElement element = robotsList.at(0).firstChildElement("robot"); !element.isNull();
			element = element.nextSiblingElement("robot")) {
			if (mRobotModel->info().robotId() == element.toElement().attribute("id")) {
				mRobotModel->deserialize(element);
				return;
			}
		}
	}
	mRobotModel->attachmentsConfiguration().clear();
}

void Model::addRobotModel(robotModel::TwoDRobotModel &robotModel, QPointF pos)
{
	if (mRobotModel) {
		mErrorReporter->addCritical(tr("This robot model already exists"));
		return;
	}

	mRobotModel = new RobotModel(robotModel, mSettings.data(), mMetricCoordinateSystem.data(), this);
	mRobotModel->setPosition(pos);

	connect(&mTimeline, &Timeline::started, mRobotModel, &RobotModel::reinit);
	connect(&mTimeline, &Timeline::stopped, mRobotModel, &RobotModel::stopRobot);

	connect(&mTimeline, &Timeline::tick, mRobotModel, &RobotModel::recalculateParams);
	connect(&mTimeline, &Timeline::nextFrame, mRobotModel, &RobotModel::nextFragment);

	mRobotModel->setPhysicalEngine(
		mSettings->realisticPhysics() ? *mRealisticPhysicsEngine : *mSimplePhysicsEngine);

	mWorldModel.setRobotModel(mRobotModel);

	Q_EMIT robotAdded(mRobotModel);
}

void Model::removeRobotModel()
{
	if (!mRobotModel) {
		return;
	}

	mWorldModel.setRobotModel(nullptr);
	Q_EMIT robotRemoved(mRobotModel);
	delete mRobotModel;
}

void Model::replaceRobotModel(twoDModel::robotModel::TwoDRobotModel &newModel)
{
	const QPointF pos = mRobotModel ? mRobotModel->position() : QPointF();
	removeRobotModel();
	addRobotModel(newModel, pos);
}

bool Model::hasConstraints() const
{
	return mChecker->hasConstraints();
}

void Model::setConstraintsEnabled(bool enabled)
{
	mChecker->setEnabled(enabled);
}

void Model::resetPhysics()
{
	auto engine = mSettings->realisticPhysics() ? mRealisticPhysicsEngine : mSimplePhysicsEngine;
	if (mRobotModel)
		mRobotModel->setPhysicalEngine(*engine);

	engine->wakeUp();
}

void Model::initPhysics()
{
	mRealisticPhysicsEngine = mEngineFactory->create(true)(mWorldModel, robotModels());

	mSimplePhysicsEngine = mEngineFactory->create(false)(mWorldModel, robotModels());

	connect(this, &model::Model::robotAdded, mRealisticPhysicsEngine, &physics::PhysicsEngineBase::addRobot);
	connect(this, &model::Model::robotRemoved, mRealisticPhysicsEngine, &physics::PhysicsEngineBase::removeRobot);
	connect(this, &model::Model::robotAdded, mSimplePhysicsEngine, &physics::PhysicsEngineBase::addRobot);
	connect(this, &model::Model::robotRemoved, mSimplePhysicsEngine, &physics::PhysicsEngineBase::removeRobot);

	connect(&mTimeline, &Timeline::stopped, mRealisticPhysicsEngine,
		&physics::PhysicsEngineBase::clearForcesAndStop);
	connect(&mTimeline, &Timeline::tick, this, &Model::recalculatePhysicsParams);
	connect(&mTimeline, &Timeline::nextFrame, mRealisticPhysicsEngine, &physics::PhysicsEngineBase::nextFrame,
		Qt::UniqueConnection);
}

void Model::recalculatePhysicsParams()
{
	if (mSettings->realisticPhysics()) {
		mRealisticPhysicsEngine->recalculateParameters(Timeline::timeInterval);
	} else {
		mSimplePhysicsEngine->recalculateParameters(Timeline::timeInterval);
	}
}
