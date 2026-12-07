#include "vtkpointsetgeos2dindex_impl.h"

#include <vtkPointSet.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// Cells that overlap with more bins than this are stored in the list of large cells
const int MAX_BINS_PER_CELL = 256;

} // namespace

vtkPointSetGeos2dIndex::Impl::Impl(vtkPointSet* data) :
	m_data {data},
	m_xmin {0},
	m_ymin {0},
	m_binSize {1},
	m_nx {1},
	m_ny {1}
{}

vtkPointSetGeos2dIndex::Impl::~Impl()
{}

void vtkPointSetGeos2dIndex::Impl::ensureBuilt()
{
	std::call_once(m_buildFlag, [this]() {buildIndex();});
}

int vtkPointSetGeos2dIndex::Impl::binX(double x) const
{
	double v = std::floor((x - m_xmin) / m_binSize);
	if (! (v > 0)) {return 0;}
	if (v >= m_nx) {return m_nx - 1;}
	return static_cast<int> (v);
}

int vtkPointSetGeos2dIndex::Impl::binY(double y) const
{
	double v = std::floor((y - m_ymin) / m_binSize);
	if (! (v > 0)) {return 0;}
	if (v >= m_ny) {return m_ny - 1;}
	return static_cast<int> (v);
}

void vtkPointSetGeos2dIndex::Impl::buildIndex()
{
	m_binOffsets.clear();
	m_items.clear();
	m_largeCells.clear();

	vtkIdType numCells = m_data->GetNumberOfCells();
	if (numCells == 0) {
		m_nx = m_ny = 1;
		m_binOffsets.assign(2, 0);
		return;
	}

	double b[6];
	m_data->GetBounds(b);
	m_xmin = b[0];
	m_ymin = b[2];
	double w = b[1] - b[0];
	double h = b[3] - b[2];

	// about one bin per two cells
	double targetBins = std::max(1.0, static_cast<double> (numCells) / 2.0);
	if (w > 0 && h > 0) {
		m_binSize = std::sqrt(w * h / targetBins);
	} else {
		m_binSize = std::max(w, h) / targetBins;
	}
	if (! (m_binSize > 0)) {m_binSize = 1;}

	const uint64_t maxItems = std::numeric_limits<uint32_t>::max();

	// Number of items has to fit in uint32_t. If not, make bins larger and retry.
	while (true) {
		// avoid too many bins for strange shaped data
		while ((w / m_binSize + 1) * (h / m_binSize + 1) > targetBins * 4 + 16) {
			m_binSize *= 1.5;
		}
		m_nx = static_cast<int> (w / m_binSize) + 1;
		m_ny = static_cast<int> (h / m_binSize) + 1;

		size_t numBins = static_cast<size_t> (m_nx) * static_cast<size_t> (m_ny);
		m_binOffsets.assign(numBins + 1, 0);
		m_largeCells.clear();

		// 1st pass: count items in each bin
		uint64_t total = 0;
		for (vtkIdType i = 0; i < numCells; ++i) {
			m_data->GetCellBounds(i, b);
			int ix0 = binX(b[0]), ix1 = binX(b[1]);
			int iy0 = binY(b[2]), iy1 = binY(b[3]);
			if (static_cast<int64_t> (ix1 - ix0 + 1) * (iy1 - iy0 + 1) > MAX_BINS_PER_CELL) {
				m_largeCells.push_back(static_cast<uint32_t> (i));
				continue;
			}
			for (int iy = iy0; iy <= iy1; ++iy) {
				for (int ix = ix0; ix <= ix1; ++ix) {
					++ m_binOffsets[static_cast<size_t> (iy) * m_nx + ix + 1];
					++ total;
				}
			}
			if (total > maxItems) {break;}
		}
		if (total > maxItems) {
			m_binSize *= 2;
			continue;
		}

		// accumulate
		for (size_t k = 0; k < numBins; ++k) {
			m_binOffsets[k + 1] += m_binOffsets[k];
		}

		// 2nd pass: fill items
		m_items.assign(static_cast<size_t> (total), 0);
		std::vector<uint32_t> pos(m_binOffsets.begin(), m_binOffsets.end() - 1);
		for (vtkIdType i = 0; i < numCells; ++i) {
			m_data->GetCellBounds(i, b);
			int ix0 = binX(b[0]), ix1 = binX(b[1]);
			int iy0 = binY(b[2]), iy1 = binY(b[3]);
			if (static_cast<int64_t> (ix1 - ix0 + 1) * (iy1 - iy0 + 1) > MAX_BINS_PER_CELL) {continue;}
			for (int iy = iy0; iy <= iy1; ++iy) {
				for (int ix = ix0; ix <= ix1; ++ix) {
					m_items[pos[static_cast<size_t> (iy) * m_nx + ix]++] = static_cast<uint32_t> (i);
				}
			}
		}
		break;
	}
}

void vtkPointSetGeos2dIndex::Impl::collectCandidates(double xmin, double xmax, double ymin, double ymax, std::vector<uint32_t>* ret) const
{
	ret->clear();
	// outside of the grid
	if (xmax < m_xmin || ymax < m_ymin) {
		// large cells can be anywhere, so continue
	} else {
		int ix0 = binX(xmin), ix1 = binX(xmax);
		int iy0 = binY(ymin), iy1 = binY(ymax);
		for (int iy = iy0; iy <= iy1; ++iy) {
			for (int ix = ix0; ix <= ix1; ++ix) {
				size_t bin = static_cast<size_t> (iy) * m_nx + ix;
				ret->insert(ret->end(), m_items.begin() + m_binOffsets[bin], m_items.begin() + m_binOffsets[bin + 1]);
			}
		}
	}
	ret->insert(ret->end(), m_largeCells.begin(), m_largeCells.end());
}
