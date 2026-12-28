#ifndef POST3DWINDOWATTRIBUTEBROWSER_H
#define POST3DWINDOWATTRIBUTEBROWSER_H

#include "post3dattributeselection.h"

#include <guicore/base/propertybrowser.h>

#include <QPoint>

#include <vtkSmartPointer.h>
#include <vtkType.h>

#include <array>

class Post3dWindow;
class QCheckBox;
class QComboBox;
class QDomNode;
class QLabel;
class QSlider;
class QSpinBox;
class QTableWidget;
class QXmlStreamWriter;
class v4PostZoneDataContainer;
class v4Structured3dGrid;
class vtkActor;
class vtkCellLocator;
class vtkDataSet;
class vtkPointLocator;
class vtkRenderer;

/// Attribute browser for the 3D post-processing window.
/// It shows the values of a grid point, cell or I/J/K face of a structured 3D grid.
class Post3dWindowAttributeBrowser : public PropertyBrowser
{
	Q_OBJECT

public:
	explicit Post3dWindowAttributeBrowser(Post3dWindow* window);
	~Post3dWindowAttributeBrowser() override;

	void refresh();
	void syncSelection();

	/// Hides the highlight temporarily (for example, while taking a snapshot).
	/// Returns true when the highlight was visible.
	bool suspendHighlight();
	/// Shows the highlight hidden by suspendHighlight() again.
	void resumeHighlight();

	void load(const QDomNode& node);
	void save(QXmlStreamWriter& writer) const;

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private:
	v4PostZoneDataContainer* zone() const;
	v4Structured3dGrid* grid() const;
	Post3dAttributeSelection::Kind kind() const;
	std::array<int, 3> currentIndex() const;

	v4Structured3dGrid* updateControls();
	void updateValues(v4Structured3dGrid* grid);
	void addRow(const QString& name, const QString& value, bool emphasis = false);
	void render();

	void pick(const QPoint& point);
	vtkIdType findElement(vtkDataSet* data, double xyz[3], double normal[3], double zScale);
	void updateLocator(vtkDataSet* data);
	void clearLocator();

	Post3dWindow* m_window;

	QComboBox* m_zone;
	QComboBox* m_kind;
	QCheckBox* m_mouseSelection;
	QSpinBox* m_index[3];
	QSlider* m_slider[3];
	QLabel* m_status;
	QTableWidget* m_values;

	QString m_target;
	QPoint m_pressed;
	bool m_pressedForPick;
	bool m_updating;

	std::array<int, 3> m_pendingIndex;
	bool m_hasPendingIndex;

	vtkSmartPointer<vtkActor> m_highlight;
	vtkSmartPointer<vtkRenderer> m_overlay;

	// Locators are cached because building them for a large grid is expensive.
	vtkSmartPointer<vtkPointLocator> m_pointLocator;
	vtkSmartPointer<vtkCellLocator> m_cellLocator;
	vtkDataSet* m_locatorData;
	vtkMTimeType m_locatorMTime;
	Post3dAttributeSelection::Kind m_locatorKind;
};

#endif // POST3DWINDOWATTRIBUTEBROWSER_H
