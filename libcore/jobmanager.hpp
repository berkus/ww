/*
Copyright (c) 2004 Andrew Walrond

Permission is hereby granted, free of charge, to any person obtaining a copy of this software
and associated documentation files (the "Software"), to deal in the Software without restriction,
including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial
portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/
#ifndef JOBMANAGER_H
#define JOBMANAGER_H

#include "libcore/core.hpp"
#include "libcore/mutex.hpp"
#include "libcore/thread.hpp"
#include <queue>

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 class Job
	 {
			public:
				 enum EExitCode { DeleteMe, KeepMe } mOnManagerDestruction;
				 virtual EExitCode execute(Task* pTask) = 0;	//Override Execute to do the work.
				 Job(EExitCode _OnManagerDestruction) : mOnManagerDestruction(_OnManagerDestruction) {}
				 virtual ~Job() {}	//make sure derived class destructors are called
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 class JobManager : protected SignalOne
	 {
				 friend class JobWorker;
				 ui32 mMaxThreads;
				 int mNice;
				 ui32 mIdleThreads;
				 SignalAll mVacancy;
				 std::list<Thread*> mThreads;
				 std::deque<Job*> mJobs;
				 std::deque<Job*>::iterator mIter;
				 void process(Task* pTask);
			public:
				 JobManager(ui32 _InitialThreads, ui32 _MaxThreads, int _Nice=0);
				 ~JobManager();
				 void wait_for_vacancy();
				 void submit(Job* pJob);
	 };

} //namespace core
//////////////////////////////////////////////////////////////////////////////////


#endif	//JOBMANAGER_H
