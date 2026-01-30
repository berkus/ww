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
#ifndef MMAP_H
#define MMAP_H

#include "libcore/core.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 class MemoryMapEx : public rte { public: MemoryMapEx(const std::string& msg) : rte(msg) {} };

	 //////////////////////////////////////////////////////////////////////////////////
	 class MemoryMap {
				 int mFd;
				 ui8* mpBuf;
				 ui32 mOffset;
				 ui32 mLength;
				 ui32 mPAOffset; // Page Adjusted offset
			public:
				 enum { Read=1,Write=2,Shared=4,Private=8 };
				 MemoryMap(const std::string& _Filename,ui32 _Offset,ui32 _Length,int _Flags=(Read|Shared));
				 ~MemoryMap();
				 ui8* ptr();
				 ui32 offset();
				 ui32 length();
	 };

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

#endif //MMAP
