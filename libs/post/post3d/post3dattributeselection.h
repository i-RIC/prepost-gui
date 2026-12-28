#ifndef POST3DATTRIBUTESELECTION_H
#define POST3DATTRIBUTESELECTION_H

#include <vtkSmartPointer.h>
#include <vtkType.h>

#include <array>

class v4Structured3dGrid;
class vtkDataSet;
class vtkDataSetAttributes;
class vtkUnstructuredGrid;

/// Helper functions to locate grid points, cells and faces of a structured 3D grid.
/// Indices handled here are zero-based. The attribute browser displays them one-based.
namespace Post3dAttributeSelection {

enum Kind {
	Node,
	Cell,
	IFace,
	JFace,
	KFace
};

/// Number of elements in I, J and K direction for the specified kind
std::array<int, 3> dimensions(v4Structured3dGrid* grid, Kind kind);
/// Flat index from (I, J, K). Returns -1 when out of range.
vtkIdType index(const std::array<int, 3>& dims, const std::array<int, 3>& ijk);
/// (I, J, K) from flat index. Returns {-1, -1, -1} when out of range.
std::array<int, 3> indices(const std::array<int, 3>& dims, vtkIdType id);
/// Data set that holds the values for the specified kind
vtkDataSet* data(v4Structured3dGrid* grid, Kind kind);
/// Point data (for Node) or cell data (for others) for the specified kind
vtkDataSetAttributes* attributes(v4Structured3dGrid* grid, Kind kind);
/// Geometry of the selected element, used to draw the highlight
vtkSmartPointer<vtkUnstructuredGrid> geometry(v4Structured3dGrid* grid, Kind kind, const std::array<int, 3>& ijk);

} // namespace Post3dAttributeSelection

#endif // POST3DATTRIBUTESELECTION_H
