#ifndef POST3DWINDOWATTRIBUTEBROWSER_H
#define POST3DWINDOWATTRIBUTEBROWSER_H

#include "post3dattributeselection.h"
#include <guicore/base/propertybrowser.h>
#include <QPoint>

class Post3dWindow;
class QComboBox;
class QCheckBox;
class QSpinBox;
class QSlider;
class QLabel;
class QTableWidget;
class QDomNode;
class QXmlStreamWriter;
class v4PostZoneDataContainer;
class vtkActor;
class vtkRenderer;

class Post3dWindowAttributeBrowser : public PropertyBrowser
{
	Q_OBJECT
public:
	explicit Post3dWindowAttributeBrowser(Post3dWindow* window);
	~Post3dWindowAttributeBrowser() override;
	void refresh();
	void syncSelection();
	void load(const QDomNode& node);
	void save(QXmlStreamWriter& writer) const;
protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void hideEvent(QHideEvent* event) override;
private:
	v4PostZoneDataContainer* zone() const;
	Post3dAttributeSelection::Kind kind() const;
	void pick(const QPoint& point);
	void addRow(const QString& name, const QString& value, bool emphasis = false);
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
	vtkSmartPointer<vtkActor> m_highlight;
	vtkSmartPointer<vtkRenderer> m_overlay;
};
#endif
