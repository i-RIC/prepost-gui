#include "post3dwindowcellrangesettingcontainer.h"

#include <vtkSmartPointer.h>
#include <vtkExtractGrid.h>
#include <vtkShrinkFilter.h>
#include <vtkStructuredGrid.h>
#include <vtkUnstructuredGrid.h>

#include <algorithm>

Post3dWindowCellRangeSettingContainer::Post3dWindowCellRangeSettingContainer() :
	CompositeContainer({&drawInterior, &enabled, &iMin, &iMax, &jMin, &jMax, &kMin, &kMax}),
	enabled {"enabled", true},
	drawInterior {"drawInterior", false},
	iMin {"iMin"},
	iMax {"iMax"},
	jMin {"jMin"},
	jMax {"jMax"},
	kMin {"kMin"},
	kMax {"kMax"}
{}

Post3dWindowCellRangeSettingContainer::Post3dWindowCellRangeSettingContainer(const Post3dWindowCellRangeSettingContainer& c) :
	Post3dWindowCellRangeSettingContainer()
{
	copyValue(c);
}

Post3dWindowCellRangeSettingContainer::~Post3dWindowCellRangeSettingContainer()
{}

vtkStructuredGrid* Post3dWindowCellRangeSettingContainer::extractRegion(vtkStructuredGrid* grid)
{
	auto eGrid = vtkSmartPointer<vtkExtractGrid>::New();
	eGrid->SetInputData(grid);
	eGrid->SetVOI(iMin, iMax + 1, jMin, jMax + 1, kMin, kMax + 1);
	eGrid->Update();

	auto ret = eGrid->GetOutput();
	ret->Register(nullptr);

	return ret;
}

vtkDataSet* Post3dWindowCellRangeSettingContainer::extractRenderingRegion(vtkStructuredGrid* grid)
{
	auto region = vtkSmartPointer<vtkStructuredGrid>::New();
	region.TakeReference(extractRegion(grid));
	if (! drawInterior) {
		region->Register(nullptr);
		return region;
	}

	// Disconnect cells without moving their vertices. The existing color-map
	// mapper can then extract every cell surface, including internal faces.
	auto cells = vtkSmartPointer<vtkShrinkFilter>::New();
	cells->SetInputData(region);
	cells->SetShrinkFactor(1.0);
	cells->Update();
	auto result = cells->GetOutput();
	result->Register(nullptr);
	return result;
}

bool Post3dWindowCellRangeSettingContainer::isRegionRightHanded(vtkStructuredGrid* grid) const
{
	int dims[3];
	grid->GetDimensions(dims);

	int min[3] = {iMin, jMin, kMin};
	int max[3] = {iMax, jMax, kMax};
	int stride[3];
	for (int axis = 0; axis < 3; ++axis) {
		min[axis] = std::max(0, min[axis]);
		max[axis] = std::min(dims[axis] - 2, max[axis]);
		if (max[axis] < min[axis]) {return true;}

		// Sample at most about 10 cells in each direction.
		stride[axis] = std::max(1, (max[axis] - min[axis] + 1) / 10);
	}

	auto pointId = [&dims](int i, int j, int k) {
		return i + static_cast<vtkIdType>(dims[0]) * (j + static_cast<vtkIdType>(dims[1]) * k);
	};

	int positive = 0;
	int negative = 0;
	for (int k = min[2]; k <= max[2]; k += stride[2]) {
		for (int j = min[1]; j <= max[1]; j += stride[1]) {
			for (int i = min[0]; i <= max[0]; i += stride[0]) {
				double p0[3], pi[3], pj[3], pk[3];
				grid->GetPoint(pointId(i, j, k), p0);
				grid->GetPoint(pointId(i + 1, j, k), pi);
				grid->GetPoint(pointId(i, j + 1, k), pj);
				grid->GetPoint(pointId(i, j, k + 1), pk);

				double vi[3], vj[3], vk[3];
				for (int axis = 0; axis < 3; ++axis) {
					vi[axis] = pi[axis] - p0[axis];
					vj[axis] = pj[axis] - p0[axis];
					vk[axis] = pk[axis] - p0[axis];
				}
				double det =
					vi[0] * (vj[1] * vk[2] - vj[2] * vk[1]) -
					vi[1] * (vj[0] * vk[2] - vj[2] * vk[0]) +
					vi[2] * (vj[0] * vk[1] - vj[1] * vk[0]);
				if (det > 0) {
					++ positive;
				} else if (det < 0) {
					++ negative;
				}
			}
		}
	}
	return positive >= negative;
}

Post3dWindowCellRangeSettingContainer& Post3dWindowCellRangeSettingContainer::operator=(const Post3dWindowCellRangeSettingContainer& c)
{
	copyValue(c);
	return *this;
}

XmlAttributeContainer& Post3dWindowCellRangeSettingContainer::operator=(const XmlAttributeContainer& c)
{
	return operator=(dynamic_cast<const Post3dWindowCellRangeSettingContainer&> (c));
}
