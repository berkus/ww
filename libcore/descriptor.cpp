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
#include "libcore/descriptor.hpp"
#include "libcore/mutex.hpp"
#include "libcore/clock.hpp"

//////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////
	 Mutex Descriptor::smRefCountMutex; 
	 std::map<int,ui32> Descriptor::smRefCount;

	 //////////////////////////////////////////////////////////////////////////////
	 int Descriptor::throw_error(int error)
	 {
			if (error<0)
			{
				 if (EINTR == errno) throw DescriptorExInterrupted();
				 if (EAGAIN == errno) throw DescriptorExInterrupted();
				 if (EWOULDBLOCK == errno) throw DescriptorExInterrupted();
				 throw DescriptorEx(error_string(errno));
			}
			return error;
	 }
	 
	 //////////////////////////////////////////////////////////////////////////////
	 void Descriptor::set(int _Descriptor) {
			if (is_valid()) close();			
			if ((mDescriptor = _Descriptor) != -1) {
				 smRefCountMutex.lock();
				 std::map<int,ui32>::iterator it = smRefCount.find(mDescriptor);
				 if (it == smRefCount.end())
						smRefCount[mDescriptor] = 1;
				 else
						it->second += 1;
				 smRefCountMutex.unlock();			
			}
	 }
	 
	 //////////////////////////////////////////////////////////////////////////////
	 void Descriptor::close()
	 {
			smRefCountMutex.lock();
			std::map<int,ui32>::iterator it = smRefCount.find(mDescriptor);
			assert(is_valid() and it != smRefCount.end());
			if (it->second == 1) {
				 if (0 != ::close(mDescriptor)) throw DescriptorEx("Close failed");
				 smRefCount.erase(it);
			} else
				 it->second -= 1;
			smRefCountMutex.unlock();
			mDescriptor = -1;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator==(const Descriptor& a,const Descriptor& b) {return (a.mDescriptor==b.mDescriptor);}
	 bool operator<(const Descriptor& a,const Descriptor& b) {return (a.mDescriptor<b.mDescriptor);}
	 bool operator>(const Descriptor& a,const Descriptor& b) {return (a.mDescriptor>b.mDescriptor);}
	 
	 //////////////////////////////////////////////////////////////////////////////
	 Descriptor::Descriptor(int _Descriptor) : mDescriptor(-1) { set(_Descriptor); }

	 //////////////////////////////////////////////////////////////////////////////
	 Descriptor::Descriptor(const Descriptor& d)  : mDescriptor(-1) { set(d.get()); }

	 //////////////////////////////////////////////////////////////////////////////
	 Descriptor::~Descriptor() {
			if (is_valid()) close();
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 DescriptorGroup::DescriptorGroup()
	 {
			for (int t=0; t<3; t++) {
				 FD_ZERO(&mSet[ 0 ][ t ]);
				 FD_ZERO(&mSet[ 1 ][ t ]);
			}
			mMaxFd=0;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void DescriptorGroup::add(EType _Type,const Descriptor& d)
	 {
			mArray[_Type].insert(d.get());
			FD_SET(d.get(),&mSet[0][_Type]);
			if (mMaxFd<d.get()) mMaxFd=d.get();
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void DescriptorGroup::remove(EType _Type,const Descriptor& d)
	 {
			std::set<int>::iterator it = mArray[_Type].find(d.get());
			if (it!=mArray[_Type].end())
			{
				 mArray[_Type].erase(it);
				 FD_CLR(d.get(),&mSet[0][_Type]);
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 int DescriptorGroup::select()
	 {
			//Make copies of the sets
			for (int t=0; t<3; t++) mSet[1][t] = mSet[0][t];
			int res = ::select(mMaxFd+1,&mSet[1][Readable],&mSet[1][Writeable],&mSet[1][Exceptional],0);
			return (Descriptor::throw_error(res));
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 int DescriptorGroup::select(si32& _Timeout_ms)
	 {
			//Make copies of the sets
			for (int t=0; t<3; t++) mSet[1][t] = mSet[0][t];

			if (_Timeout_ms < 0) throw DescriptorExTimeout();

			timeval tv;
			tv.tv_sec = _Timeout_ms / 1000;
			tv.tv_usec = (_Timeout_ms % 1000) * 1000;
			si64 _BaseTime = Clock::system_time();
			int _Res = ::select(mMaxFd+1,&mSet[1][Readable],&mSet[1][Writeable],&mSet[1][Exceptional],&tv);
			_Timeout_ms -= (int) Clock::elapsed_time(_BaseTime);

			if (_Res == 0)  throw DescriptorExTimeout();
			return (Descriptor::throw_error(_Res));
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Descriptor DescriptorGroup::get(EType _Type)
	 {
			int _Descriptor=-1;
			std::set<int>::iterator it;
			for (it=mArray[_Type].begin(); _Descriptor==-1 && it!=mArray[_Type].end(); it++)
				 if (FD_ISSET(*it,&mSet[1][_Type])) {
						_Descriptor = *it;
						FD_CLR(_Descriptor,&mSet[1][_Type]);
				 }
			return Descriptor(_Descriptor);
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////
