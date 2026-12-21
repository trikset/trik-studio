/* Copyright 2020 Andrei Khodko and CyberTech Labs Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *	   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License. */

#include "trikKitInterpreterCommon/twoDExecutionControl.h"

#include <QApplication>
#include <QEventLoop>
#include <QThread>
#include <QtAlgorithms>
#include <utility>

#include <kitBase/robotModel/robotParts/random.h>
#include <kitBase/robotModel/robotModelUtils.h>
#include <twoDModel/engine/model/timeline.h>
#include <trikControl/utilities.h>
#include <QsLog.h>

TwoDExecutionControl::TwoDExecutionControl(trik::TrikBrick &brick,
	const QSharedPointer<trik::robotModel::twoD::TrikTwoDRobotModel> &model)
	: mBrick(brick)
	, mTwoDRobotModel(model)
{
	qRegisterMetaType<QVector<int32_t>>("QVector<int32_t>");
}

TwoDExecutionControl::~TwoDExecutionControl()
{
	QMutexLocker locker(&mTimersMutex);
	mTimers.clear();
}

void TwoDExecutionControl::notifyDisabled(const QString &methodName)
{
	QLOG_WARN() << "Script tried to use disabled method:" << methodName;
	Q_EMIT textInStdOut(tr("'%1' is disabled\n").arg(methodName));
}

int TwoDExecutionControl::random(int from, int to) const
{
	using namespace kitBase::robotModel;
	auto r = RobotModelUtils::findDevice<robotParts::Random>(*mTwoDRobotModel, "RandomPort");
	// maybe store it later, like the others
	if (!r) {
		Q_EMIT mBrick.error(tr("No cofigured random device"));
		return -1;
	}

	return r->random(from, to);
}

void TwoDExecutionControl::wait(const int &milliseconds)
{
	auto timeline = dynamic_cast<twoDModel::model::Timeline *>(&mTwoDRobotModel->timeline());

	if (!timeline->isStarted()) {
		return;
	}

	QEventLoop loop;

	auto t = timeline->produceTimer();
	connect(t, &utils::AbstractTimer::timeout, &loop, &QEventLoop::quit);
	connect(&loop, &QObject::destroyed, t, &QObject::deleteLater);

	connect(timeline, &twoDModel::model::Timeline::beforeStop, &loop, &QEventLoop::quit);
	connect(timeline, &twoDModel::model::Timeline::stopped, &loop, &QEventLoop::quit);

	if (milliseconds != 0 && timeline->isStarted()) {
		t->start(milliseconds);
		loop.exec();
	}

	// We use deleteLater, these events must be dispatched somewhere in the thread ASAP, let's do it now
	// Otherwise, lots of memory leaks here.
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	// Probably, we have other events to send/dispatch. But very rare. The line below can be commented out, actually
	QCoreApplication::sendPostedEvents();
	// If it is a long-running loop, it is better to process all events sometimes, let's do it now
	// But usually we have the single event pending or few from window system.
	// However even the single event like "Window is closing" is very useful, trust me.
	QCoreApplication::processEvents();
}

qint64 TwoDExecutionControl::time() const
{
	return static_cast<qint64>(mTwoDRobotModel->timeline().timestamp());
}

void TwoDExecutionControl::reset()
{
	mInEventDrivenMode = false;
	Q_EMIT stopWaiting();

	QHash<QThread*, QList<utils::AbstractTimer*>> timers;
	{
		QMutexLocker locker(&mTimersMutex);
		timers = std::move(mTimers);
	}

	for (auto &list : timers) {
		for (auto *timer : list) {
			if (timer) {
				QMetaObject::invokeMethod(timer, &utils::AbstractTimer::stop, Qt::QueuedConnection);
				timer->deleteLater();
			}
		}
	}
}

void TwoDExecutionControl::cleanupTimers()
{
	QList<utils::AbstractTimer*> timers;
	{
		QMutexLocker locker(&mTimersMutex);
		timers = mTimers.take(QThread::currentThread());
	}
	qDeleteAll(timers);
}

utils::AbstractTimer *TwoDExecutionControl::timer(int milliseconds)
{
	auto result = mTwoDRobotModel->timeline().produceTimer();
	{
		QMutexLocker locker(&mTimersMutex);
		mTimers[QThread::currentThread()].append(result);
	}
	result->setSingleShot(false);
	result->start(milliseconds);
	return result;
}

bool TwoDExecutionControl::isInEventDrivenMode() const
{
	return mInEventDrivenMode;
}

QVector<int32_t> TwoDExecutionControl::getPhoto(const QString &port)
{
	return trikControl::Utilities::rescalePhoto(mBrick.getStillImage(port));
}

void TwoDExecutionControl::system(const QString &command, bool synchronously)
{
	Q_UNUSED(command)
	Q_UNUSED(synchronously)
	notifyDisabled(QStringLiteral("system"));
}

void TwoDExecutionControl::writeToFile(const QString &file, const QString &text)
{
	QFile out(mBrick.getCurrentDir().absoluteFilePath(file));
	Q_UNUSED(out)
	Q_UNUSED(text)
	notifyDisabled(QStringLiteral("writeToFile"));
}

void TwoDExecutionControl::writeData(const QString &file, const QVector<uint8_t> &bytes)
{
	QFile out(mBrick.getCurrentDir().absoluteFilePath(file));
	Q_UNUSED(out)
	Q_UNUSED(bytes)
	notifyDisabled(QStringLiteral("writeData"));
}

QStringList TwoDExecutionControl::readAll(const QString &file) const
{
	return mBrick.readAll(file);
}

void TwoDExecutionControl::removeFile(const QString &file)
{
	QFile out(mBrick.getCurrentDir().absoluteFilePath(file));
	Q_UNUSED(out)
	notifyDisabled(QStringLiteral("removeFile"));
}

int TwoDExecutionControl::timeInterval(int packedTimeLeft, int packedTimeRight)
{
	return trikKernel::TimeVal::timeInterval(packedTimeLeft, packedTimeRight);
}

void TwoDExecutionControl::run()
{
	mInEventDrivenMode = true;
}

void TwoDExecutionControl::quit()
{
	Q_EMIT quitSignal();
}
