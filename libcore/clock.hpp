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
#ifndef CLOCK_H
#define CLOCK_H

#include "libcore/core.hpp"
#include "libcore/mutex.hpp"


//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 namespace Time
	 {
			const si64 Millisecond = 1;
			const si64 Second = 1000 * Millisecond;
			const si64 Minute = 60 * Second;
			const si64 Hour = 60 * Minute;
			const si64 Day = 24 * Hour;
			const si64 Invalid = -1;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 struct Date //Uses Calendar values; month 1-12,day 1-31.
	 {
				 si32 mYear,mMonth,mDay,mHour,mMinute,mSecond,mMillisecond;
				 Date() {}
				 Date(si64 time);
				 Date(int year,int month=1,int day=1,int hour=0,int minute=0,int second=0,int millisecond=0);
				 void time(si64 _Time);
				 si64 time();
				 int day_of_week(); // Returns 0-6 (Sunday = 0)
				 friend std::istream& operator>>(std::istream& is,Date& d);
				 friend std::ostream& operator<<(std::ostream& os,Date& d);
				 enum eFormat {None,Short,Medium,Long};
				 std::string format(eFormat _DateFormat,eFormat _TimeFormat);
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 // Threadsafe clock
	 class Clock : Mutex
	 {
				 si64 mSystemBase;
				 si64 mBase;
				 bool mbRunning;
			public:
				 static si64 system_time();	//Returns the system time in ms
				 static si64 elapsed_time(si64 _Start);	//Returns the elapsed time since a given start in ms
				 Clock();
				 si64 set_utc();
				 si64 set(si64 time);
				 si64 start();
				 si64 stop();
				 bool is_running();
				 si64 time();
	 };

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

#endif	// CLOCK_H
