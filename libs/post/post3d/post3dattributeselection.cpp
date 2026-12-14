#include "post3dattributeselection.h"
#include <guicore/grid/v4structured3dgrid.h>
#include <guibase/vtkpointsetextended/vtkpolydataextended3d.h>
#include <vtkCellData.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkUnstructuredGrid.h>

namespace Post3dAttributeSelection {
std::array<int, 3> dimensions(v4Structured3dGrid* grid, Kind kind)
{
	std::array<int, 3> d {{static_cast<int>(grid->dimensionI()), static_cast<int>(grid->dimensionJ()), static_cast<int>(grid->dimensionK())}};
	if (kind != Node) {
		for (int axis = 0; axis < 3; ++axis) {
			if (kind != IFace + axis) {--d[axis];}
		}
	}
	return d;
}
vtkIdType index(const std::array<int, 3>& d, const std::array<int, 3>& p)
{
	for (int a = 0; a < 3; ++a) {if (d[a] <= 0 || p[a] < 0 || p[a] >= d[a]) {return -1;}}
	return p[0] + static_cast<vtkIdType>(d[0]) * (p[1] + static_cast<vtkIdType>(d[1]) * p[2]);
}
std::array<int, 3> indices(const std::array<int, 3>& d, vtkIdType id)
{
	if (d[0] <= 0 || d[1] <= 0 || d[2] <= 0 || id < 0 || id >= static_cast<vtkIdType>(d[0]) * d[1] * d[2]) {return {{-1, -1, -1}};}
	return {{static_cast<int>(id % d[0]), static_cast<int>((id / d[0]) % d[1]), static_cast<int>(id / (static_cast<vtkIdType>(d[0]) * d[1]))}};
}
vtkDataSet* data(v4Structured3dGrid* grid, Kind kind)
{
	switch (kind) {
	case IFace: return grid->vtkIFaceData()->concreteData();
	case JFace: return grid->vtkJFaceData()->concreteData();
	case KFace: return grid->vtkKFaceData()->concreteData();
	default: return grid->vtkConcreteData()->concreteData();
	}
}
vtkDataSetAttributes* attributes(v4Structured3dGrid* grid, Kind kind)
{
	auto ds = data(grid, kind);
	if (kind == Node) {return ds->GetPointData();}
	return ds->GetCellData();
}
vtkSmartPointer<vtkUnstructuredGrid> geometry(v4Structured3dGrid* grid, Kind kind, const std::array<int, 3>& p)
{
	auto result = vtkSmartPointer<vtkUnstructuredGrid>::New();
	if (index(dimensions(grid, kind), p) < 0) {return result;}
	const int corners[8][3] = {{0,0,0},{1,0,0},{1,1,0},{0,1,0},{0,0,1},{1,0,1},{1,1,1},{0,1,1}};
	const int faces[3][4] = {{0,3,7,4},{0,1,5,4},{0,1,2,3}};
	auto points = vtkSmartPointer<vtkPoints>::New();
	points->SetDataTypeToDouble();
	int count = kind == Node ? 1 : kind == Cell ? 8 : 4;
	vtkIdType ids[8];
	for (int n = 0; n < count; ++n) {
		int c = kind >= IFace ? faces[kind - IFace][n] : n;
		double xyz[3];
		grid->vtkConcreteData()->concreteData()->GetPoint(grid->pointIndex(p[0] + corners[c][0], p[1] + corners[c][1], p[2] + corners[c][2]), xyz);
		ids[n] = points->InsertNextPoint(xyz);
	}
	result->SetPoints(points);
	result->InsertNextCell(kind == Node ? VTK_VERTEX : kind == Cell ? VTK_HEXAHEDRON : VTK_QUAD, count, ids);
	return result;
}
}
