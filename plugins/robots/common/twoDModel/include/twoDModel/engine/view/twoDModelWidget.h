/* Copyright 2007-2015 QReal Research Group, Dmitry Mordvinov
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

#include <QtCore/QSignalMapper>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QGraphicsView>

#include <qrutils/graphicsUtils/lineImpl.h>
#include <qrgui/plugins/toolPluginInterface/usedInterfaces/editorInterface.h>
#include <kitBase/readOnly.h>

#include <kitBase/devicesConfigurationWidget.h>
#include <kitBase/devicesConfigurationProvider.h>

#include "twoDModel/engine/twoDModelDisplayWidget.h"

#include "twoDModel/twoDModelDeclSpec.h"

class QComboBox;
class QPushButton;
class QDomDocument;

namespace Ui {
class TwoDModelWidget;
}

namespace graphicsUtils {
class AbstractItem;
}

namespace qReal {
class ControllerInterface;
}

namespace twoDModel {

namespace model {
class Model;
class RobotModel;
class SizeUnit;
}

namespace view {

class TwoDModelScene;
class SensorItem;
class RobotItem;
class ActionsBox;
class ColorItemPopup;
class ImageItemPopup;
class RobotItemPopup;
class SpeedPopup;

class TWO_D_MODEL_EXPORT TwoDModelWidget : public QWidget,
					   public kitBase::DevicesConfigurationProvider,
					   public qReal::EditorInterface
{
	Q_OBJECT

public:
	explicit TwoDModelWidget(model::Model &model, QWidget *parent = nullptr);
	~TwoDModelWidget() override;

	/// Overrides default closing behaviour with just hiding window.
	void close();

	TwoDModelScene *scene();
	engine::TwoDModelDisplayWidget *display();

	SensorItem *sensorItem(const kitBase::robotModel::PortInfo &port);
	void setSensorVisible(const kitBase::robotModel::PortInfo &port, bool isVisible);

	void loadModelXmls(const QDomDocument &model, bool withUndo = false);

	void loadTemplatesXmls();

	/// Returns a reference to a model part of 2D model MVC architecture.
	model::Model &model() const;

	/// Passes into view a reference to controller object that will execute commands.
	void setController(qReal::ControllerInterface &controller);

	/// Sets groups of items on 2d model that can not be modified by user. Used for "challenge" mode where student
	/// shall provide program that makes robot do specific task in given unmodifyable world model.
	/// @see ReadOnly
	void setInteractivityFlags(kitBase::ReadOnlyFlags flags);

	/// Enables or disables compact 2D model mode.
	/// In a compact mode 2D model window has less controls, they may seem in another way.
	void setCompactMode(bool enabled);

	void setBackgroundMode();
	void bringToFront();
	void resetDrawAction();

	QString editorId() const override;
	bool supportsZooming() const override;
	void configure(QAction &zoomIn, QAction &zoomOut, QAction &undo, QAction &redo, QAction &copy, QAction &paste,
		QAction &cut, QAction &find, QAction &findAndeReplace, QAction &replaceBy) override;
	QDomDocument generateWorldModelWithBlobsXml() const;
	QDomDocument generateWorldModelXml() const;
	QDomDocument generateBlobsXml() const;
	void setDetailsVisibility(bool visible);

public Q_SLOTS:
	void zoomIn() override;
	void zoomOut() override;

Q_SIGNALS:
	/// Emitted each time when user closes 2D model window.
	void widgetClosed();

	void robotWasIntersectedByWall(bool isNeedStop, const QPointF &oldPos);

	/// Emitted when such features as motor or sensor noise were
	///enabled or disabled by user
	void noiseSettingsChanged();

	/// Emitted when user has started intepretation from the 2D model window.
	void runButtonPressed();

	/// Emitted when user has stopped intepretation from the 2D model window.
	void stopButtonPressed();

protected:
	void changeEvent(QEvent *e) override;
	void showEvent(QShowEvent *e) override;
	void closeEvent(QCloseEvent *event) override;

	void focusInEvent(QFocusEvent *event) override;

	void onDeviceConfigurationChanged(const QString &robotId, const kitBase::robotModel::PortInfo &port,
		const kitBase::robotModel::DeviceInfo &device, Reason reason) override;

private Q_SLOTS:
	void saveWorldModelToRepo();
	void saveBlobsToRepo();
	void saveTemplatesToRepo(const QHash<QString, QDomDocument> &templates);

	void saveWorldModel();
	void loadWorldModel();
	void loadTemplates();
	void loadWorldModelWithoutRobot();

	void onSelectionChange();

	void speedUp();
	void speedDown();
	void checkSpeedButtons();

	void enableRobotFollowing(bool on);
	void onHandCursorActionTriggered();
	void onMultiselectionCursorActionTriggered();

	void changePhysicsSettings();

	void toggleDetailsVisibility();

	void returnToStartMarker();
	void setStartMarker();

	void trainingModeChanged(bool enabled);

	void updateUIPhysicsSettings();
	void updateRobotInfoWidget(const QSharedPointer<twoDModel::model::SizeUnit> &sizeUnit);

private:
	enum CursorType {
		noDrag = 0,
		hand,
		multiselection,
		drawWall,
		drawSkittle,
		drawBall,
		drawCube,
		drawLine,
		drawStylus,
		drawEllipse,
		drawRectangle,
		drawBezier,
		drawComment
	};

	static const int defaultPenWidth = 6;

	void connectUiButtons();
	void setPortsGroupBoxAndWheelComboBoxes();
	void unsetPortsGroupBoxAndWheelComboBoxes();
	void setRunStopButtonsVisibility();

	/// Set active panel toggle button and deactivate all others
	void setActiveButton(int active);

	/// Get QPushButton for current sensor
	QPushButton *currentPortButton();

	void setCursorTypeForDrawing(CursorType type);
	void setCursorType(int cursorType);
	void setCursorType(CursorType cursor);

	void initWidget();
	void initPalette();
	void initDetailsTab();

	QList<graphicsUtils::AbstractItem *> selectedColorItems() const;
	bool isColorItem(graphicsUtils::AbstractItem *const item) const;

	void centerOnRobot();
	QGraphicsView::DragMode cursorTypeToDragType(CursorType type) const;
	QCursor cursorTypeToCursor(CursorType type) const;
	void refreshCursor();
	void syncCursorButtons();

	void onFirstShow();

	void initRunStopButtons();

	template<class T>
	bool setSelectedValue(QComboBox *const comboBox, const T &port);
	void updateWheelComboBoxes();
	void updateGripperComboBox();
	void applyGripperPort(const kitBase::robotModel::PortInfo &port);
	void connectMetricComboBoxes();

	void onRobotListChange(RobotItem *robotItem);

	void setSelectedRobotItem(RobotItem *robotItem);
	void unsetSelectedRobotItem();

	void incrementTimelineCounter();

	QDomDocument loadXmlWithConversion(const QString &loadFileName) const;

	Ui::TwoDModelWidget *mUi {};
	QScopedPointer<TwoDModelScene> mScene;
	QScopedPointer<ActionsBox> mActions;
	ColorItemPopup *mColorFieldItemPopup {}; // Takes ownership
	ImageItemPopup *mImageItemPopup {}; // Takes ownership
	RobotItemPopup *mRobotItemPopup {}; // Takes ownership
	SpeedPopup *mSpeedPopup {}; // Takes owneship

	RobotItem *mSelectedRobotItem {};
	kitBase::DevicesConfigurationWidget *mCurrentConfigurer {};

	model::Model &mModel;
	qReal::ControllerInterface *mController {};

	engine::TwoDModelDisplayWidget *mDisplay {}; // Transfers ownership to parent widget upon creation
	engine::TwoDModelDisplayWidget *mNullDisplay {}; // Transfers ownership to parent widget upon creation

	int mCurrentSpeed {-1};

	CursorType mNoneCursorType {CursorType::noDrag}; // cursorType for noneStatus
	CursorType mCursorType {CursorType::noDrag}; // current cursorType

	bool mFollowRobot {};
	/// Guards against re-entrancy: centering the view can trigger a mouse move that reshapes an item,
	/// which changes the robot position and re-centers again (infinite recursion / stack overflow).
	bool mCenteringRobot {};
	bool mDetailsAreVisible {};
	bool mFirstShow {true};

	/// Prevents writing intermediate world states to meta while the world is being reloaded.
	bool mLoadingModel {false};
	bool mRobotConfigurationReadOnly {};
	bool mRobotPositionReadOnly {};

	bool mBackgroundMode {false};
};

}
}
