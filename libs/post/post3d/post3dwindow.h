#ifndef POST3DWINDOW_H
#define POST3DWINDOW_H

#include "post3dwindowdatamodel.h"

#include <QMainWindow>
#include <QByteArray>
#include <guicore/base/edge3dfocuswindowi.h>
#include <guicore/post/postprocessorwindow.h>
#include <guicore/base/additionalmenuwindowi.h>
#include <guicore/base/windowwithobjectbrowseri.h>
#include <guicore/bgcolor/backgroundcoloreditvtki.h>
#include <guicore/datamodel/windowwithvtkgraphicsviewi.h>
#include <postbase/autoparticlewindowi.h>
#include <postbase/particleexportwindowi.h>
#include <guicore/base/windowwithpropertybrowser.h>

class Post3dWindowAttributeBrowser;
class QAction;
class QToolBar;
class Post3dObjectBrowser;
class Post3dWindowDataModel;
class Post3dWindowProjectDataItem;
class Post3dWindowActionManager;

/// This class represents the two-dimensional post-processing window.
class Post3dWindow :
	public PostProcessorWindow,
	public AdditionalMenuWindowI,
	public WindowWithObjectBrowserI,
	public ParticleExportWindowI,
	public BackgroundColorEditVtkI,
	public AutoParticleWindowI,
	public WindowWithVtkGraphicsViewI,
	public WindowWithPropertyBrowser,
	public Edge3dFocusWindowI
{
	Q_OBJECT

public:
	Post3dWindow(QWidget* parent, int index, Post3dWindowProjectDataItem* pdi);
	~Post3dWindow();

	QPixmap snapshot() const override;
	QWidget* snapshotArea() const override;
	vtkRenderWindow* getVtkRenderWindow() const override;
	VTKGraphicsView* getVtkGraphicsView() const override;
	void setEdgeFocus(const std::string& zoneName, vtkIdType i, vtkIdType j, vtkIdType k) override;
	void clearEdgeFocus() override;

	QList<QMenu*> getAdditionalMenus() const override;
	const std::shared_ptr<QToolBar>& getAdditionalToolBar() const override;

	ObjectBrowser* objectBrowser() const override;
	Post3dWindowDataModel* dataModel() const override;
	bool exportParticles(const QString& filename, int fileIndex, double time, const QString& zonename) override;
	QList<QString> particleDrawingZones() override;
	bool isAutoParticleOutput() const override;
	bool hasTransparentPart();
	Post3dWindowAttributeBrowser* attributeBrowser() const;

public slots:
	void cameraFit() override;
	void cameraResetRotation();
	void cameraRotate90();
	void cameraZoomIn();
	void cameraZoomOut();
	void cameraMoveLeft();
	void cameraMoveRight();
	void cameraMoveUp();
	void cameraMoveDown();
	void cameraXYPlane();
	void cameraYZPlane();
	void cameraZXPlane();
	void cameraParallelProjection();
	void cameraPerspectiveProjection();
	void updateProjectionMenu(QAction* parallel, QAction* perspective);

	void editBackgroundColor();
	void editZScale();

private:
	void init();
	VTKGraphicsView* viewForBackgroundColor() const override;
	void setupDefaultGeometry(int index) override;
	Post3dObjectBrowser* m_objectBrowser;
	Post3dWindowDataModel* m_dataModel;
	Post3dWindowActionManager* m_actionManager;
	QByteArray m_initialState;

public:
	friend class Post3dWindowProjectDataItem;
	friend class Post3dWindowActionManager;
	friend class Post3dWindowDataModel;
};

#endif // POST3DWINDOW_H
