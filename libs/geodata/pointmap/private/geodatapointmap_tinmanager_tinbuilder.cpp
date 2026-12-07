#include "geodatapointmap_pointsmanager.h"
#include "geodatapointmap_tinmanager_breakline.h"
#include "geodatapointmap_tinmanager_impl.h"
#include "geodatapointmap_tinmanager_tinbuilder.h"

#include <guibase/widget/waitdialog.h>
#include <guicore/pre/base/preprocessorwindowi.h>
#include <triangle/triangle.h>
#include <triangle/triangleexecutethread.h>
#include <triangle/triangleutil.h>

#include <QMessageBox>

#include <memory>
#include <new>

namespace {

void setupWaitDialog(WaitDialog* dialog, int initialProgress)
{
	dialog->showProgressBar();
	dialog->setRange(0, 100);
	dialog->setUnknownLimitMode(300);
	dialog->setProgress(initialProgress);
	dialog->setMessage(GeoDataPointmap::tr("Remeshing TINs..."));
}

} // namespace

GeoDataPointmap::TINManager::TINBuilder::TINBuilder(TINManager* manager) :
	m_manager {manager}
{}

bool GeoDataPointmap::TINManager::TINBuilder::build(bool allowCancel)
{
	auto tin = vtkSmartPointer<vtkPolyData>::New();
	bool ok = build(tin, allowCancel);
	if (! ok) {return false;}

	m_manager->setTinData(tin, m_manager->impl->m_pointsManager->values());
	return true;
}

bool GeoDataPointmap::TINManager::TINBuilder::build(vtkPolyData* data, bool allowCancel)
{
	if (m_manager->checkIfBreakLinesHasIntersections()) {return false;}

	triangulateio in, out;
	int segmentCount = 0;

	auto points = m_manager->impl->m_pointsManager->points();

	for (auto line : m_manager->breakLines()) {
		auto indices = line->vertexIndices();
		if (indices.size() < 2) {continue;}

		auto prevIndex = indices[0];
		for (int i = 0; i < indices.size(); ++i) {
			auto currIndex = indices[i];
			if (prevIndex != currIndex) {++ segmentCount;}
			prevIndex = currIndex;
		}
	}

	TriangleUtil::clearTriangulateio(&in);
	TriangleUtil::clearTriangulateio(&out);

	std::unique_ptr<double[]> pointList;
	std::unique_ptr<int[]> segmentList;

	vtkIdType pointCount = points->GetPoints()->GetNumberOfPoints();
	try {
		pointList.reset(new double[pointCount * 2]);
		if (segmentCount > 0) {
			segmentList.reset(new int[segmentCount * 2]);
		}
	} catch (const std::bad_alloc&) {
		showMemoryError();
		return false;
	}

	in.numberofpoints = pointCount;
	in.pointlist = pointList.get();
	if (segmentCount > 0) {
		in.numberofsegments = segmentCount;
		in.segmentlist = segmentList.get();
	}

	for (vtkIdType i = 0; i < pointCount; ++i) {
		double v[3];
		points->GetPoints()->GetPoint(i, v);
		*(in.pointlist + i * 2)     = v[0];
		*(in.pointlist + i * 2 + 1) = v[1];
	}
	if (segmentCount > 0) {
		int segmentIndex = 0;

		for (auto line : m_manager->breakLines()) {
			auto indices = line->vertexIndices();
			if (indices.size() < 2) {continue;}

			vtkIdType prevIndex = indices[0];
			for (int i = 1; i < indices.size(); ++i) {
				vtkIdType currIndex = indices[i];
				if (prevIndex != currIndex) {
					*(in.segmentlist + segmentIndex * 2) = prevIndex + 1;
					*(in.segmentlist + segmentIndex * 2 + 1) = currIndex + 1;
					++ segmentIndex;
				}
				prevIndex = currIndex;
			}
		}
	}

	out.pointlist = in.pointlist;

	QString args("pcj");

	TriangleExecuteThread* thread = new TriangleExecuteThread(m_manager);

	thread->setArgs(args);
	thread->setIOs(&in, &out);

	// start execution!
	thread->start();

	// wait for 1 second
	bool finished = thread->wait(1000);
	m_canceled = false;

	if (! finished) {
		int prog = 10;

		// Not finished yet. Show wait dialog.
		WaitDialog waitDialog(m_manager->impl->m_parent->preProcessorWindow());
		if (allowCancel) {
			waitDialog.show();
			setupWaitDialog(&waitDialog, prog);
		}
		connect(&waitDialog, &WaitDialog::canceled, this, &TINBuilder::cancel);

		while (! finished && ! m_canceled) {
			qApp->processEvents();
			finished = thread->wait(200);
			waitDialog.setProgress(prog);
			++prog;
		}
		waitDialog.hide();
		if (m_canceled) {
			// not finished, but canceled;
			thread->terminate();
			thread->wait();
		}
	}

	bool failed = thread->failed();
	thread->deleteLater();

	if (failed) {
		// triangulation failed (lack of memory, etc.). Output is not valid.
		trifree(out.pointmarkerlist);
		trifree(out.trianglelist);
		trifree(out.segmentlist);
		trifree(out.segmentmarkerlist);

		showMemoryError();
		return false;
	}

	if (! m_canceled) {
		try {
			auto tris = vtkSmartPointer<vtkCellArray>::New();

			vtkIdType pts[3];
			for (int i = 0; i < out.numberoftriangles; ++i) {
				pts[0] = *(out.trianglelist + i * 3) - 1;
				pts[1] = *(out.trianglelist + i * 3 + 1) - 1;
				pts[2] = *(out.trianglelist + i * 3 + 2) - 1;
				tris->InsertNextCell(3, pts);
			}
			data->SetPoints(points->GetPoints());
			data->SetPolys(tris);
		} catch (const std::bad_alloc&) {
			trifree(out.pointmarkerlist);
			trifree(out.trianglelist);
			trifree(out.segmentlist);
			trifree(out.segmentmarkerlist);
			showMemoryError();
			return false;
		}
	}

	trifree(out.pointmarkerlist);
	trifree(out.trianglelist);
	trifree(out.segmentlist);
	trifree(out.segmentmarkerlist);

	return (! m_canceled);
}

void GeoDataPointmap::TINManager::TINBuilder::showMemoryError()
{
	QMessageBox::critical(m_manager->impl->m_parent->preProcessorWindow(), GeoDataPointmap::tr("Error"),
												GeoDataPointmap::tr("Building TIN failed because of lack of memory, or the number of points is too large. "
																						"Please reduce the number of points, for example by using the thinning (filter) setting, and try again."));
}

void GeoDataPointmap::TINManager::TINBuilder::cancel()
{
	m_canceled = true;
}
