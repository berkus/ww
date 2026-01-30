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
#ifndef THREAD_H
#define THREAD_H

#include "libcore/core.hpp"
#include "libcore/mutex.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 class ThreadEx : public rte { public: ThreadEx(const std::string& _Msg) : rte(_Msg) {} };
	 class ThreadExCreate : public ThreadEx { public: ThreadExCreate() : ThreadEx("Create failed") {} };

//////////////////////////////////////////////////////////////////////////////////
//Note! Since a Task must have it's own mStatus, we cannot run the same task object
// on multiple threads!!!
//////////////////////////////////////////////////////////////////////////////////

	 //////////////////////////////////////////////////////////////////////////////////
	 class Task : protected Mutex
	 {
			public:
				 //Don't change these; daemon.cpp depends on order
				 enum EStatus { Unassigned=0, Stopped, Starting, Running, Stopping };
				 enum EExitCode { DeleteMe, KeepMe };
			private:
				 EStatus mStatus;
			protected:
				 void sleep(si64 ms);
			public:
				 Task() : mStatus( Unassigned ) {}
				 virtual ~Task() {}	//make sure derived class destructors are called
				 void set_status(EStatus status,bool lock=true); //Mustn't lock in a signal handler
				 EStatus query_status();
				 bool is_running();	//Shortcut for QueryStatus()==CTask::Running
				 bool is_busy();	//Shortcut for QueryStatus()!=CTask::Unassigned && QueryStatus()!=CTask::Stopped
				 virtual EExitCode execute() = 0;	//Should return when query_status() != Running
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 class Thread : protected SignalOne
	 {
				 Task*     mpTask;
				 pthread_t mTID;     //thread ID
				 pid_t     mPID;     //process ID
			private:
				 static void* static_thread_fn( void* pTask );
			public:
				 enum Type {NORMAL,REALTIME_RR,REALTIME_FIFO};
				 static const int NASTIEST; //Highest priority nice value
				 static const int NICEST; //Lowest priority nice value
			public:
				 Thread(unsigned _StackSize_kb=0);
				 virtual ~Thread();	//Waits for thread to exit before returning
				 bool set_scheduling(Type _Type);
				 bool set_nice(int _Nice); // NASTIEST<=nice<=NICEST
				 Task* lock_task();	//Returns job pointer (or null if idle) and guarantees not to delete job until UnlockTask()
				 void unlock_task();
				 bool is_idle();
				 void allocate_task(Task* pTask);	//Returns true on success, false if thread already has job
				 void stop_task();	//If there is a running task, sets status to Stopping
	 };

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

#endif	//THREAD_H
