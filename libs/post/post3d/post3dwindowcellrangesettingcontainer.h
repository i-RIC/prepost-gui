#ifndef POST3DWINDOWCELLRANGESETTINGCONTAINER_H
#define POST3DWINDOWCELLRANGESETTINGCONTAINER_H

#include <misc/boolcontainer.h>
#include <misc/compositecontainer.h>
#include <misc/intcontainer.h>

class vtkStructuredGrid;
class vtkDataSet;

class Post3dWindowCellRangeSettingContainer : public CompositeContainer
{
public:
	Post3dWindowCellRangeSettingContainer();
	Post3dWindowCellRangeSettingContainer(const Post3dWindowCellRangeSettingContainer& c);
	~Post3dWindowCellRangeSettingContainer();

	vtkStructuredGrid* extractRegion(vtkStructuredGrid* grid);

	Post3dWindowCellRangeSettingContainer& operator=(const Post3dWindowCellRangeSettingContainer& c);
	XmlAttributeContainer& operator=(const XmlAttributeContainer& c) override;

	/// Extracts the region for rendering. When drawInterior is true, cells are
	/// disconnected so that the internal faces are also rendered.
	/// Caller owns the returned reference.
	vtkDataSet* extractRenderingRegion(vtkStructuredGrid* grid);

	/// Returns true when the cells in the range are right-handed in (I, J, K) order
	/// (decided by majority of sampled cells). The faces of the VTK hexahedra built
	/// from right-handed cells are oriented outward, and those from left-handed cells inward.
	bool isRegionRightHanded(vtkStructuredGrid* grid) const;

	BoolContainer enabled;
	BoolContainer drawInterior;
	IntContainer iMin;
	IntContainer iMax;
	IntContainer jMin;
	IntContainer jMax;
	IntContainer kMin;
	IntContainer kMax;
};

#endif // POST3DWINDOWCELLRANGESETTINGCONTAINER_H
