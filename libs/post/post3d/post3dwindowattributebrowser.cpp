#include "post3dwindowattributebrowser.h"
#include "post3dwindow.h"
#include "post3dwindowdatamodel.h"
#include "post3dwindowgraphicsview.h"
#include "datamodel/post3dwindowzonedataitem.h"
#include "datamodel/post3dwindowcellcontourgroupdataitem.h"
#include "datamodel/post3dwindowcellcontourgrouptopdataitem.h"
#include "datamodel/post3dwindowcontourgroupdataitem.h"
#include "datamodel/post3dwindowfacecontourgroupdataitem.h"
#include "datamodel/post3dwindowfacecontourgrouptopdataitem.h"

#include <guibase/objectbrowserview.h>
#include <guicore/grid/v4structured3dgrid.h>
#include <guicore/datamodel/propertybrowserview.h>
#include <guicore/postcontainer/postsolutioninfo.h>
#include <guicore/postcontainer/v4postzonedatacontainer.h>
#include <guicore/postcontainer/v4solutiongrid.h>
#include <guicore/project/projectdata.h>
#include <guicore/project/projectmainfile.h>
#include <guicore/solverdef/solverdefinitiongridoutput.h>
#include <misc/xmlsupport.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDomElement>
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
#include <cmath>
#include <functional>

using namespace Post3dAttributeSelection;

Post3dWindowAttributeBrowser::Post3dWindowAttributeBrowser(Post3dWindow* window) :
	PropertyBrowser(window), m_window(window), m_pressedForPick(false), m_updating(false),
	m_highlight(vtkSmartPointer<vtkActor>::New()), m_overlay(vtkSmartPointer<vtkRenderer>::New())
{
	setObjectName("Post3dAttributeBrowser");
	// Keep the base browser view alive for the existing WindowWithPropertyBrowser
	// interface; 3D requires its own XYZ and I/J/K editor.
	view()->setParent(this);
	view()->hide();
	auto panel = new QWidget(this);
	auto layout = new QGridLayout(panel);
	m_zone = new QComboBox(panel); m_zone->setObjectName("attributeZone");
	m_kind = new QComboBox(panel); m_kind->setObjectName("attributeLocation");
	m_kind->addItems({tr("Grid point"), tr("Cell"), tr("I-direction face"), tr("J-direction face"), tr("K-direction face")});
	layout->addWidget(new QLabel(tr("Zone"), panel), 0, 0); layout->addWidget(m_zone, 0, 1, 1, 2);
	layout->addWidget(new QLabel(tr("Location"), panel), 1, 0); layout->addWidget(m_kind, 1, 1, 1, 2);
	for (int a = 0; a < 3; ++a) {
		QString label = QString(QChar('I' + a));
		m_slider[a] = new QSlider(Qt::Horizontal, panel); m_slider[a]->setRange(1, 1);
		m_index[a] = new QSpinBox(panel); m_index[a]->setRange(1, 1);
		m_index[a]->setObjectName("attributeIndex" + label);
		m_slider[a]->setObjectName("attributeSlider" + label);
		layout->addWidget(new QLabel(label, panel), 2 + a, 0);
		layout->addWidget(m_slider[a], 2 + a, 1); layout->addWidget(m_index[a], 2 + a, 2);
		connect(m_slider[a], &QSlider::valueChanged, m_index[a], &QSpinBox::setValue);
		connect(m_index[a], QOverload<int>::of(&QSpinBox::valueChanged), this, [this, a](int value) {
			m_slider[a]->setValue(value); if (!m_updating) {refresh();}
		});
	}
	m_mouseSelection = new QCheckBox(tr("Select by clicking the view"), panel); m_mouseSelection->setChecked(true);
	layout->addWidget(m_mouseSelection, 5, 0, 1, 3);
	m_status = new QLabel(panel); m_status->setWordWrap(true); layout->addWidget(m_status, 6, 0, 1, 3);
	m_values = new QTableWidget(0, 2, panel); m_values->setObjectName("attributeValues");
	m_values->setHorizontalHeaderLabels({tr("Attribute"), tr("Value")});
	m_values->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_values->verticalHeader()->hide(); m_values->horizontalHeader()->setStretchLastSection(true);
	m_values->setColumnWidth(0, 165); layout->addWidget(m_values, 7, 0, 1, 3);
	layout->setRowStretch(7, 1); setWidget(panel); setMinimumWidth(300);

	auto v = window->dataModel()->graphicsView();
	auto rw = v->GetRenderWindow(); rw->SetNumberOfLayers(std::max(2, rw->GetNumberOfLayers()));
	m_overlay->SetLayer(1); m_overlay->InteractiveOff();
	m_overlay->SetActiveCamera(v->mainRenderer()->GetActiveCamera());
	m_overlay->PreserveDepthBufferOff(); // Show internal selections through the surrounding cells.
	m_overlay->AddActor(m_highlight); rw->AddRenderer(m_overlay);
	m_highlight->PickableOff(); m_highlight->VisibilityOff();
	m_highlight->GetProperty()->SetColor(1, 0, 1);
	m_highlight->GetProperty()->SetRepresentationToWireframe();
	m_highlight->GetProperty()->SetLineWidth(3);
	m_highlight->GetProperty()->SetPointSize(12);
	m_highlight->GetProperty()->LightingOff();
	v->installEventFilter(this);
	connect(m_kind, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {m_target.clear(); refresh();});
	connect(m_zone, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {m_target.clear(); refresh();});
	connect(this, &QDockWidget::visibilityChanged, this, [this](bool) {refresh();});
	connect(window->dataModel()->postSolutionInfo(), &PostSolutionInfo::updated, this, &Post3dWindowAttributeBrowser::refresh, Qt::QueuedConnection);
	connect(window->dataModel()->postSolutionInfo(), &PostSolutionInfo::currentStepUpdated, this, &Post3dWindowAttributeBrowser::refresh);
	connect(window->dataModel()->objectBrowserView(), &ObjectBrowserView::selectionChanged, this, &Post3dWindowAttributeBrowser::syncSelection, Qt::QueuedConnection);
	connect(window->dataModel()->objectBrowserView(), &ObjectBrowserView::itemSelected, this, [this]() {syncSelection();}, Qt::QueuedConnection);
	refresh();
}

