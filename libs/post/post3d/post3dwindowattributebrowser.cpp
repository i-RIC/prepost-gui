#include "post3dwindow.h"
#include "post3dwindowattributebrowser.h"
#include "post3dwindowdatamodel.h"
#include "post3dwindowgraphicsview.h"
#include "datamodel/post3dwindowcellcontourgroupdataitem.h"
#include "datamodel/post3dwindowcellcontourgrouptopdataitem.h"
#include "datamodel/post3dwindowcontourgroupdataitem.h"
#include "datamodel/post3dwindowfacecontourgroupdataitem.h"
#include "datamodel/post3dwindowfacecontourgrouptopdataitem.h"
#include "datamodel/post3dwindowzonedataitem.h"

#include <guibase/objectbrowserview.h>
#include <guicore/datamodel/propertybrowserview.h>
#include <guicore/grid/v4structured3dgrid.h>
#include <guicore/postcontainer/postsolutioninfo.h>
#include <guicore/postcontainer/v4postzonedatacontainer.h>
#include <guicore/postcontainer/v4solutiongrid.h>
#include <guicore/project/projectdata.h>
#include <guicore/project/projectmainfile.h>
#include <guicore/solverdef/solverdefinitiongridoutput.h>
#include <guicore/solverdef/solverdefinitiongridtype.h>
#include <misc/xmlsupport.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDomNode>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QXmlStreamWriter>

#include <vtkActor.h>
#include <vtkActorCollection.h>
#include <vtkCellLocator.h>
#include <vtkCellPicker.h>
#include <vtkDataArray.h>
#include <vtkDataSetAttributes.h>
#include <vtkDataSetMapper.h>
#include <vtkPointLocator.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>
#include <vtkUnstructuredGrid.h>

#include <algorithm>
#include <functional>

using namespace Post3dAttributeSelection;

namespace {

const int KIND_COUNT = 5;

Post3dWindowZoneDataItem* zoneDataItemOf(GraphicsWindowDataItem* item)
{
	while (item != nullptr) {
		auto zoneItem = dynamic_cast<Post3dWindowZoneDataItem*> (item);
		if (zoneItem != nullptr) {return zoneItem;}

		item = dynamic_cast<GraphicsWindowDataItem*> (item->parent());
	}
	return nullptr;
}

} // namespace

