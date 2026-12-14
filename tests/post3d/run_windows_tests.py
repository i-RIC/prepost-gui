"""Run standalone post3d regression tests from a Visual Studio developer prompt.

Requires an already configured/built post3d project and its qmake-generated
iricPost3d.vcxproj, Qt, VTK 8.2, and the matching iRIC runtime DLL directory.
"""
from pathlib import Path
import argparse, os, subprocess, xml.etree.ElementTree as ET

p=argparse.ArgumentParser(__doc__)
p.add_argument('--repo',type=Path,required=True)
p.add_argument('--qt',type=Path,required=True)
p.add_argument('--vtk',type=Path,required=True)
p.add_argument('--runtime',type=Path,required=True)
p.add_argument('--build',type=Path,required=True)
p.add_argument('--sources',type=Path,default=Path(__file__).resolve().parent)
a=p.parse_args()
repo,qt,vtk,build=[x.resolve() for x in (a.repo,a.qt,a.vtk,a.build)]
sources=a.sources.resolve();build.mkdir(parents=True,exist_ok=True)
post=repo/'libs/post/post3d'
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
tree=ET.parse(post/'iricPost3d.vcxproj')
deps=[d for d in tree.find('.//m:AdditionalDependencies',ns).text.split(';') if not d.startswith('%')]
deps.append(str(vtk/'lib/vtkRenderingOpenGL2-8.2.lib'))
incs=[repo/'libs',post,build,vtk/'include/vtk-8.2',qt/'include']+[qt/'include'/m for m in ['QtCore','QtGui','QtWidgets','QtXml']]
env=os.environ.copy()
env['PATH']=str(a.runtime.resolve())+';'+str(qt/'bin')+';'+env['PATH']
env['QT_PLUGIN_PATH']=str(qt/'plugins')
def run(cmd):subprocess.run([str(x) for x in cmd],cwd=build,env=env,check=True)
run([qt/'bin/uic.exe',post/'post3dwindowcellrangesettingeditwidget.ui','-o',build/'ui_post3dwindowcellrangesettingeditwidget.h'])
run([qt/'bin/uic.exe',post/'post3dwindowcellrangelistsettingeditwidget.ui','-o',build/'ui_post3dwindowcellrangelistsettingeditwidget.h'])
cell=[sources/'test_internal_cells.cpp']
for name in ['post3dwindowcellrangesettingcontainer','post3dwindowcellrangesettingeditwidget','post3dwindowcellrangelistsettingeditwidget']:
 cell.append(post/(name+'.cpp'))
for name in ['post3dwindowcellrangesettingeditwidget','post3dwindowcellrangelistsettingeditwidget']:
 moc=build/('moc_'+name+'.cpp');run([qt/'bin/moc.exe',post/(name+'.h'),'-o',moc]);cell.append(moc)
for name,files in [('test_internal_cells',cell),('test_3d_attribute_selection',[sources/'test_3d_attribute_selection.cpp',post/'post3dattributeselection.cpp'])]:
 run(['cl','/nologo','/EHsc','/MD','/utf-8','/FIvector',*['/I'+str(x) for x in incs],*files,'/link','/LIBPATH:'+str(repo/'libdlls/Release'),*deps,'/OUT:'+str(build/(name+'.exe'))])
 run([build/(name+'.exe')])
print('PASS: both post3d regression executables')
