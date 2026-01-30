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
#include "libcore/mutex.hpp"
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
namespace core {
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
Mutex::Mutex()
{
	debug_only(mThreadID=0);
	debug_only(mCount=0);
	pthread_mutexattr_t _Attrib;
	pthread_mutexattr_init(&_Attrib);
	pthread_mutexattr_settype(&_Attrib,PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&mMutex,&_Attrib);
}
//////////////////////////////////////////////////////////////////////////////////
Mutex::~Mutex()
{
	assert(0 == mThreadID);
	pthread_mutex_destroy(&mMutex);
}
//////////////////////////////////////////////////////////////////////////////////
void Mutex::lock()
{
	pthread_mutex_lock(&mMutex);
	debug_only(mThreadID = pthread_self());
	debug_only(mCount++);
}
//////////////////////////////////////////////////////////////////////////////////
	 bool Mutex::try_lock()
{
	bool _Res = (pthread_mutex_trylock(&mMutex) ? false : true);
	debug_only(if (_Res) mThreadID = pthread_self());
	return _Res;
}
//////////////////////////////////////////////////////////////////////////////////
void Mutex::unlock()
{
	assert(pthread_self() == mThreadID);
	debug_only(if (--mCount == 0) mThreadID = 0);
	pthread_mutex_unlock(&mMutex);
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
Signal::Signal(bool bBroadcast)
{
	mbBroadcast = bBroadcast;
	pthread_cond_init(&mConditional,NULL);
}
//////////////////////////////////////////////////////////////////////////////////
Signal::~Signal()
{
	pthread_cond_destroy(&mConditional);
}
//////////////////////////////////////////////////////////////////////////////////
Signal::Result Signal::wait(int _Timeout_ms)
{
	assert(pthread_self() == mThreadID);
	debug_only(mThreadID = 0);
	// Atomically release Mutex and wait for either event object to be signalled,
	// or timeout
	int _Res;
	if (_Timeout_ms < 0)
		_Res = pthread_cond_wait(&mConditional,&mMutex);
	else
	{
		struct timeb st;	//st.time (seconds) and st.millitm (milliseconds)
		ftime(&st);

		si64 _AbsTime = st.time * si64(1000000000) + st.millitm * si64(1000000)
			+ _Timeout_ms * si64(1000000);
		struct timespec ts;
		ts.tv_sec = (long) (_AbsTime / si64(1000000000));
		ts.tv_nsec = (long) (_AbsTime % si64(1000000000));

		_Res = pthread_cond_timedwait(&mConditional,&mMutex,&ts);
	}
	debug_only(mThreadID = pthread_self());
	switch (_Res)
	{
		case 0: return Signal::Success;
		case ETIMEDOUT: return Signal::Timeout;
		default: return Signal::Error;
	}		
}
//////////////////////////////////////////////////////////////////////////////////
void Signal::wake()
{
	mbBroadcast ? pthread_cond_broadcast(&mConditional)
		: pthread_cond_signal(&mConditional);
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
} //namespace core
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
