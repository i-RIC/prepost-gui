#include "post3dwindowcellrangesettingcontainer.h"

#include <vtkSmartPointer.h>
#include <vtkExtractGrid.h>
#include <vtkShrinkFilter.h>
#include <vtkStructuredGrid.h>
#include <vtkUnstructuredGrid.h>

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

Post3dWindowCellRangeSettingContainer& Post3dWindowCellRangeSettingContainer::operator=(const Post3dWindowCellRangeSettingContainer& c)
{
	copyValue(c);
	return *this;
}

XmlAttributeContainer& Post3dWindowCellRangeSettingContainer::operator=(const XmlAttributeContainer& c)
{
	return operator=(dynamic_cast<const Post3dWindowCellRangeSettingContainer&> (c));
}
