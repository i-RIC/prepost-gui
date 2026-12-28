#include "post3dattributeselection.h"

#include <guibase/vtkpointsetextended/vtkpolydataextended3d.h>
#include <guicore/grid/v4structured3dgrid.h>

#include <vtkCellData.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkUnstructuredGrid.h>

namespace Post3dAttributeSelection {

std::array<int, 3> dimensions(v4Structured3dGrid* grid, Kind kind)
{
	std::array<int, 3> dims {{
		static_cast<int>(grid->dimensionI()),
		static_cast<int>(grid->dimensionJ()),
		static_cast<int>(grid->dimensionK())
	}};
	if (kind == Node) {return dims;}

	// Cells have (n - 1) elements in every direction. Faces normal to an axis
	// keep n elements in that direction.
	for (int axis = 0; axis < 3; ++axis) {
		if (kind != IFace + axis) {
			-- dims[axis];
		}
	}
	return dims;
}

vtkIdType index(const std::array<int, 3>& dims, const std::array<int, 3>& ijk)
{
	for (int axis = 0; axis < 3; ++axis) {
		if (dims[axis] <= 0) {return -1;}
		if (ijk[axis] < 0 || ijk[axis] >= dims[axis]) {return -1;}
	}
	return ijk[0] + static_cast<vtkIdType>(dims[0]) * (ijk[1] + static_cast<vtkIdType>(dims[1]) * ijk[2]);
}

std::array<int, 3> indices(const std::array<int, 3>& dims, vtkIdType id)
{
	std::array<int, 3> invalid {{-1, -1, -1}};
	if (dims[0] <= 0 || dims[1] <= 0 || dims[2] <= 0) {return invalid;}

	vtkIdType sliceSize = static_cast<vtkIdType>(dims[0]) * dims[1];
	if (id < 0 || id >= sliceSize * dims[2]) {return invalid;}

	return {{
		static_cast<int>(id % dims[0]),
		static_cast<int>((id / dims[0]) % dims[1]),
		static_cast<int>(id / sliceSize)
	}};
}

vtkDataSet* data(v4Structured3dGrid* grid, Kind kind)
{
	switch (kind) {
	case IFace:
		return grid->vtkIFaceData()->concreteData();
	case JFace:
		return grid->vtkJFaceData()->concreteData();
	case KFace:
		return grid->vtkKFaceData()->concreteData();
	default:
		return grid->vtkConcreteData()->concreteData();
	}
}

vtkDataSetAttributes* attributes(v4Structured3dGrid* grid, Kind kind)
{
	auto ds = data(grid, kind);
	if (kind == Node) {return ds->GetPointData();}

	return ds->GetCellData();
}

vtkSmartPointer<vtkUnstructuredGrid> geometry(v4Structured3dGrid* grid, Kind kind, const std::array<int, 3>& ijk)
{
	auto result = vtkSmartPointer<vtkUnstructuredGrid>::New();
	if (index(dimensions(grid, kind), ijk) < 0) {return result;}

	// Corner offsets in VTK hexahedron order, and the corners that form
	// the I, J and K faces at the lower side of a cell.
	const int corners[8][3] = {
		{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
		{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}
	};
	const int faces[3][4] = {
		{0, 3, 7, 4},
		{0, 1, 5, 4},
		{0, 1, 2, 3}
	};

	int count = 4;
	int cellType = VTK_QUAD;
	if (kind == Node) {
		count = 1;
		cellType = VTK_VERTEX;
	} else if (kind == Cell) {
		count = 8;
		cellType = VTK_HEXAHEDRON;
	}

	auto gridData = grid->vtkConcreteData()->concreteData();
	auto points = vtkSmartPointer<vtkPoints>::New();
	points->SetDataTypeToDouble();
	vtkIdType ids[8];
	for (int n = 0; n < count; ++n) {
		int c = n;
		if (kind >= IFace) {
			c = faces[kind - IFace][n];
		}
		double xyz[3];
		auto pointId = grid->pointIndex(ijk[0] + corners[c][0], ijk[1] + corners[c][1], ijk[2] + corners[c][2]);
		gridData->GetPoint(pointId, xyz);
		ids[n] = points->InsertNextPoint(xyz);
	}
	result->SetPoints(points);
	result->InsertNextCell(cellType, count, ids);

	return result;
}

} // namespace Post3dAttributeSelection
