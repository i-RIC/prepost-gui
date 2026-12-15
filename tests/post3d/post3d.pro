TEMPLATE = app
TARGET = post3dTest
CONFIG += console testcase
CONFIG -= app_bundle

QT += testlib widgets xml

include( ../../paths.pri )

INCLUDEPATH += ../../libs ../../libs/post/post3d

######################
# Internal libraries #
######################

CONFIG(debug, debug|release) {
	LIBS += -L"$$PWD/../../libdlls/Debug"
} else {
	LIBS += -L"$$PWD/../../libdlls/Release"
}

LIBS += \
	-liricMisc \
	-liricGuibase \
	-liricGuicore

######################
# External libraries #
######################

# VTK

LIBS += \
	-lvtkCommonCore-$${VTK_MAJ_MIN} \
	-lvtkCommonDataModel-$${VTK_MAJ_MIN} \
	-lvtkCommonExecutionModel-$${VTK_MAJ_MIN} \
	-lvtkCommonMath-$${VTK_MAJ_MIN} \
	-lvtkFiltersCore-$${VTK_MAJ_MIN} \
	-lvtkFiltersExtraction-$${VTK_MAJ_MIN} \
	-lvtkFiltersGeneral-$${VTK_MAJ_MIN} \
	-lvtkFiltersGeometry-$${VTK_MAJ_MIN} \
	-lvtkRenderingCore-$${VTK_MAJ_MIN} \
	-lvtkRenderingOpenGL2-$${VTK_MAJ_MIN}

# The classes under test are not exported from iricPost3d, so they are compiled here.

POST3D = ../../libs/post/post3d

HEADERS += \
	$${POST3D}/post3dattributeselection.h \
	$${POST3D}/post3dwindowcellrangelistsettingeditwidget.h \
	$${POST3D}/post3dwindowcellrangesettingcontainer.h \
	$${POST3D}/post3dwindowcellrangesettingeditwidget.h

FORMS += \
	$${POST3D}/post3dwindowcellrangelistsettingeditwidget.ui \
	$${POST3D}/post3dwindowcellrangesettingeditwidget.ui

SOURCES += \
	tst_post3d.cpp \
	$${POST3D}/post3dattributeselection.cpp \
	$${POST3D}/post3dwindowcellrangelistsettingeditwidget.cpp \
	$${POST3D}/post3dwindowcellrangesettingcontainer.cpp \
	$${POST3D}/post3dwindowcellrangesettingeditwidget.cpp
