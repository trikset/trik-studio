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

#pragma once

#include <QtCore/QString>

#include <utils/timelineInterface.h>
#include <kitBase/robotModel/portInfo.h>

namespace twoDModel {
namespace engine {

class TwoDModelDisplayInterface;
class TwoDModelGuiFacade;

/// An interface for using 2D model in extensibility components.
/// Provides some basic engine methods like scanning the field or playing the sound or working with display.
class TwoDModelEngineInterface
{
	Q_DISABLE_COPY(TwoDModelEngineInterface)
public:
	TwoDModelEngineInterface() = default;
	virtual ~TwoDModelEngineInterface() = default;

	/// Enables the motor on the given port assigning the given power to it with the given break mode.
	virtual void setNewMotor(int speed, uint degrees, const kitBase::robotModel::PortInfo &port,
		bool breakMode) = 0;

	/// Sets the commanded power of the servo motor on the given port. Unlike setNewMotor(), this starts no
	/// timed motion and keeps the command when the robot is stopped.
	virtual void setServoPower(const kitBase::robotModel::PortInfo &port, int power) = 0;

	/// Returns the last commanded power of the servo motor on @a port (0 if it was never commanded).
	virtual int servoPower(const kitBase::robotModel::PortInfo &port) const = 0;

	/// Returns the encoder value on the given port.
	virtual int readEncoder(const kitBase::robotModel::PortInfo &port) const = 0;

	/// Nullifies the encoder value on the given port.
	virtual void resetEncoder(const kitBase::robotModel::PortInfo &port) = 0;

	/// Returns the collision sensor`s value on the given port.
	/// @returns 1 if collision is detected and 0 otherwise.
	virtual int readTouchSensor(const kitBase::robotModel::PortInfo &port) const = 0;

	/// Returns the distance value scanned by the range sensor.
	/// @returns The distance in cm till the closest object in the scan field of 255 if no such.
	virtual int readRangeSensor(const kitBase::robotModel::PortInfo &port, int maxDistance,
		qreal scanningAngle) const = 0;

	/// Returns the array of distance values scanned by the lidar sensor.
	/// @returns The distance in cm till the closest object object in the scanning one degree sector or -1 if no such
	/// for each angle from 0 to scanningAngle clockwise
	virtual QVector<int> readLidarSensor(const kitBase::robotModel::PortInfo &port, int maxDistance,
		qreal scanningAngle) const = 0;

	/// Returns 3 integer values that represents acceleration on three coordinate axes
	virtual QVector<int> readAccelerometerSensor() const = 0;

	/// Returns 2 integer values that represents angular velocity and absolute angle in horizontal plane
	virtual QVector<int> readGyroscopeSensor() const = 0;

	/// Calibrate absolute angle of gyroscope and return gyroscope calibrated value
	virtual QVector<int> calibrateGyroscopeSensor() = 0;

	/// Returns the average color for color's sensor on the given port.
	virtual QColor readColorSensor(const kitBase::robotModel::PortInfo &port) const = 0;

	/// Returns the average brightness of the picture under the light sensor on the given port.
	virtual int readLightSensor(const kitBase::robotModel::PortInfo &port) const = 0;

	/// Returns an image of the scene under a sensor on the given port.
	/// @param widthFactor ratio of a return area width to width of sensor image.
	virtual QImage areaUnderSensor(const kitBase::robotModel::PortInfo &port, qreal widthFactor) const = 0;

	/// Draws sound waves during the given amount of time thus showing that the robot plays some sound.
	virtual void playSound(int timeInMs) = 0;

	/// Return true if robot currently draws the trace on the floor behind it.
	virtual bool isMarkerDown() const = 0;

	/// Moves the marker of the 2D model robot down to the floor.
	/// The robot will draw the trace on the floor behind it.
	/// If the marker of another color is already drawing at the moment it will be replaced.
	virtual void markerDown(const QColor &color) = 0;

	/// Lifts the marker of the 2D model robot up.
	/// The robot stops drawing its trace on the floor after that.
	virtual void markerUp() = 0;

	/// Retuns the timeline implementation for the 2D model time.
	virtual utils::TimelineInterface &modelTimeline() = 0;

	/// Returns a pointer to 2D model display emulator.
	virtual TwoDModelDisplayInterface *display() = 0;

	/// Returns an object for convenient searching and managing widgets of 2D model GUI.
	virtual engine::TwoDModelGuiFacade &guiFacade() const = 0;

	// TODO: remove hack with video port name
	virtual kitBase::robotModel::PortInfo videoPort() const = 0;
};

}
}
