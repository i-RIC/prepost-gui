#ifndef POST3DATTRIBUTESELECTION_H
#define POST3DATTRIBUTESELECTION_H

#include <array>
#include <vtkSmartPointer.h>
#include <vtkType.h>

class v4Structured3dGrid;
class vtkDataSet;
class vtkDataSetAttributes;
class vtkUnstructuredGrid;

// Indices in this helper are zero-based; the browser displays one-based I/J/K.
namespace Post3dAttributeSelection {
enum Kind {Node, Cell, IFace, JFace, KFace};
std::array<int, 3> dimensions(v4Structured3dGrid* grid, Kind kind);
vtkIdType index(const std::array<int, 3>& dims, const std::array<int, 3>& ijk);
std::array<int, 3> indices(const std::array<int, 3>& dims, vtkIdType id);
vtkDataSet* data(v4Structured3dGrid* grid, Kind kind);
vtkDataSetAttributes* attributes(v4Structured3dGrid* grid, Kind kind);
vtkSmartPointer<vtkUnstructuredGrid> geometry(v4Structured3dGrid* grid, Kind kind, const std::array<int, 3>& ijk);
}
#endif
