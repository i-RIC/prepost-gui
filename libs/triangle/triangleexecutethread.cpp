#define REAL double
#define VOID void

#include "triangle.h"
#include "triangleexecutethread.h"
#include "private/triangleexecutethread_impl.h"

#include <misc/stringtool.h>

#include <QProcess>

TriangleExecuteThread::TriangleExecuteThread(QObject* parent) :
	QThread {parent},
	impl {new Impl{}}
{}

TriangleExecuteThread::~TriangleExecuteThread()
{
	delete impl;
}

void TriangleExecuteThread::setIOs(triangulateio* in, triangulateio* out)
{
	impl->m_in = in;
	impl->m_out = out;
}

void TriangleExecuteThread::setArgs(const QString& args)
{
	impl->m_args = iRIC::toStr(args);
}

void TriangleExecuteThread::setFileOutputSetting(const QString& exeFile, const QString& args, const QString& filename, const QString& workFolder)
{
	impl->m_exeFile = exeFile;
	impl->m_fileArgs = args;
	impl->m_fileName = filename;
	impl->m_workFolder = workFolder;
}

bool TriangleExecuteThread::failed() const
{
	return impl->m_failed;
}

void TriangleExecuteThread::run()
{
	impl->m_failed = false;
	try {
		triangulate(const_cast<char*>(impl->m_args.c_str()), impl->m_in, impl->m_out, nullptr);
	} catch (...) {
		// Triangle threw an exception, for example because of lack of memory.
		// Memory allocated inside triangle is not released, but the application keeps running.
		impl->m_failed = true;
		if (impl->m_out != nullptr) {
			// make the output look empty, to avoid accessing broken data
			impl->m_out->numberoftriangles = 0;
			impl->m_out->numberofsegments = 0;
		}
		return;
	}

	if (impl->m_fileArgs != "") {
		QProcess process(this);
		QStringList args;
		args << impl->m_fileArgs << impl->m_fileName;
		process.setWorkingDirectory(impl->m_workFolder);
		process.start(impl->m_exeFile, args);
		process.waitForFinished(-1);
	}
	exit();
}