Post3dWindowAttributeBrowser::~Post3dWindowAttributeBrowser()
{
	auto v = m_window->dataModel()->graphicsView();
	v->removeEventFilter(this); v->GetRenderWindow()->RemoveRenderer(m_overlay);
}

Kind Post3dWindowAttributeBrowser::kind() const {return static_cast<Kind>(m_kind->currentIndex());}

v4PostZoneDataContainer* Post3dWindowAttributeBrowser::zone() const
{
	for (auto z : m_window->dataModel()->postSolutionInfo()->v4ZoneContainers3D()) {
		if (QString::fromStdString(z->zoneName()) == m_zone->currentData().toString()) {return z;}
	}
	return nullptr;
}

void Post3dWindowAttributeBrowser::syncSelection()
{
	int location = -1; QString target; QString zoneName;
	auto item = m_window->dataModel()->attributeBrowserSelectedItem();
	while (item) {
		if (auto group = dynamic_cast<Post3dWindowCellContourGroupDataItem*>(item)) {target = QString::fromStdString(group->target());}
		if (dynamic_cast<Post3dWindowCellContourGroupTopDataItem*>(item)) {location = Cell;}
		if (auto group = dynamic_cast<Post3dWindowContourGroupDataItem*>(item)) {target = QString::fromStdString(group->target()); location = Node;}
		if (auto group = dynamic_cast<Post3dWindowFaceContourGroupDataItem*>(item)) {target = QString::fromStdString(group->target());}
		if (auto top = dynamic_cast<Post3dWindowFaceContourGroupTopDataItem*>(item)) {
			location = top->position() == v4SolutionGrid::Position::IFace ? IFace : top->position() == v4SolutionGrid::Position::JFace ? JFace : KFace;
		}
		if (auto z = dynamic_cast<Post3dWindowZoneDataItem*>(item)) {zoneName = QString::fromStdString(z->zoneName()); break;}
		item = dynamic_cast<GraphicsWindowDataItem*>(item->parent());
	}
	if (zoneName.isEmpty()) {return;}
	refresh(); // Populate available zones before selecting by name.
	QSignalBlocker zoneBlock(m_zone), kindBlock(m_kind);
	int row = m_zone->findData(zoneName); if (row >= 0) {m_zone->setCurrentIndex(row);}
	if (location < 0) {location = Node;}
	m_kind->setCurrentIndex(location); m_target = target;
	refresh();
}

void Post3dWindowAttributeBrowser::addRow(const QString& name, const QString& value, bool emphasis)
{
	int row = m_values->rowCount(); m_values->insertRow(row);
	for (int col = 0; col < 2; ++col) {
		auto item = new QTableWidgetItem(col == 0 ? name : value);
		if (emphasis) {QFont f = item->font(); f.setBold(true); item->setFont(f); item->setBackground(QColor(255, 245, 190));}
		m_values->setItem(row, col, item);
	}
}

