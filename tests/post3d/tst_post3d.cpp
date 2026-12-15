#include <post/post3d/post3dattributeselection.h>
#include <post/post3d/post3dwindowcellrangelistsettingeditwidget.h>
#include <post/post3d/post3dwindowcellrangesettingcontainer.h>
#include <post/post3d/post3dwindowcellrangesettingeditwidget.h>

#include <guicore/grid/v4structured3dgrid.h>
#include <guicore/scalarstocolors/colormapsettingcontainer.h>

#include <QCheckBox>
#include <QDomDocument>
#include <QListWidget>
#include <QtTest>
#include <QXmlStreamWriter>

#include <vtkAutoInit.h>
VTK_MODULE_INIT(vtkRenderingOpenGL2);

#include <vtkCellData.h>
#include <vtkDataSetAttributes.h>
#include <vtkDoubleArray.h>
#include <vtkGeometryFilter.h>
#include <vtkIntArray.h>
#include <vtkMapper.h>
#include <vtkNew.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolygon.h>
#include <vtkScalarsToColors.h>
#include <vtkSmartPointer.h>
#include <vtkStructuredGrid.h>
#include <vtkUnstructuredGrid.h>

#include <cmath>

namespace {

/// Builds a structured grid with n x n x n points. When leftHanded is true,
/// Y coordinate is mirrored, so that (I, J, K) becomes left-handed.
vtkSmartPointer<vtkStructuredGrid> buildGrid(int n, bool leftHanded)
{
	auto grid = vtkSmartPointer<vtkStructuredGrid>::New();
	vtkNew<vtkPoints> points;
	double ySign = leftHanded ? -1 : 1;
	for (int k = 0; k < n; ++k) {
		for (int j = 0; j < n; ++j) {
			for (int i = 0; i < n; ++i) {
				points->InsertNextPoint(i, ySign * j, k);
			}
		}
	}
	grid->SetDimensions(n, n, n);
	grid->SetPoints(points);
	return grid;
}

} // namespace

class TestPost3d : public QObject
{
	Q_OBJECT

private slots:
	void interiorCells();
	void settingXml();
	void rangeEditors();
	void nonZeroRange();
	void faceOrientation_data();
	void faceOrientation();
	void attributeSelection();
};

void TestPost3d::interiorCells()
{
	Post3dWindowCellRangeSettingContainer s;
	QVERIFY2(! s.drawInterior, "Default must be OFF");
	s.iMax = 2;
	s.jMax = 2;
	s.kMax = 2;

	auto grid = buildGrid(4, false);
	vtkNew<vtkIntArray> scalars;
	scalars->SetName("Obstacle_Cell");
	for (int n = 0; n < 27; ++n) {
		scalars->InsertNextValue(n == 13 ? 1 : 0);
	}
	grid->GetCellData()->SetScalars(scalars);

	// Value 0 is transparent, and value 1 is opaque red.
	ColorMapSettingContainer colors;
	colors.transitionMode = ColorMapSettingContainer::TransitionMode::Discrete;
	colors.valueMode = ColorMapSettingContainer::ValueMode::Absolute;
	colors.colorTableMinValue = 0;
	colors.colors.clear();
	colors.colors.push_back(ColorMapSettingValueColorPairContainer(0.5, QColor(0, 0, 255)));
	colors.colors.back().transparent = true;
	colors.colors.push_back(ColorMapSettingValueColorPairContainer(1, QColor(255, 0, 0)));

	for (int mode = 0; mode < 2; ++mode) {
		s.drawInterior = (mode != 0);
		auto data = s.extractRenderingRegion(grid);

		vtkNew<vtkGeometryFilter> geom;
		geom->SetInputData(data);
		geom->Update();
		// 27 cells x 6 faces when disconnected, 9 x 6 faces on the boundary otherwise.
		QCOMPARE(geom->GetOutput()->GetNumberOfCells(), static_cast<vtkIdType>(mode ? 162 : 54));

		auto mapper = colors.buildCellDataMapper(data, false);
		mapper->Update();
		// The internal obstacle is visible through the transparent cells only when the interior is drawn.
		QCOMPARE(mapper->GetInput()->GetNumberOfCells(), static_cast<vtkIdType>(mode ? 6 : 0));
		if (mode) {
			auto value = mapper->GetInput()->GetCellData()->GetScalars()->GetTuple1(0);
			auto mapped = mapper->GetLookupTable()->MapValue(value);
			QCOMPARE(static_cast<int>(mapped[0]), 255);
			QCOMPARE(static_cast<int>(mapped[1]), 0);
			QCOMPARE(static_cast<int>(mapped[2]), 0);
			QCOMPARE(static_cast<int>(mapped[3]), 255);
		}
		mapper->Delete();
		data->Delete();
	}
}

