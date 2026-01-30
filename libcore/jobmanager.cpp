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
#include "libcore/jobmanager.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 class JobWorker : public Task
	 {
				 JobManager* mpManager;
			public:
				 JobWorker(JobManager* pManager) : mpManager(pManager) {}
				 EExitCode execute();
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 Task::EExitCode JobWorker::execute()
	 {
			//DebugRegister("JobWorker.Execute()");
			while (is_running()) mpManager->process(this);
			return Task::DeleteMe;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void JobManager::process(Task* pTask)
	 {
			lock();
			if (!mJobs.empty())
			{
				 Job* pJob = mJobs.front();
				 mJobs.pop_front();
				 mIdleThreads-=1;
				 unlock();
				 if (pJob->execute(pTask) == Job::DeleteMe)
						delete pJob;

				 lock();
				 mIdleThreads+=1; //Increment the idle thread counter
				 unlock();
			}
			else
			{
				 mVacancy.lock();
				 mVacancy.wake();
				 mVacancy.unlock();
				 wait(1000);	//Unlocks,waits max 1second,locks
				 unlock();
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 JobManager::JobManager(ui32 _InitialThreads,ui32 _MaxThreads,int _Nice)
	 {
			//DebugRegister(std::string("JobManager.JobManager"));
			mMaxThreads = _MaxThreads;
			mNice=_Nice;
			mIdleThreads=_InitialThreads;
			//Create the initial worker threads
			try {
				 while (_InitialThreads--) {
						Thread* pt = new Thread();
						pt->set_nice(mNice);
						pt->allocate_task(new JobWorker(this));
						mThreads.push_back(pt);
				 }
			} catch(const ThreadExCreate& ex) {}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 JobManager::~JobManager()
	 {
			//DebugRegister("JobManager.~JobManager()");

			//Ask all the worker threads to stop
			for (std::list<Thread*>::iterator it=mThreads.begin(); it!=mThreads.end();it++)
				 (*it)->stop_task();

			//Delete the threads (Destructor wait for its thread to stop first)
			for (std::list<Thread*>::iterator it=mThreads.begin(); it!=mThreads.end();it++)
				 delete (*it);

			//Delete any remaining tasks which asked

			while (!mJobs.empty()) {
				 Job* pJob = mJobs.front();
				 mJobs.pop_front();
				 if (pJob->mOnManagerDestruction == Job::DeleteMe)
						delete pJob;
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void JobManager::wait_for_vacancy()
	 {
			lock();
			bool bVacancy = (mJobs.empty() || mThreads.size() < mMaxThreads);
			//Take vacancy lock inside main lock to avoid race
			if (!bVacancy) mVacancy.lock();
			unlock();
			if (!bVacancy) {
				 mVacancy.wait();
				 mVacancy.unlock();
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void JobManager::submit(Job* pJob)
	 {
			lock();
			mJobs.push_back(pJob);
			if (mIdleThreads < mJobs.size() && mThreads.size() < mMaxThreads)
				 try {
						Thread* pThread = new Thread();
						pThread->set_nice(mNice);
						pThread->allocate_task(new JobWorker(this));
						mThreads.push_back(pThread);
						mIdleThreads++;
				 } catch(const ThreadExCreate& ex) {}
			wake();
			unlock();
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////