Post3dWindowAttributeBrowser::Post3dWindowAttributeBrowser(Post3dWindow* window) :
	PropertyBrowser {window},
	m_window {window},
	m_pressedForPick {false},
	m_updating {false},
	m_pendingIndex {{0, 0, 0}},
	m_hasPendingIndex {false},
	m_highlight {vtkSmartPointer<vtkActor>::New()},
	m_overlay {vtkSmartPointer<vtkRenderer>::New()},
	m_locatorData {nullptr},
	m_locatorMTime {0},
	m_locatorKind {Node}
{
	setObjectName("Post3dAttributeBrowser");

	// The base class view is kept for the WindowWithPropertyBrowser interface,
	// but the 3D window uses its own widgets for XYZ and I/J/K.
	view()->setParent(this);
	view()->hide();

	auto panel = new QWidget(this);
	auto layout = new QGridLayout(panel);

	m_zone = new QComboBox(panel);
	m_zone->setObjectName("attributeZone");
	layout->addWidget(new QLabel(tr("Zone"), panel), 0, 0);
	layout->addWidget(m_zone, 0, 1, 1, 2);

	m_kind = new QComboBox(panel);
	m_kind->setObjectName("attributeLocation");
	m_kind->addItems({tr("Grid point"), tr("Cell"), tr("I-direction face"), tr("J-direction face"), tr("K-direction face")});
	layout->addWidget(new QLabel(tr("Location"), panel), 1, 0);
	layout->addWidget(m_kind, 1, 1, 1, 2);

	for (int axis = 0; axis < 3; ++axis) {
		QString label(QChar('I' + axis));

		m_slider[axis] = new QSlider(Qt::Horizontal, panel);
		m_slider[axis]->setObjectName("attributeSlider" + label);
		m_slider[axis]->setRange(1, 1);

		m_index[axis] = new QSpinBox(panel);
		m_index[axis]->setObjectName("attributeIndex" + label);
		m_index[axis]->setRange(1, 1);

		layout->addWidget(new QLabel(label, panel), 2 + axis, 0);
		layout->addWidget(m_slider[axis], 2 + axis, 1);
		layout->addWidget(m_index[axis], 2 + axis, 2);

		connect(m_slider[axis], &QSlider::valueChanged, m_index[axis], &QSpinBox::setValue);
		connect(m_index[axis], QOverload<int>::of(&QSpinBox::valueChanged), this, [this, axis](int value) {
			m_slider[axis]->setValue(value);
			if (! m_updating) {refresh();}
		});
	}

	m_mouseSelection = new QCheckBox(tr("Select by clicking the view"), panel);
	m_mouseSelection->setChecked(true);
	layout->addWidget(m_mouseSelection, 5, 0, 1, 3);

	m_status = new QLabel(panel);
	m_status->setWordWrap(true);
	layout->addWidget(m_status, 6, 0, 1, 3);

	m_values = new QTableWidget(0, 2, panel);
	m_values->setObjectName("attributeValues");
	m_values->setHorizontalHeaderLabels({tr("Attribute"), tr("Value")});
	m_values->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_values->verticalHeader()->hide();
	m_values->horizontalHeader()->setStretchLastSection(true);
	m_values->setColumnWidth(0, 165);
	layout->addWidget(m_values, 7, 0, 1, 3);
	layout->setRowStretch(7, 1);

	setWidget(panel);
	setMinimumWidth(300);

	// The highlight is drawn in an overlay layer, so that internal elements
	// are visible through the surrounding cells.
	auto v = window->dataModel()->graphicsView();
	auto rw = v->GetRenderWindow();
	rw->SetNumberOfLayers(std::max(2, rw->GetNumberOfLayers()));
	m_overlay->SetLayer(1);
	m_overlay->InteractiveOff();
	m_overlay->SetActiveCamera(v->mainRenderer()->GetActiveCamera());
	m_overlay->PreserveDepthBufferOff();
	m_overlay->AddActor(m_highlight);
	rw->AddRenderer(m_overlay);

	m_highlight->PickableOff();
	m_highlight->VisibilityOff();
	auto prop = m_highlight->GetProperty();
	prop->SetColor(1, 0, 1);
	prop->SetRepresentationToWireframe();
	prop->SetLineWidth(3);
	prop->SetPointSize(12);
	prop->LightingOff();

	v->installEventFilter(this);

	connect(m_kind, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
		m_target.clear();
		refresh();
	});
	connect(m_zone, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
		m_target.clear();
		refresh();
	});
	connect(this, &QDockWidget::visibilityChanged, this, [this](bool) {refresh();});

	auto info = window->dataModel()->postSolutionInfo();
	connect(info, &PostSolutionInfo::updated, this, &Post3dWindowAttributeBrowser::refresh, Qt::QueuedConnection);
	connect(info, &PostSolutionInfo::currentStepUpdated, this, &Post3dWindowAttributeBrowser::refresh);

	auto objectBrowserView = window->dataModel()->objectBrowserView();
	connect(objectBrowserView, &ObjectBrowserView::selectionChanged, this, &Post3dWindowAttributeBrowser::syncSelection, Qt::QueuedConnection);
	connect(objectBrowserView, &ObjectBrowserView::itemSelected, this, [this]() {syncSelection();}, Qt::QueuedConnection);

	refresh();
}

Post3dWindowAttributeBrowser::~Post3dWindowAttributeBrowser()
{
	auto v = m_window->dataModel()->graphicsView();
	v->removeEventFilter(this);
	v->GetRenderWindow()->RemoveRenderer(m_overlay);
}

void Post3dWindowAttributeBrowser::refresh()
{
	if (m_updating) {return;}

	m_updating = true;
	auto g = updateControls();
	if (isVisible()) {
		updateValues(g);
	} else {
		// Values are updated when the browser is shown again.
		m_highlight->VisibilityOff();
	}
	m_updating = false;

	if (isVisible()) {render();}
}