void TestPost3d::settingXml()
{
	Post3dWindowCellRangeSettingContainer s;
	s.iMax = 2;
	s.drawInterior = true;

	QString xml;
	QXmlStreamWriter w(&xml);
	w.writeStartElement("Range");
	s.save(w);
	w.writeEndElement();

	QDomDocument doc;
	QVERIFY(doc.setContent(xml));
	Post3dWindowCellRangeSettingContainer loaded;
	loaded.load(doc.documentElement());
	QVERIFY(loaded.drawInterior);
	QCOMPARE(loaded.iMax.value(), 2);

	// Projects saved before the option was added
	doc.setContent(QString("<Range iMax=\"2\"/>"));
	loaded.load(doc.documentElement());
	QVERIFY2(! loaded.drawInterior, "Legacy XML resets to OFF");
}

void TestPost3d::rangeEditors()
{
	Post3dWindowCellRangeSettingContainer on;
	on.iMax = 2;
	on.jMax = 2;
	on.kMax = 2;
	on.drawInterior = true;
	Post3dWindowCellRangeSettingContainer off = on;
	off.drawInterior = false;

	int dims[] = {4, 4, 4};
	Post3dWindowCellRangeSettingEditWidget editor;
	editor.setDimensions(dims);
	editor.setInteriorOptionVisible(true);
	editor.setSetting(on);
	auto box = editor.findChild<QCheckBox*>("drawInteriorCheckBox");
	QVERIFY(box != nullptr);
	QVERIFY2(box->isChecked(), "Editor restores ON");
	box->setChecked(false);
	QVERIFY2(! editor.setting().drawInterior, "Editor reads OFF");

	Post3dWindowCellRangeListSettingEditWidget ranges;
	ranges.setDimensions(dims);
	ranges.setInteriorOptionVisible(true);
	ranges.setRanges({on, off});
	auto list = ranges.findChild<QListWidget*>("rangeListWidget");
	QVERIFY(list != nullptr);
	auto rangeBox = ranges.findChild<QCheckBox*>("drawInteriorCheckBox");
	QVERIFY(rangeBox != nullptr);

	list->setCurrentRow(1);
	QVERIFY2(! rangeBox->isChecked(), "Range 2 independently OFF");
	list->setCurrentRow(0);
	QVERIFY2(rangeBox->isChecked(), "Range 1 remains ON");

	auto restored = ranges.ranges();
	QCOMPARE(static_cast<int>(restored.size()), 2);
	QVERIFY(restored[0].drawInterior);
	QVERIFY(! restored[1].drawInterior);
}

void TestPost3d::nonZeroRange()
{
	auto grid = buildGrid(4, false);
	vtkNew<vtkIntArray> scalars;
	scalars->SetName("Obstacle_Cell");
	for (int n = 0; n < 27; ++n) {
		scalars->InsertNextValue(n == 13 ? 1 : 0);
	}
	grid->GetCellData()->SetScalars(scalars);

	Post3dWindowCellRangeSettingContainer s;
	s.drawInterior = true;
	s.iMin = 1;
	s.iMax = 1;
	s.jMin = 1;
	s.jMax = 1;
	s.kMin = 1;
	s.kMax = 1;

	auto selected = s.extractRenderingRegion(grid);
	QCOMPARE(selected->GetNumberOfCells(), static_cast<vtkIdType>(1));
	QCOMPARE(selected->GetCellData()->GetScalars()->GetTuple1(0), 1.0);

	// Interior geometry is not shrunk.
	double bounds[6];
	selected->GetBounds(bounds);
	QCOMPARE(bounds[0], 1.0);
	QCOMPARE(bounds[1], 2.0);
	QCOMPARE(bounds[2], 1.0);
	QCOMPARE(bounds[3], 2.0);
	QCOMPARE(bounds[4], 1.0);
	QCOMPARE(bounds[5], 2.0);
	selected->Delete();
}

void TestPost3d::faceOrientation_data()
{
	QTest::addColumn<bool>("leftHanded");

	QTest::newRow("right-handed") << false;
	QTest::newRow("left-handed") << true;
}

