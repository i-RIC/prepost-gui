#include <post/post3d/post3dattributeselection.h>
#include <guicore/grid/v4structured3dgrid.h>
#include <vtkNew.h>
#include <vtkPoints.h>
#include <vtkDoubleArray.h>
#include <vtkDataSet.h>
#include <vtkDataSetAttributes.h>
#include <vtkUnstructuredGrid.h>
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace Post3dAttributeSelection;
void check(bool ok,const char* message) {if(!ok) throw std::runtime_error(message);}
int main() try {
 v4Structured3dGrid grid; grid.setDimensions(4,3,5);
 auto raw=grid.vtkConcreteData()->concreteData();
 auto points=raw->GetPoints();
 for(int k=0;k<5;++k)for(int j=0;j<3;++j)for(int i=0;i<4;++i) points->SetPoint(grid.pointIndex(i,j,k),2*i+0.1*j,3*j+0.2*k,4*k);
 int expected[5][3]={{4,3,5},{3,2,4},{4,2,4},{3,3,4},{3,2,5}};
 int checked=0;
 for(int type=0;type<5;++type){
  auto kind=static_cast<Kind>(type); auto dims=dimensions(&grid,kind);
  for(int a=0;a<3;++a)check(dims[a]==expected[type][a],"Location-specific dimension");
  auto atts=attributes(&grid,kind); vtkNew<vtkDoubleArray> values; values->SetName("TestValue");
  vtkIdType count=static_cast<vtkIdType>(dims[0])*dims[1]*dims[2];
  for(vtkIdType id=0;id<count;++id)values->InsertNextValue(10000*type+id);
  atts->AddArray(values);
  for(vtkIdType id=0;id<count;++id){
   auto p=indices(dims,id);check(index(dims,p)==id,"Index roundtrip");
   vtkIdType native=kind==Node?grid.pointIndex(p[0],p[1],p[2]):kind==Cell?grid.cellIndex(p[0],p[1],p[2]):kind==IFace?grid.iFaceIndex(p[0],p[1],p[2]):kind==JFace?grid.jFaceIndex(p[0],p[1],p[2]):grid.kFaceIndex(p[0],p[1],p[2]);
   check(native==id,"Matches native iRIC tuple layout");
   auto geo=geometry(&grid,kind,p);check(geo->GetNumberOfCells()==1,"One selected element");
   check(geo->GetNumberOfPoints()==(kind==Node?1:kind==Cell?8:4),"Selected topology");
   double p0[3];geo->GetPoint(0,p0);check(std::abs(p0[0]-(2*p[0]+0.1*p[1]))<1e-6,"Deformed grid coordinates");
   check(attributes(&grid,kind)->GetArray("TestValue")->GetTuple1(id)==10000*type+id,"Correct attribute association");
   ++checked;
  }
  check(index(dims,{{dims[0],0,0}})==-1,"Out-of-bounds rejected");
  check(indices(dims,count)[0]==-1,"Invalid tuple rejected");
  check(geometry(&grid,kind,{{-1,0,0}})->GetNumberOfCells()==0,"Invalid geometry empty");
  atts->GetArray("TestValue")->SetTuple1(0,999);check(attributes(&grid,kind)->GetArray("TestValue")->GetTuple1(0)==999,"Updated time value read directly");
 }
 std::cout<<"PASS: "<<checked<<" elements, all five associations, bounds, deformed coordinates, and updated attributes\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 2;}
