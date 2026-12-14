#include <vector>
#include <post/post3d/post3dwindowcellrangesettingcontainer.h>
#include <post/post3d/post3dwindowcellrangesettingeditwidget.h>
#include <post/post3d/post3dwindowcellrangelistsettingeditwidget.h>
#include <guicore/scalarstocolors/colormapsettingcontainer.h>
#include <QApplication>
#include <QCheckBox>
#include <QListWidget>
#include <QDomDocument>
#include <QXmlStreamWriter>
#include <vtkNew.h>
#include <vtkAutoInit.h>
VTK_MODULE_INIT(vtkRenderingOpenGL2);
#include <vtkStructuredGrid.h>
#include <vtkPoints.h>
#include <vtkIntArray.h>
#include <vtkCellData.h>
#include <vtkGeometryFilter.h>
#include <vtkMapper.h>
#include <vtkPolyData.h>
#include <vtkScalarsToColors.h>
#include <iostream>
#include <stdexcept>
void check(bool ok, const char* msg) {if (!ok) throw std::runtime_error(msg);}
int main(int argc,char** argv) try {
 std::cerr << "Starting test\n";
 QApplication app(argc,argv);
 std::cerr << "Qt initialized\n";
 Post3dWindowCellRangeSettingContainer s;
 std::cerr << "Container initialized\n";
 check(!s.drawInterior,"Default must be OFF");
 s.iMax=2; s.jMax=2; s.kMax=2;
 vtkNew<vtkStructuredGrid> grid; vtkNew<vtkPoints> points;
 for(int k=0;k<4;++k) for(int j=0;j<4;++j) for(int i=0;i<4;++i) points->InsertNextPoint(i,j,k);
 grid->SetDimensions(4,4,4); grid->SetPoints(points);
 vtkNew<vtkIntArray> scalars; scalars->SetName("Obstacle_Cell");
 for(int n=0;n<27;++n) scalars->InsertNextValue(n==13?1:0);
 grid->GetCellData()->SetScalars(scalars);
 std::cerr << "Grid initialized\n";
 ColorMapSettingContainer colors;
 std::cerr << "Color map initialized\n";
 colors.transitionMode=ColorMapSettingContainer::TransitionMode::Discrete;
 colors.valueMode=ColorMapSettingContainer::ValueMode::Absolute;
 colors.colorTableMinValue=0;
 colors.colors.clear();
 colors.colors.push_back(ColorMapSettingValueColorPairContainer(0.5,QColor(0,0,255)));
 colors.colors.back().transparent=true;
 colors.colors.push_back(ColorMapSettingValueColorPairContainer(1,QColor(255,0,0)));
 for(int mode=0;mode<2;++mode) {
  s.drawInterior=mode!=0;
  auto data=s.extractRenderingRegion(grid);
  std::cerr << "Extracted mode " << mode << "\n";
  vtkNew<vtkGeometryFilter> geom; geom->SetInputData(data); geom->Update();
  check(geom->GetOutput()->GetNumberOfCells()==(mode?162:54),"External/internal face count");
  std::cerr << "Geometry checked\n";
  auto mapper=colors.buildCellDataMapper(data,false); mapper->Update();
  std::cerr << "Mapper built\n";
  check(mapper->GetInput()->GetNumberOfCells()==(mode?6:0),"Interior obstacle through transparent surroundings");
  if(mode) {
   auto mapped=mapper->GetLookupTable()->MapValue(mapper->GetInput()->GetCellData()->GetScalars()->GetTuple1(0));
   check(mapped[0]==255 && mapped[1]==0 && mapped[2]==0 && mapped[3]==255,"Existing color-map RGBA");
  }
  mapper->Delete(); data->Delete();
 }
 QString xml; QXmlStreamWriter w(&xml); w.writeStartElement("Range"); s.save(w); w.writeEndElement();
 QDomDocument doc; check(doc.setContent(xml),"XML parse");
 Post3dWindowCellRangeSettingContainer loaded; loaded.load(doc.documentElement());
 check(loaded.drawInterior && loaded.iMax==2,"XML round trip");
 doc.setContent(QString("<Range iMax=\"2\"/>")); loaded.load(doc.documentElement());
 check(!loaded.drawInterior,"Legacy XML resets to OFF");
 Post3dWindowCellRangeSettingEditWidget editor;
 int dims[]={4,4,4}; editor.setDimensions(dims); editor.setInteriorOptionVisible(true); editor.setSetting(s);
 auto box=editor.findChild<QCheckBox*>("drawInteriorCheckBox");
 check(box && box->isChecked(),"Editor restores ON"); box->setChecked(false);
 check(!editor.setting().drawInterior,"Editor reads OFF");
 Post3dWindowCellRangeListSettingEditWidget ranges; ranges.setDimensions(dims); ranges.setInteriorOptionVisible(true);
 ranges.setRanges({s,loaded}); auto list=ranges.findChild<QListWidget*>("rangeListWidget");
 list->setCurrentRow(1); check(!ranges.findChild<QCheckBox*>("drawInteriorCheckBox")->isChecked(),"Range 2 independently OFF");
 list->setCurrentRow(0); check(ranges.findChild<QCheckBox*>("drawInteriorCheckBox")->isChecked(),"Range 1 remains ON");
 auto restored=ranges.ranges(); check(restored[0].drawInterior && !restored[1].drawInterior,"Independent flags preserved");
 s.iMin=1; s.iMax=1; s.jMin=1; s.jMax=1; s.kMin=1; s.kMax=1;
 auto selected=s.extractRenderingRegion(grid);
 check(selected->GetNumberOfCells()==1 && selected->GetCellData()->GetScalars()->GetTuple1(0)==1,"Nonzero index range selects correct cell");
 double bounds[6]; selected->GetBounds(bounds);
 check(bounds[0]==1 && bounds[1]==2 && bounds[2]==1 && bounds[3]==2 && bounds[4]==1 && bounds[5]==2,"Interior geometry is not shrunk");
 selected->Delete();
 std::cout << "PASS: interior obstacle faces, legacy exterior faces, transparent colors, XML round trip, legacy defaults, independent range UI\n";
 return 0;
} catch(const std::exception& e) {
 std::cerr << "FAIL: " << e.what() << std::endl; return 2;
}
