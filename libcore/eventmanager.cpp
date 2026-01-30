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
#include "libcore/eventmanager.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 class EventWorker : public Task
	 {
				 EventManager* mpManager;
			public:
				 EventWorker(EventManager* pManager) : mpManager(pManager) {}
				 EExitCode execute() {
						while (is_running()) mpManager->process();
						return Task::DeleteMe;
				 }
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 void EventManager::process()
	 {
			SignalOne::lock();
			if (!mEvents.empty()) {
				 std::multimap<si64,Event*>::iterator it=mEvents.begin();
				 si64 _Delta = it->first - mClock.time();
				 if (_Delta<=0) {
						Event* pEvent = it->second;
						mEvents.erase(it);
						SignalOne::unlock();
						if (pEvent->execute() == Event::DeleteMe)
							 delete pEvent;
				 } else {
						wait(_Delta < Time::Second ? _Delta : Time::Second); //Unlock, wait, lock
						SignalOne::unlock();
				 }
			} else {
				 wait(Time::Second);	//Unlocks,waits max 1second,locks
				 SignalOne::unlock();
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 EventManager::EventManager(Clock& _Clock,ui32 _NumThreads,int _Nice)
			: mClock(_Clock)
	 {
			try {
				 while (_NumThreads--) {
						Thread* pt = new Thread();
						pt->set_nice(_Nice);
						pt->allocate_task(new EventWorker(this));
						mThreads.push_back(pt);
				 }
			} catch(const ThreadExCreate& ex) {}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 EventManager::~EventManager()
	 {
			//Ask all the worker threads to stop
			for (std::list<Thread*>::iterator it=mThreads.begin(); it!=mThreads.end();it++)
				 (*it)->stop_task();

			//Delete the threads (Destructor waits for its thread to stop first)
			for (std::list<Thread*>::iterator it=mThreads.begin(); it!=mThreads.end();it++)
				 delete (*it);

			//Delete any remaining tasks which asked
			for(std::multimap<si64,Event*>::iterator i = mEvents.begin(); i != mEvents.end(); i++)
				 if (i->second->mOnManagerDestruction == Event::DeleteMe)
						delete i->second;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void EventManager::schedule_absolute(Event* pEvent,si64 _Time)
	 {
			SignalOne::lock();
			std::multimap<si64,Event*>::iterator it=mEvents.insert(std::pair<si64,Event*>(_Time,pEvent));
			//If this is the earliest event in the list,Signal to wake a worker thread
			if (it==mEvents.begin())
				 wake();
			SignalOne::unlock();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void EventManager::schedule_relative(Event* pEvent,si64 _Period)
	 {
			assert(_Period>=0);
			schedule_absolute(pEvent,mClock.time() + _Period);
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