void Post3dWindowAttributeBrowser::syncSelection()
{
	int location = -1;
	QString target;
	QString zoneName;

	auto item = m_window->dataModel()->attributeBrowserSelectedItem();
	while (item != nullptr) {
		if (auto group = dynamic_cast<Post3dWindowCellContourGroupDataItem*> (item)) {
			target = QString::fromStdString(group->target());
		}
		if (dynamic_cast<Post3dWindowCellContourGroupTopDataItem*> (item) != nullptr) {
			location = Cell;
		}
		if (auto group = dynamic_cast<Post3dWindowContourGroupDataItem*> (item)) {
			target = QString::fromStdString(group->target());
			location = Node;
		}
		if (auto group = dynamic_cast<Post3dWindowFaceContourGroupDataItem*> (item)) {
			target = QString::fromStdString(group->target());
		}
		if (auto top = dynamic_cast<Post3dWindowFaceContourGroupTopDataItem*> (item)) {
			auto pos = top->position();
			if (pos == v4SolutionGrid::Position::IFace) {
				location = IFace;
			} else if (pos == v4SolutionGrid::Position::JFace) {
				location = JFace;
			} else {
				location = KFace;
			}
		}
		if (auto zoneItem = dynamic_cast<Post3dWindowZoneDataItem*> (item)) {
			zoneName = QString::fromStdString(zoneItem->zoneName());
			break;
		}
		item = dynamic_cast<GraphicsWindowDataItem*> (item->parent());
	}
	if (zoneName.isEmpty()) {return;}

	// Populate available zones before selecting by name.
	refresh();

	{
		QSignalBlocker zoneBlocker(m_zone);
		QSignalBlocker kindBlocker(m_kind);

		int row = m_zone->findData(zoneName);
		if (row >= 0) {m_zone->setCurrentIndex(row);}

		if (location < 0) {location = Node;}
		m_kind->setCurrentIndex(location);
		m_target = target;
	}
	refresh();
}

bool Post3dWindowAttributeBrowser::suspendHighlight()
{
	if (! m_highlight->GetVisibility()) {return false;}

	m_highlight->VisibilityOff();
	return true;
}

void Post3dWindowAttributeBrowser::resumeHighlight()
{
	m_highlight->VisibilityOn();
	render();
}

void Post3dWindowAttributeBrowser::load(const QDomNode& node)
{
	m_updating = true;
	int location = iRIC::getIntAttribute(node, "attributeLocation", 0);
	m_kind->setCurrentIndex(std::max(0, std::min(KIND_COUNT - 1, location)));
	m_mouseSelection->setChecked(iRIC::getBooleanAttribute(node, "attributeMouseSelection", true));

	// The grid may not be loaded yet, so the index is applied in updateControls().
	for (int axis = 0; axis < 3; ++axis) {
		m_pendingIndex[axis] = iRIC::getIntAttribute(node, QString("attribute%1").arg(QChar('I' + axis)), 1) - 1;
	}
	m_hasPendingIndex = true;
	m_updating = false;

	setVisible(iRIC::getBooleanAttribute(node, "attributeBrowserVisible", false));
	refresh();
}

void Post3dWindowAttributeBrowser::save(QXmlStreamWriter& writer) const
{
	iRIC::setBooleanAttribute(writer, "attributeBrowserVisible", ! isHidden());
	iRIC::setIntAttribute(writer, "attributeLocation", m_kind->currentIndex());
	iRIC::setBooleanAttribute(writer, "attributeMouseSelection", m_mouseSelection->isChecked());

	auto index = currentIndex();
	if (m_hasPendingIndex) {index = m_pendingIndex;}
	for (int axis = 0; axis < 3; ++axis) {
		iRIC::setIntAttribute(writer, QString("attribute%1").arg(QChar('I' + axis)), index[axis] + 1);
	}
}

