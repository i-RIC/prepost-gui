#ifndef VTKPOINTSETGEOS2DINDEX_IMPL_H
#define VTKPOINTSETGEOS2DINDEX_IMPL_H

#include "../vtkpointsetgeos2dindex.h"

#include <cstdint>
#include <mutex>
#include <vector>

/// Spatial index of cells, built on a uniform 2D grid.
/// The index is built lazily, when findCell() is called for the first time.
class vtkPointSetGeos2dIndex::Impl
{
public:
	Impl(vtkPointSet* data);
	~Impl();

	/// Build the index if it is not built yet (thread safe).
	void ensureBuilt();

	void buildIndex();

	/// Collect cells that may overlap with the rectangle
	void collectCandidates(double xmin, double xmax, double ymin, double ymax, std::vector<uint32_t>* ret) const;

	vtkPointSet* m_data;

private:
	/// Calculate the index of the bin for x (y) coordinate
	int binX(double x) const;
	int binY(double y) const;

	std::once_flag m_buildFlag;

	double m_xmin;
	double m_ymin;
	double m_binSize;
	int m_nx;
	int m_ny;

	/// Start position of each bin in m_items (size: m_nx * m_ny + 1)
	std::vector<uint32_t> m_binOffsets;
	/// Cell IDs in each bin
	std::vector<uint32_t> m_items;
	/// Cells that are too large to be stored in the bins
	std::vector<uint32_t> m_largeCells;
};

#endif // VTKPOINTSETGEOS2DINDEX_IMPL_H
