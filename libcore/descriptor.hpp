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
#ifndef DESCRIPTOR_H
#define DESCRIPTOR_H

#include "libcore/core.hpp"
#include <set>

namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 class DescriptorEx : public rte { public: DescriptorEx(const std::string& msg) : rte(msg) {} };
	 class DescriptorExInterrupted : public DescriptorEx { public: DescriptorExInterrupted() : DescriptorEx("Interrupted by signal") {} };
	 class DescriptorExTimeout : public DescriptorEx { public: DescriptorExTimeout() : DescriptorEx("Timeout") {} };
	 
	 //////////////////////////////////////////////////////////////////////////////////
	 class Descriptor
	 {
				 static class Mutex smRefCountMutex; 
				 static std::map<int,ui32> smRefCount;
				 int mDescriptor;
			public:
				 static int throw_error(int _Error);
				 bool is_valid() const { return (mDescriptor != -1); }
				 operator bool() const { return (mDescriptor != -1); }
				 void set(int _Descriptor);
				 int get() const { return mDescriptor; }
				 void close();
				 bool friend operator==(const Descriptor& a,const Descriptor& d);
				 bool friend operator<(const Descriptor& a,const Descriptor& d);
				 bool friend operator>(const Descriptor& a,const Descriptor& d);
				 Descriptor(int _Descriptor=-1);
				 Descriptor(const Descriptor& d);
				 virtual ~Descriptor();
	 };
	 
	 
	 //////////////////////////////////////////////////////////////////////////////////
	 class DescriptorGroup
	 {
				 std::set<int> mArray[3];
				 fd_set mSet[2][3];
				 int mMaxFd;	//Max file descriptor
			public:
				 enum EType { Readable,Writeable,Exceptional };
				 DescriptorGroup();
				 ~DescriptorGroup() {}
				 void add(EType type,const Descriptor& d);
				 void remove(EType type,const Descriptor& d);
				 //Select returns number of ready Descriptors. Throws exceptions on error or signal.
				 int select();
				 //Same as above, but can also throw DescriptorExTimeout. timeout_ms is always updated
				 int select(si32& _Timeout_ms);
				 // Get next ready Descriptor from set. Returns an Invalid Descriptor if no more
				 Descriptor get(EType _Type);
	 };
	 
} //namespace core

#endif	//DESCRIPTOR_H
