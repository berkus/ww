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
#include "libcore/thread.hpp"
#include "libcore/socket.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 void Task::sleep(si64 ms)
	 {
			struct timespec ts;
			ts.tv_sec = (ms/1000);
			ts.tv_nsec = (ms%1000)*1000000; //1ms = 10^6ns
			nanosleep(&ts,0);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Task::set_status(EStatus status,bool bLock)
	 {
			if (bLock) lock();
			mStatus = status;
			if (bLock) unlock();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Task::EStatus Task::query_status()
	 {
			lock();
			EStatus _Status=mStatus;
			unlock();
			return _Status;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Task::is_running()
	 {
			lock();
			bool _Res = (Running==mStatus);
			unlock();
			return _Res;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Task::is_busy()
	 {
			lock();
			bool _Res = (Unassigned!=mStatus && Stopped!=mStatus);
			unlock();
			return _Res;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 const int Thread::NICEST   = PRIO_MAX; //Lowest priority nice value
	 const int Thread::NASTIEST = PRIO_MIN; //Highest priority nice value

	 //////////////////////////////////////////////////////////////////////////////////
	 void* Thread::static_thread_fn(void* pThis)
	 {
			Thread* pt = (Thread*) pThis;

			//Block all signals
			sigset_t ss;
			sigfillset(&ss);
			pthread_sigmask(SIG_BLOCK,&ss,0);

			pt->lock();

			//Store our PID so we can do nice function
			pt->mPID = getpid();

			while (true)
			{				 
				 pt->wake(); //Let anybody waiting know we have finished the current job

				 if (0 == pt->mpTask) pt->wait();	//Unlocks,waits,locks
				 if (0 == pt->mpTask) break;	//This is our signal to exit

				 pt->unlock();
				 bool bDeleteOnExit =  (Task::DeleteMe == pt->mpTask->execute());
				 pt->lock();

				 pt->mpTask->set_status(Task::Stopped);
				 if (bDeleteOnExit) delete pt->mpTask;
				 else pt->mpTask->set_status(Task::Unassigned);
				 pt->mpTask = 0;
			}

			pt->unlock();
			return 0;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Thread::Thread(unsigned _StackSize_kb) : mpTask(0), mTID(0),mPID(0)
	 {
			//Setup the attributes for the new thread
			pthread_attr_t _Attr;
			pthread_attr_init(&_Attr);
			pthread_attr_t* pAttr=0;
	
			if (_StackSize_kb>0) {
				 pthread_attr_setstacksize(&_Attr, _StackSize_kb*1024);
				 pAttr = &_Attr;
			}

			int _Res = pthread_create(&mTID,pAttr,static_thread_fn,this);
			pthread_attr_destroy(&_Attr);
			if (_Res != 0) throw ThreadExCreate();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Thread::~Thread()
	 {
			//Wait for completion of current job,then signal thread to exit (pass NULL job)
			lock();
			if (mPID==0) wait();//Wait til properly initialised. Unlocks,waits for signal,locks
			if (mpTask) wait();	//Unlocks,waits for signal,locks
			wake();
			unlock();

			pthread_join(mTID,NULL);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Thread::set_scheduling(Type _Type)
	 {
			int _SchedulingPolicy;
			sched_param sp;
			switch (_Type)
			{
				 case REALTIME_RR:   _SchedulingPolicy = SCHED_RR;    sp.sched_priority=1; break;
				 case REALTIME_FIFO: _SchedulingPolicy = SCHED_FIFO;  sp.sched_priority=1; break;
				 case NORMAL:
				 default:
						_SchedulingPolicy = SCHED_OTHER; sp.sched_priority=0; break;
			}
			lock();
			if (mPID==0) wait();//Wait til properly initialised. Unlocks,waits for signal,locks
			int _Res = pthread_setschedparam(mTID,_SchedulingPolicy,&sp);
			unlock();
			return _Res;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Thread::set_nice(int _Nice)
	 {
			lock();
			if (mPID==0) wait();//Wait til properly initialised. Unlocks,waits for signal,locks
			int _Res = setpriority(PRIO_PROCESS,mPID,_Nice);
			unlock();
			return _Res;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Task* Thread::lock_task()
	 {
			lock();
			if (mPID==0) wait();//Wait til properly initialised. Unlocks,waits for signal,locks
			return mpTask;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Thread::unlock_task()
	 {
			unlock();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Thread::is_idle()
	 {
			lock();
			if (mPID==0) wait();//Wait til properly initialised. Unlocks,waits for signal,locks
			bool bIdle = (0 == mpTask);
			unlock();
			return bIdle;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Thread::allocate_task(Task* pTask)
	 {
			assert(pTask);
			lock();
			if (mPID==0) wait();//Wait til properly initialised. Unlocks,waits for signal,locks
			assert(0==mpTask);
			mpTask = pTask;
			//Set status to running (don't use Starting)
			// so that RequestStop works even when thread hasn't started it yet.
			mpTask->set_status(Task::Running);
			wake();
			unlock();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Thread::stop_task()
	 {
			Task* pTask = lock_task();
			if (pTask&&pTask->is_running()) pTask->set_status(Task::Stopping);
			unlock_task();
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////