void Post3dWindowAttributeBrowser::refresh()
{
	if (m_updating) {return;}
	m_updating = true;
	QString previous = m_zone->currentData().toString();
	{
		QSignalBlocker block(m_zone); m_zone->clear();
		for (auto z : m_window->dataModel()->postSolutionInfo()->v4ZoneContainers3D()) {
			m_zone->addItem(z->caption(), QString::fromStdString(z->zoneName()));
		}
		int row = m_zone->findData(previous); if (row >= 0) {m_zone->setCurrentIndex(row);}
	}
	m_values->setRowCount(0); m_highlight->VisibilityOff();
	auto z = zone();
	auto grid = z && z->gridData() ? dynamic_cast<v4Structured3dGrid*>(z->gridData()->grid()) : nullptr;
	bool valid = grid && grid->nodeCount() > 0;
	std::array<int, 3> dims {{0,0,0}}, ijk;
	if (valid) {dims = dimensions(grid, kind());}
	for (int a = 0; a < 3; ++a) {
		valid = valid && dims[a] > 0;
		m_index[a]->setRange(1, std::max(1, dims[a])); m_slider[a]->setRange(1, std::max(1, dims[a]));
		m_slider[a]->setValue(m_index[a]->value()); ijk[a] = m_index[a]->value() - 1;
	}
	for (int a = 0; a < 3; ++a) {m_index[a]->setEnabled(valid); m_slider[a]->setEnabled(valid);}
	if (!valid) {
		m_status->setText(tr("No structured 3D grid is available."));
		m_updating = false; m_window->dataModel()->graphicsView()->render(); return;
	}
	vtkIdType id = index(dims, ijk);
	auto selected = Post3dAttributeSelection::geometry(grid, kind(), ijk);
	double center[3] = {0,0,0};
	for (vtkIdType n = 0; n < selected->GetNumberOfPoints(); ++n) {
		double xyz[3]; selected->GetPoint(n, xyz);
		for (int a = 0; a < 3; ++a) {center[a] += xyz[a] / selected->GetNumberOfPoints();}
	}
	auto offset = m_window->dataModel()->projectData()->mainfile()->offset();
	center[0] += offset.x(); center[1] += offset.y();
	addRow(tr("Index"), QString::number(id + 1));
	addRow("(I, J, K)", QString("(%1, %2, %3)").arg(ijk[0]+1).arg(ijk[1]+1).arg(ijk[2]+1));
	for (int a = 0; a < 3; ++a) {addRow(QString(QChar('X'+a)), QString::number(center[a], 'g', 15));}
	auto atts = attributes(grid, kind()); int count = 0;
	if (atts) {for (int n = 0; n < atts->GetNumberOfArrays(); ++n) {
		auto array = atts->GetArray(n);
		if (!array || !array->GetName() || id >= array->GetNumberOfTuples()) {continue;}
		std::string base = array->GetName();
		for (int c = 0; c < array->GetNumberOfComponents(); ++c) {
			std::string name = base;
			if (array->GetNumberOfComponents() > 1) {name += c < 3 ? std::string(1, 'X'+c) : "[" + std::to_string(c) + "]";}
			auto definition = z->gridType()->output(name);
			double value = array->GetComponent(id, c);
			QString caption = definition ? z->gridType()->outputCaption(name) : QString::fromStdString(name);
			QString formatted = definition ? definition->attributeBrowserValue(value).toString() : QString::number(value, 'g', 15);
			addRow(caption, formatted, m_target == QString::fromStdString(base) || m_target == QString::fromStdString(name)); ++count;
		}
	}}
	m_status->setText(count == 0 ? tr("No result attributes at this location. Coordinates are shown.") :
		kind() == Node ? tr("Coordinates are shown without Z exaggeration.") : tr("Coordinates are the mean of the vertices, without Z exaggeration."));
	auto mapper = vtkSmartPointer<vtkDataSetMapper>::New(); mapper->SetInputData(selected); mapper->ScalarVisibilityOff();
	m_highlight->SetMapper(mapper); m_highlight->SetScale(1, 1, m_window->dataModel()->zScale());
	m_highlight->SetVisibility(isVisible());
	m_updating = false; m_window->dataModel()->graphicsView()->render();
}

bool Post3dWindowAttributeBrowser::eventFilter(QObject* watched, QEvent* event)
{
	if (watched == m_window->dataModel()->graphicsView() && isVisible() && m_mouseSelection->isChecked()) {
		if (event->type() == QEvent::MouseButtonPress) {
			auto mouse = static_cast<QMouseEvent*>(event);
			m_pressedForPick = mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::NoModifier;
			m_pressed = mouse->pos();
		} else if (event->type() == QEvent::MouseButtonRelease) {
			auto mouse = static_cast<QMouseEvent*>(event);
			if (m_pressedForPick && mouse->button() == Qt::LeftButton && (mouse->pos() - m_pressed).manhattanLength() <= QApplication::startDragDistance()) {pick(mouse->pos());}
			m_pressedForPick = false;
		}
	}
	return PropertyBrowser::eventFilter(watched, event); // Preserve camera/legend interaction.
}