bool Post3dWindowAttributeBrowser::eventFilter(QObject* watched, QEvent* event)
{
	if (watched == m_window->dataModel()->graphicsView() && isVisible() && m_mouseSelection->isChecked()) {
		if (event->type() == QEvent::MouseButtonPress) {
			auto mouse = static_cast<QMouseEvent*> (event);
			m_pressedForPick = (mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::NoModifier);
			m_pressed = mouse->pos();
		} else if (event->type() == QEvent::MouseButtonRelease) {
			auto mouse = static_cast<QMouseEvent*> (event);
			bool clicked = (mouse->pos() - m_pressed).manhattanLength() <= QApplication::startDragDistance();
			if (m_pressedForPick && mouse->button() == Qt::LeftButton && clicked) {
				pick(mouse->pos());
			}
			m_pressedForPick = false;
		}
	}
	// Do not consume the event, to keep camera and legend operations.
	return PropertyBrowser::eventFilter(watched, event);
}

void Post3dWindowAttributeBrowser::hideEvent(QHideEvent* event)
{
	m_highlight->VisibilityOff();
	auto v = m_window->dataModel()->graphicsView();
	if (v->isVisible()) {v->render();}

	QDockWidget::hideEvent(event);
}

v4PostZoneDataContainer* Post3dWindowAttributeBrowser::zone() const
{
	auto zoneName = m_zone->currentData().toString();
	for (auto z : m_window->dataModel()->postSolutionInfo()->v4ZoneContainers3D()) {
		if (QString::fromStdString(z->zoneName()) == zoneName) {return z;}
	}
	return nullptr;
}

v4Structured3dGrid* Post3dWindowAttributeBrowser::grid() const
{
	auto z = zone();
	if (z == nullptr || z->gridData() == nullptr) {return nullptr;}

	return dynamic_cast<v4Structured3dGrid*> (z->gridData()->grid());
}

Kind Post3dWindowAttributeBrowser::kind() const
{
	return static_cast<Kind> (m_kind->currentIndex());
}

std::array<int, 3> Post3dWindowAttributeBrowser::currentIndex() const
{
	std::array<int, 3> ret;
	for (int axis = 0; axis < 3; ++axis) {
		ret[axis] = m_index[axis]->value() - 1;
	}
	return ret;
}

v4Structured3dGrid* Post3dWindowAttributeBrowser::updateControls()
{
	auto previous = m_zone->currentData().toString();
	{
		QSignalBlocker blocker(m_zone);
		m_zone->clear();
		for (auto z : m_window->dataModel()->postSolutionInfo()->v4ZoneContainers3D()) {
			m_zone->addItem(z->caption(), QString::fromStdString(z->zoneName()));
		}
		int row = m_zone->findData(previous);
		if (row >= 0) {m_zone->setCurrentIndex(row);}
	}

	auto g = grid();
	bool valid = (g != nullptr && g->nodeCount() > 0);
	std::array<int, 3> dims {{0, 0, 0}};
	if (valid) {dims = dimensions(g, kind());}
	for (int axis = 0; axis < 3; ++axis) {
		valid = valid && dims[axis] > 0;
	}
	for (int axis = 0; axis < 3; ++axis) {
		int max = std::max(1, dims[axis]);
		m_index[axis]->setRange(1, max);
		m_slider[axis]->setRange(1, max);
		if (valid && m_hasPendingIndex) {
			m_index[axis]->setValue(m_pendingIndex[axis] + 1);
		}
		m_slider[axis]->setValue(m_index[axis]->value());
		m_index[axis]->setEnabled(valid);
		m_slider[axis]->setEnabled(valid);
	}
	if (valid) {m_hasPendingIndex = false;}

	// Release the locator when the data it refers to is no longer shown.
	if (! valid || m_locatorData != Post3dAttributeSelection::data(g, kind())) {clearLocator();}

	if (! valid) {return nullptr;}
	return g;
}

