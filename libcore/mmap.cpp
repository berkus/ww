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
#include "libcore/mmap.hpp"
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 using namespace std;

	 //////////////////////////////////////////////////////////////////////////////////
	 MemoryMap::MemoryMap(const string& _Filename,ui32 _Offset,ui32 _Length,int _Flags) {
			mFd = -1;
			mpBuf = (ui8*) MAP_FAILED;
			mOffset = _Offset;
			mLength = _Length;
			//mmap offset parameter must be multiple of the page size.
			mPAOffset = _Offset % getpagesize();

			mode_t _Mode=0;
			int _Protection=PROT_NONE;
			if ((_Flags&Read) && (_Flags&Write)) {
				 _Mode = O_RDWR;
				 _Protection = (PROT_READ|PROT_WRITE);
			}
			else if (_Flags&Read) {
				 _Mode = O_RDONLY;
				 _Protection = PROT_READ;
			}
			else if (_Flags&Write) {
				 _Mode = O_WRONLY;
				 _Protection = PROT_WRITE;
			}
			
			int _Type = 0;
			if (_Flags&Shared)
				 _Type = MAP_SHARED;
			else if (_Flags&Private)
				 _Type = MAP_PRIVATE;

			if ((mFd = open(_Filename.c_str(),_Mode)) == -1)
				 throw MemoryMapEx(string("MemoryMap: Couldn't open file ")+_Filename+string(" : ")+error_string(errno));

			if ((mpBuf = (ui8*) mmap(0,mLength+mPAOffset,_Protection,_Type,mFd,mOffset-mPAOffset)) == MAP_FAILED) {
				 close(mFd);
				 mFd = -1;
				 throw MemoryMapEx(string("MemoryMap: Couldn't map file ")+_Filename+string(" : ")+error_string(errno));
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 MemoryMap::~MemoryMap() {
			if (mpBuf != MAP_FAILED)
				 munmap(mpBuf,mLength+mPAOffset);
			if (mFd != -1)
				 if (close(mFd) != 0)
						throw rte("~MemoryMap: close failed : "+string(" : ")+error_string(errno));
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 ui8* MemoryMap::ptr() { return (mpBuf+mPAOffset); }
	 ui32 MemoryMap::offset() { return mOffset; }
	 ui32 MemoryMap::length() { return mLength; }

} //namespace core