void Post3dWindowAttributeBrowser::pick(const QPoint& point)
{
	auto z = zone();
	auto grid = z && z->gridData() ? dynamic_cast<v4Structured3dGrid*>(z->gridData()->grid()) : nullptr;
	if (!grid) {return;}
	auto v = m_window->dataModel()->graphicsView();
	auto picker = vtkSmartPointer<vtkCellPicker>::New(); picker->SetTolerance(0.005); picker->PickFromListOn();
	// Restrict picking to the selected zone and data item. Do not pick legends,
	// the highlight overlay, or results from a different zone.
	auto item = m_window->dataModel()->attributeBrowserSelectedItem();
	auto ancestor = item; Post3dWindowZoneDataItem* selectedZone = nullptr;
	while (ancestor) {if ((selectedZone = dynamic_cast<Post3dWindowZoneDataItem*>(ancestor))) {break;} ancestor = dynamic_cast<GraphicsWindowDataItem*>(ancestor->parent());}
	if (!selectedZone || selectedZone->v4DataContainer() != z) {
		m_status->setText(tr("Select this zone in the object browser before clicking the view.")); return;
	}
	std::function<void(GraphicsWindowDataItem*)> add = [&](GraphicsWindowDataItem* current) {
		auto actors = current->actorCollection(); actors->InitTraversal();
		while (auto actor = actors->GetNextActor()) {if (actor->GetVisibility() && actor->GetPickable()) {picker->AddPickList(actor);}}
		for (auto child : current->childItems()) {add(child);}
	};
	add(item);
	if (picker->GetPickList()->GetNumberOfItems() == 0) {add(selectedZone);}
	double ratio = v->devicePixelRatioF();
	if (!picker->Pick(point.x()*ratio, v->GetRenderWindow()->GetSize()[1]-1-point.y()*ratio, 0, v->mainRenderer())) {
		m_status->setText(tr("No visible grid element was picked. Use I/J/K to select an internal element.")); return;
	}
	double xyz[3]; picker->GetPickPosition(xyz);
	double scale = m_window->dataModel()->zScale(); if (scale == 0) {return;} xyz[2] /= scale;
	vtkIdType id = -1;
	auto ds = Post3dAttributeSelection::data(grid, kind());
	if (kind() == Node) {
		auto locator = vtkSmartPointer<vtkPointLocator>::New(); locator->SetDataSet(ds); locator->BuildLocator(); id = locator->FindClosestPoint(xyz);
	} else if (ds->GetNumberOfCells() > 0) {
		auto locator = vtkSmartPointer<vtkCellLocator>::New(); locator->SetDataSet(ds); locator->BuildLocator();
		if (kind() == Cell) {
			double normal[3]; picker->GetPickNormal(normal);
			double step = std::max(1e-10, ds->GetLength()*1e-8);
			double inside[3] = {xyz[0]-step*normal[0], xyz[1]-step*normal[1], xyz[2]-step*normal[2]/scale};
			id = locator->FindCell(inside);
		}
		if (id < 0) {double closest[3], dist; int sub; locator->FindClosestPoint(xyz, closest, id, sub, dist);}
	}
	if (id < 0) {return;}
	auto p = indices(dimensions(grid, kind()), id); if (p[0] < 0) {return;}
	m_updating = true; for (int a = 0; a < 3; ++a) {m_index[a]->setValue(p[a]+1);} m_updating = false;
	refresh();
}

void Post3dWindowAttributeBrowser::hideEvent(QHideEvent* event)
{
	m_highlight->VisibilityOff(); QDockWidget::hideEvent(event);
}

void Post3dWindowAttributeBrowser::load(const QDomNode& node)
{
	m_updating = true;
	m_kind->setCurrentIndex(std::max(0, std::min(4, iRIC::getIntAttribute(node, "attributeLocation", 0))));
	m_updating = false; refresh();
	m_updating = true;
	for (int a = 0; a < 3; ++a) {m_index[a]->setValue(iRIC::getIntAttribute(node, QString("attribute%1").arg(QChar('I'+a)), 1));}
	m_mouseSelection->setChecked(iRIC::getBooleanAttribute(node, "attributeMouseSelection", true));
	m_updating = false; setVisible(iRIC::getBooleanAttribute(node, "attributeBrowserVisible", true)); refresh();
}
void Post3dWindowAttributeBrowser::save(QXmlStreamWriter& writer) const
{
	iRIC::setBooleanAttribute(writer, "attributeBrowserVisible", !isHidden());
	iRIC::setIntAttribute(writer, "attributeLocation", m_kind->currentIndex());
	iRIC::setBooleanAttribute(writer, "attributeMouseSelection", m_mouseSelection->isChecked());
	for (int a = 0; a < 3; ++a) {iRIC::setIntAttribute(writer, QString("attribute%1").arg(QChar('I'+a)), m_index[a]->value());}
}