void Post3dWindowAttributeBrowser::updateValues(v4Structured3dGrid* g)
{
	m_values->setRowCount(0);
	m_highlight->VisibilityOff();

	if (g == nullptr) {
		m_status->setText(tr("No structured 3D grid is available."));
		return;
	}

	auto z = zone();
	auto k = kind();
	auto dims = dimensions(g, k);
	auto ijk = currentIndex();
	vtkIdType id = index(dims, ijk);

	auto selected = Post3dAttributeSelection::geometry(g, k, ijk);
	double center[3] = {0, 0, 0};
	auto numPoints = selected->GetNumberOfPoints();
	for (vtkIdType n = 0; n < numPoints; ++n) {
		double xyz[3];
		selected->GetPoint(n, xyz);
		for (int axis = 0; axis < 3; ++axis) {
			center[axis] += xyz[axis] / numPoints;
		}
	}
	auto offset = m_window->dataModel()->projectData()->mainfile()->offset();
	center[0] += offset.x();
	center[1] += offset.y();

	addRow(tr("Index"), QString::number(id + 1));
	addRow("(I, J, K)", QString("(%1, %2, %3)").arg(ijk[0] + 1).arg(ijk[1] + 1).arg(ijk[2] + 1));
	for (int axis = 0; axis < 3; ++axis) {
		addRow(QString(QChar('X' + axis)), QString::number(center[axis], 'g', 15));
	}

	int count = 0;
	auto atts = attributes(g, k);
	auto gridType = z->gridType();
	for (int n = 0; atts != nullptr && n < atts->GetNumberOfArrays(); ++n) {
		auto array = atts->GetArray(n);
		if (array == nullptr || array->GetName() == nullptr) {continue;}
		if (id >= array->GetNumberOfTuples()) {continue;}

		std::string baseName = array->GetName();
		int numComponents = array->GetNumberOfComponents();
		for (int c = 0; c < numComponents; ++c) {
			std::string name = baseName;
			if (numComponents > 1) {
				if (c < 3) {
					name += std::string(1, static_cast<char>('X' + c));
				} else {
					name += "[" + std::to_string(c) + "]";
				}
			}
			double value = array->GetComponent(id, c);
			QString caption = QString::fromStdString(name);
			QString formatted = QString::number(value, 'g', 15);
			auto definition = gridType->output(name);
			if (definition != nullptr) {
				caption = gridType->outputCaption(name);
				formatted = definition->attributeBrowserValue(value).toString();
			}
			bool emphasis = (m_target == QString::fromStdString(baseName) || m_target == QString::fromStdString(name));
			addRow(caption, formatted, emphasis);
			++ count;
		}
	}

	if (count == 0) {
		m_status->setText(tr("No result attributes at this location. Coordinates are shown."));
	} else if (k == Node) {
		m_status->setText(tr("Coordinates are shown without Z exaggeration."));
	} else {
		m_status->setText(tr("Coordinates are the mean of the vertices, without Z exaggeration."));
	}

	auto mapper = vtkSmartPointer<vtkDataSetMapper>::New();
	mapper->SetInputData(selected);
	mapper->ScalarVisibilityOff();
	m_highlight->SetMapper(mapper);
	m_highlight->SetScale(1, 1, m_window->dataModel()->zScale());
	m_highlight->VisibilityOn();
}

void Post3dWindowAttributeBrowser::addRow(const QString& name, const QString& value, bool emphasis)
{
	int row = m_values->rowCount();
	m_values->insertRow(row);
	for (int col = 0; col < 2; ++col) {
		auto item = new QTableWidgetItem(col == 0 ? name : value);
		if (emphasis) {
			QFont f = item->font();
			f.setBold(true);
			item->setFont(f);
			item->setBackground(QColor(255, 245, 190));
		}
		m_values->setItem(row, col, item);
	}
}

void Post3dWindowAttributeBrowser::render()
{
	m_window->dataModel()->graphicsView()->render();
}

