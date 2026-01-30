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
#ifndef EVENTMANAGER_H
#define EVENTMANAGER_H

#include "libcore/core.hpp"
#include "libcore/mutex.hpp"
#include "libcore/thread.hpp"
#include "libcore/clock.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 class Event
	 {
			public:
				 enum EExitCode { DeleteMe, KeepMe } mOnManagerDestruction;
				 virtual EExitCode execute() = 0;	//Override Execute to do the work.
				 Event(EExitCode _OnManagerDestruction) : mOnManagerDestruction(_OnManagerDestruction) {}
				 virtual ~Event() {}	//make sure derived class destructors are called
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 class EventManager : protected SignalOne
	 {
				 friend class EventWorker;
				 Clock& mClock;
				 std::list<Thread*> mThreads;
				 std::multimap<si64,Event*> mEvents;
				 std::multimap<si64,Event*>::iterator mIter;
				 void process();
			public:
				 EventManager(Clock& _Clock,ui32 _NumThreads,int _Nice=0);
				 ~EventManager();
				 void schedule_absolute(Event* pEvent,si64 _Time );	//Absolute time
				 void schedule_relative(Event* pEvent,si64 _Period );	//Relative to Now
	 };

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

#endif	//EVENTMANAGER_H