void TestPost3d::faceOrientation()
{
	QFETCH(bool, leftHanded);

	// The culling mode of the cell contour depends on this: faces of right-handed
	// cells must be oriented outward, and those of left-handed cells inward.
	// A grid with only one cell
	auto grid = buildGrid(2, leftHanded);
	Post3dWindowCellRangeSettingContainer s;
	s.drawInterior = true;
	QCOMPARE(s.isRegionRightHanded(grid), ! leftHanded);

	auto data = s.extractRenderingRegion(grid);
	vtkNew<vtkGeometryFilter> geom;
	geom->SetInputData(data);
	geom->Update();
	data->Delete();

	double cellCenter[3] = {0.5, leftHanded ? -0.5 : 0.5, 0.5};
	auto polyData = geom->GetOutput();
	QCOMPARE(polyData->GetNumberOfCells(), static_cast<vtkIdType>(6));
	for (vtkIdType faceId = 0; faceId < polyData->GetNumberOfCells(); ++faceId) {
		auto facePoints = polyData->GetCell(faceId)->GetPoints();
		double normal[3];
		vtkPolygon::ComputeNormal(facePoints, normal);

		double faceCenter[3] = {0, 0, 0};
		auto numPoints = facePoints->GetNumberOfPoints();
		for (vtkIdType n = 0; n < numPoints; ++n) {
			double p[3];
			facePoints->GetPoint(n, p);
			for (int axis = 0; axis < 3; ++axis) {
				faceCenter[axis] += p[axis] / numPoints;
			}
		}
		double dot = 0;
		for (int axis = 0; axis < 3; ++axis) {
			dot += normal[axis] * (faceCenter[axis] - cellCenter[axis]);
		}
		if (leftHanded) {
			QVERIFY2(dot < 0, "Faces of left-handed cells are oriented inward");
		} else {
			QVERIFY2(dot > 0, "Faces of right-handed cells are oriented outward");
		}
	}
}

void TestPost3d::attributeSelection()
{
	using namespace Post3dAttributeSelection;

	v4Structured3dGrid grid;
	grid.setDimensions(4, 3, 5);
	auto points = grid.vtkConcreteData()->concreteData()->GetPoints();
	for (int k = 0; k < 5; ++k) {
		for (int j = 0; j < 3; ++j) {
			for (int i = 0; i < 4; ++i) {
				points->SetPoint(grid.pointIndex(i, j, k), 2 * i + 0.1 * j, 3 * j + 0.2 * k, 4 * k);
			}
		}
	}

	const int expected[5][3] = {{4, 3, 5}, {3, 2, 4}, {4, 2, 4}, {3, 3, 4}, {3, 2, 5}};
	for (int type = 0; type < 5; ++type) {
		auto kind = static_cast<Kind> (type);
		auto dims = dimensions(&grid, kind);
		for (int axis = 0; axis < 3; ++axis) {
			QCOMPARE(dims[axis], expected[type][axis]);
		}

		auto atts = attributes(&grid, kind);
		vtkNew<vtkDoubleArray> values;
		values->SetName("TestValue");
		vtkIdType count = static_cast<vtkIdType>(dims[0]) * dims[1] * dims[2];
		for (vtkIdType id = 0; id < count; ++id) {
			values->InsertNextValue(10000 * type + id);
		}
		atts->AddArray(values);

		for (vtkIdType id = 0; id < count; ++id) {
			auto p = indices(dims, id);
			QCOMPARE(index(dims, p), id);

			vtkIdType native = 0;
			switch (kind) {
			case Node:
				native = grid.pointIndex(p[0], p[1], p[2]);
				break;
			case Cell:
				native = grid.cellIndex(p[0], p[1], p[2]);
				break;
			case IFace:
				native = grid.iFaceIndex(p[0], p[1], p[2]);
				break;
			case JFace:
				native = grid.jFaceIndex(p[0], p[1], p[2]);
				break;
			case KFace:
				native = grid.kFaceIndex(p[0], p[1], p[2]);
				break;
			}
			QCOMPARE(native, id);

			auto geo = geometry(&grid, kind, p);
			QCOMPARE(geo->GetNumberOfCells(), static_cast<vtkIdType>(1));
			vtkIdType expectedPoints = 4;
			if (kind == Node) {
				expectedPoints = 1;
			} else if (kind == Cell) {
				expectedPoints = 8;
			}
			QCOMPARE(geo->GetNumberOfPoints(), expectedPoints);

			double p0[3];
			geo->GetPoint(0, p0);
			QVERIFY(std::abs(p0[0] - (2 * p[0] + 0.1 * p[1])) < 1e-6);
			QCOMPARE(attributes(&grid, kind)->GetArray("TestValue")->GetTuple1(id), static_cast<double>(10000 * type + id));
		}

		QCOMPARE(index(dims, {{dims[0], 0, 0}}), static_cast<vtkIdType>(-1));
		QCOMPARE(indices(dims, count)[0], -1);
		QCOMPARE(geometry(&grid, kind, {{-1, 0, 0}})->GetNumberOfCells(), static_cast<vtkIdType>(0));

		// Values updated (for example, by a time step change) are read directly.
		atts->GetArray("TestValue")->SetTuple1(0, 999);
		QCOMPARE(attributes(&grid, kind)->GetArray("TestValue")->GetTuple1(0), 999.0);
	}
}

QTEST_MAIN(TestPost3d)

#include "tst_post3d.moc"
