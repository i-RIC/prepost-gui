#include "geodatapointmaprealimporter.h"
#include "geodatapointmaprealimporterfilterdialog.h"
#include "geodatapointmap.h"

#include <misc/stringtool.h>

#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QTextStream>

#include <vtkCellArray.h>
#include <vtkDoubleArray.h>
#include <vtkPointData.h>
#include <vtkSmartPointer.h>

#include <new>

namespace {

// If the file has points more than this, ask user whether to continue importing
const int WARNING_POINT_COUNT = 20000000;

} // namespace

GeoDataPointmapRealImporter::GeoDataPointmapRealImporter(GeoDataCreator* creator) :
	GeoDataImporter("tpo", tr("DEM etc. (*.tpo)"), creator)
{}

bool GeoDataPointmapRealImporter::doInit(const QString& /*filename*/, const QString& /*selectedFilter*/, int* /*count*/, SolverDefinitionGridAttribute* /*condition*/, PreProcessorGeoDataGroupDataItemI* /*item*/, QWidget* w)
{
	GeoDataPointmapRealImporterFilterDialog filterDialog(w);
	if (filterDialog.exec() != QDialog::Accepted) {
		return false;
	}
	m_filterValue = filterDialog.filterValue();
	return true;
}

bool GeoDataPointmapRealImporter::importData(GeoData* data, int /*index*/, QWidget* w)
{
	QFileInfo finfo(filename());
	// Allocate objects to hold points and vertex cells.
	auto pmap = dynamic_cast<GeoDataPointmap*>(data);
	auto points = vtkSmartPointer<vtkPoints>::New();
	points->SetDataTypeToDouble();
	auto values = vtkSmartPointer<vtkDoubleArray>::New();

	double xt[3];
	auto filter = selectedFilter();
	if (filter == tr("Topography File (*.tpo)") || finfo.suffix() == "tpo")
	{
		QFile file(filename());
		if (! file.open(QIODevice::ReadOnly)) {
			QMessageBox::critical(w, tr("Error"), tr("File open error occured while opening %1.").arg(filename()));
			return false;
		}
		QTextStream in(&file);
		double x[3];
		int counter = 0;
		int filterCounter = 0;
		bool warned = false;

		try {
			QMultiMap<double, double> map;
			do {
				QString qstr = in.readLine();
				qstr.replace(",", " ");

				auto frags = qstr.split(QRegExp("\\s+"), QString::SkipEmptyParts);
				// "x y z" or "index x y z"
				if (frags.size() != 3 && frags.size() != 4) {continue;}

				int offset = frags.size() - 3;
				bool ok1, ok2, ok3;
				x[0] = frags.at(offset).toDouble(&ok1);
				x[1] = frags.at(offset + 1).toDouble(&ok2);
				x[2] = frags.at(offset + 2).toDouble(&ok3);
				if (! (ok1 && ok2 && ok3)) {continue;}

				if (map.contains(x[0], x[1])) {continue;}

				if (filterCounter == 0) {
					xt[0] = x[0]; xt[1] = x[1]; xt[2] = 0;
					points->InsertNextPoint(xt);
					values->InsertNextValue(x[2]);
					map.insert(x[0], x[1]);
					counter++;

					if (! warned && counter >= WARNING_POINT_COUNT) {
						warned = true;
						auto ret = QMessageBox::question(w, tr("Warning"),
							tr("This file contains a very large number of points (%1 or more). "
								 "Importing it requires a lot of memory, and iRIC may fail to import it if the memory is not enough. "
								 "Please consider importing with a larger thinning value.\n"
								 "Do you want to continue importing?").arg(WARNING_POINT_COUNT),
							QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
						if (ret != QMessageBox::Yes) {return false;}
					}
				}
				++ filterCounter;
				if (filterCounter == m_filterValue) {
					filterCounter = 0;
				}
				if (in.status() == QTextStream::ReadCorruptData) {
					return false;
				}
			} while (! in.atEnd());
		} catch (const std::bad_alloc&) {
			showMemoryError(w);
			return false;
		}
		file.close();
		if (points->GetNumberOfPoints() < 3) {return false;}
	}

	try {
		pmap->setPoints(points, values);
		if (! pmap->rebuildTinFromPoints(false)) {return false;}
	} catch (const std::bad_alloc&) {
		showMemoryError(w);
		return false;
	}
	return true;
}

void GeoDataPointmapRealImporter::showMemoryError(QWidget* w)
{
	QMessageBox::critical(w, tr("Error"),
		tr("Importing the file failed because of lack of memory. "
			 "Please import with a larger thinning value, or reduce the number of points in the file."));
}

const QStringList GeoDataPointmapRealImporter::fileDialogFilters()
{
	QStringList ret;
	ret << tr("Topography File (*.tpo)");
	return ret;
}

const QStringList GeoDataPointmapRealImporter::acceptableExtensions()
{
	QStringList ret;
	ret << "tpo";
	return ret;
}
