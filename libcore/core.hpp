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

#ifndef CORE_H
#define CORE_H

//////////////////////////////////////////////////////////////////////////////////
//Platform independant
#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <list>
#include <vector>
#include <deque>
#include <queue>
#include <stack>
#include <map>
#include <set>
#include <string>
#include <cctype>
#include <ctime>
#include <cassert>
#include <cstring>
#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <pthread.h>
#include <sys/types.h>
#include <sys/timeb.h>
#include <cfloat>
#include <bzlib.h>

#include <sys/time.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <errno.h>
#include <inttypes.h>
#include <syslog.h>
#include <unistd.h>
#include <signal.h>
#include <utime.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>

namespace core
{
	 typedef std::runtime_error rte;
	 typedef unsigned char uchar;

   //////////////////////////////////////////////////////////////////////////////////
	 typedef  int8_t si8;
	 typedef  int16_t si16;
	 typedef  int32_t si32;
	 typedef  int64_t si64;
	 typedef  uint8_t ui8;
	 typedef  uint16_t ui16;
	 typedef  uint32_t ui32;
	 typedef  uint64_t ui64;

   //////////////////////////////////////////////////////////////////////////////////
   // Other useful stuff
	 typedef std::vector<std::string> vstring;
	 typedef std::deque<std::string> dqstring;
	 typedef std::queue<std::string> qstring;
	 typedef std::stack<std::string> sstring;

	 std::string lower_case(const std::string& s);

	 std::string String(si8 n);
	 std::string String(ui8 n);
	 std::string String(si16 n);
	 std::string String(ui16 n);
	 std::string String(si32 n);
	 std::string String(ui32 n);
	 std::string String(si64 n);
	 std::string String(ui64 n);

	 std::string error_string(int _Errno); //Threadsafe errno to string mapping

	 bool parse_param(int argc,char* argv[],std::map<std::string,vstring>&);

	 const ui32 BYTES = 1;
	 const ui32 KILOBYTES = 1024;
	 const ui32 MEGABYTES = 1024*1024;
	 const ui32 GIGABYTES = 1024*1024*1024;

//////////////////////////////////////////////////////////////////////////////////
// Useful Debug macros
//
//	debug_msg(const string& msg)       Prints formatted message to the best available debug output device
//	debug_register(const string& msg)  Registers function entry and exit, with optional formatted string
//	debug_only(a)                      Only exists in debug version ( whole line removed in Release version! )
#ifdef _DEBUG
	 void debug_msg(const std::string& msg);

	 //This is slightly more convoluted than strictly necessary, but use of the init() fn rather than just
	 //the consructor gets rid of "Unused variable" warnings
	 struct drStruct { std::string buf; void init(const std::string& msg); ~drStruct(); };
#define debug_register(x) drStruct ___dr; ___dr.init(x);

#define debug_only(a) a
#else
#define debug_msg(a)
#define debug_register(a)
#define debug_only(a)
#endif
	 
} //namespace core

#endif	//CORE_H