void Post3dWindowAttributeBrowser::pick(const QPoint& point)
{
	auto z = zone();
	auto g = grid();
	if (g == nullptr) {return;}

	// Restrict picking to the selected zone and data item. Do not pick legends,
	// the highlight overlay, or results from a different zone.
	auto item = m_window->dataModel()->attributeBrowserSelectedItem();
	auto selectedZone = zoneDataItemOf(item);
	if (selectedZone == nullptr || selectedZone->v4DataContainer() != z) {
		m_status->setText(tr("Select this zone in the object browser before clicking the view."));
		return;
	}

	auto picker = vtkSmartPointer<vtkCellPicker>::New();
	picker->SetTolerance(0.005);
	picker->PickFromListOn();
	std::function<void(GraphicsWindowDataItem*)> addActors = [&](GraphicsWindowDataItem* current) {
		auto actors = current->actorCollection();
		actors->InitTraversal();
		while (auto actor = actors->GetNextActor()) {
			if (actor->GetVisibility() && actor->GetPickable()) {
				picker->AddPickList(actor);
			}
		}
		for (auto child : current->childItems()) {
			addActors(child);
		}
	};
	addActors(item);
	if (picker->GetPickList()->GetNumberOfItems() == 0) {
		addActors(selectedZone);
	}

	auto v = m_window->dataModel()->graphicsView();
	double ratio = v->devicePixelRatioF();
	double x = point.x() * ratio;
	double y = v->GetRenderWindow()->GetSize()[1] - 1 - point.y() * ratio;
	if (! picker->Pick(x, y, 0, v->mainRenderer())) {
		m_status->setText(tr("No visible grid element was picked. Use I/J/K to select an internal element."));
		return;
	}

	double zScale = m_window->dataModel()->zScale();
	if (zScale == 0) {return;}

	double xyz[3], normal[3];
	picker->GetPickPosition(xyz);
	picker->GetPickNormal(normal);
	xyz[2] /= zScale;

	auto id = findElement(Post3dAttributeSelection::data(g, kind()), xyz, normal, zScale);
	if (id < 0) {return;}

	auto ijk = indices(dimensions(g, kind()), id);
	if (ijk[0] < 0) {return;}

	m_updating = true;
	for (int axis = 0; axis < 3; ++axis) {
		m_index[axis]->setValue(ijk[axis] + 1);
	}
	m_updating = false;
	refresh();
}

vtkIdType Post3dWindowAttributeBrowser::findElement(vtkDataSet* data, double xyz[3], double normal[3], double zScale)
{
	updateLocator(data);

	if (m_pointLocator != nullptr) {
		return m_pointLocator->FindClosestPoint(xyz);
	}
	if (m_cellLocator == nullptr) {return -1;}

	vtkIdType id = -1;
	if (kind() == Cell) {
		// The picked position is on a cell surface. Step slightly inside
		// against the surface normal to find the cell behind it.
		double step = std::max(1e-10, data->GetLength() * 1e-8);
		double inside[3] = {
			xyz[0] - step * normal[0],
			xyz[1] - step * normal[1],
			xyz[2] - step * normal[2] / zScale
		};
		id = m_cellLocator->FindCell(inside);
	}
	if (id < 0) {
		double closest[3], dist2;
		int subId;
		m_cellLocator->FindClosestPoint(xyz, closest, id, subId, dist2);
	}
	return id;
}

void Post3dWindowAttributeBrowser::updateLocator(vtkDataSet* data)
{
	auto k = kind();
	auto mtime = data->GetMTime();
	if (data == m_locatorData && mtime == m_locatorMTime && k == m_locatorKind) {return;}

	clearLocator();
	if (k == Node) {
		m_pointLocator = vtkSmartPointer<vtkPointLocator>::New();
		m_pointLocator->SetDataSet(data);
		m_pointLocator->BuildLocator();
	} else if (data->GetNumberOfCells() > 0) {
		m_cellLocator = vtkSmartPointer<vtkCellLocator>::New();
		m_cellLocator->SetDataSet(data);
		m_cellLocator->BuildLocator();
	}
	m_locatorData = data;
	m_locatorMTime = data->GetMTime();
	m_locatorKind = k;
}

void Post3dWindowAttributeBrowser::clearLocator()
{
	m_pointLocator = nullptr;
	m_cellLocator = nullptr;
	m_locatorData = nullptr;
	m_locatorMTime = 0;
}
