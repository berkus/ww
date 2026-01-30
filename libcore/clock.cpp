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
#include "libcore/clock.hpp"
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
using namespace std;
namespace core {
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
// Leap Year rule:
// Leap years occur every 4 years,except for years ending in 00 in which case it's
// only a leap year if divisible by 400.
// Therefore: 
//
//			Each leap century (0,400,800...) has 25 leap years :
//				0,4,8,12,16,20,24,28,32,36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96
//			which gives a total 100*365+25 = 36525 days
//
//			Each non-leap century (100,200,300,500,etc) has 24 leap years
//      (year 0 is NOT a leap year)
//			4,8,12,16,20,24,28,32,36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96
//			which gives a total 100*365+24 = 36524 days
//
//	We see symmetry every 4 centuries. Useful ones are 400yrs and 2000yrs
//
//			Every complete 400 years has 36525 + 3 * 36524 = 146097 days
//			Every complete 2000 years has 146097 * 5 days
//
// Note that Jan 1st of the year 0 was a Thursday  :)
//
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
const int DaysPerLeapCentury = 100*365 + 25;
const int DaysPerNonLeapCentury = 100*365 + 24;
const int DaysPer400years = DaysPerLeapCentury + 3 * DaysPerNonLeapCentury;
const int DaysPer2000years = DaysPer400years * 5;

const int DaysInMonth[2][12] = {{31,28,31,30,31,30,31,31,30,31,30,31},
																{31,29,31,30,31,30,31,31,30,31,30,31}};
const int MonthlyTotal[2][13] = {{0,31,59,90,120,151,181,212,243,273,304,334,365},
																 {0,31,60,91,121,152,182,213,244,274,305,335,366}};

inline int leap(int _Year) {return((!(_Year&3)&&((_Year%100)||!(_Year%400)))?1:0);}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
Date::Date(si64 _Time) { time(_Time); }
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
Date::Date(int _Year,int _Month,int _Day,int _Hour,int _Minute,int _Second,int _Millisecond)
{
	mYear = _Year; mMonth = _Month; mDay = _Day; mHour = _Hour; mMinute = _Minute;
	mSecond = _Second; mMillisecond = _Millisecond;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
void Date::time(si64 _Time)
{
	mYear = 0;
	mMonth = 1;	//calendar value (1-12,not 0-11)
	_Time -= (mDay = (int) (_Time / Time::Day)) * Time::Day;
	_Time -= (mHour = (int) (_Time / Time::Hour)) * Time::Hour;
	_Time -= (mMinute = (int) (_Time / Time::Minute)) * Time::Minute;
	_Time -= (mSecond = (int) (_Time / Time::Second)) * Time::Second;
	_Time -= (mMillisecond = (int) (_Time / Time::Millisecond)) * Time::Millisecond;
	assert(0 == _Time);

	//Find to nearest 2000years
	int _Div = mDay / DaysPer2000years;
	mYear += _Div * 2000;
	mDay -= _Div * DaysPer2000years;
	//Find to nearest 400 years
	_Div = mDay / DaysPer400years;
	mYear += _Div * 400;
	mDay -= _Div * DaysPer400years;
	//Find to nearest 100 years. First century must be 400yr aligned,and thus a leap century
	if  (mDay >= DaysPerLeapCentury)
	{
		mDay -= DaysPerLeapCentury;
		_Div = mDay / DaysPerNonLeapCentury;
		mYear += (_Div+1) * 100;
		mDay -= _Div * DaysPerNonLeapCentury;
	}
	//Find to nearest 4 years (1st year of 1st quad might be a leap year. 1st yr of subsequent quads definately are)
	int _DaysInFirstQuad = 365*4 + leap(mYear);
	if (mDay >= _DaysInFirstQuad)
	{
		mDay -= _DaysInFirstQuad;
		_Div = mDay / (365*4+1);
		mYear += (_Div+1) * 4;
		mDay -= _Div * (365*4+1);
	}
	//Find actual year (1st year might be a leap year,subsequent years definately aren't)
	int _DaysInFirstYear = 365 + leap(mYear);
	if (mDay >= _DaysInFirstYear)
	{
		mDay -= _DaysInFirstYear;
		_Div = mDay / 365;
		mYear += _Div + 1;
		mDay -= _Div * 365;
	}

	//Find month
	const int* pmt = MonthlyTotal[ leap(mYear) ];
	while (mDay > pmt[mMonth]) mMonth++;
	mDay -= pmt[mMonth-1];

	//Just the day left. Change to calendar day (1-31 rather than 0-30)
	mDay++;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Date::time()
{
	if (mYear < 0
		|| mMonth < 1 || mMonth > 12
		|| mDay < 1 || mDay > DaysInMonth[ leap(mYear) ][ mMonth-1 ]
		|| mHour < 0 || mHour > 23
		|| mMinute < 0 || mMinute > 59
		|| mSecond < 0 || mSecond > 59
		|| mMillisecond < 0 || mMillisecond > 999)
		return Time::Invalid;

	int _Days=0;

	int _Years = mYear;
	// Sum to nearest 2000years
	int _Div = _Years / 2000;
	_Years -= _Div * 2000;
	_Days += _Div * DaysPer2000years;
	// Sum to nearest 400years
	_Div = _Years / 400;
	_Years -= _Div * 400;
	_Days += _Div * DaysPer400years;
	// Sum to nearest 100 years. First century must be 400yr aligned,and thus a leap century
	_Div = _Years / 100;
	if (_Div)
	{
		_Years -= _Div * 100;
		_Days += DaysPerLeapCentury + (_Div-1) * DaysPerNonLeapCentury;
	}
	//Sum to nearest 4 years (1st year of 1st quad might be a leap year. 1st year of every other quad is a leapyear)
	_Div = _Years / 4;
	if (_Div)
	{
		_Days += 365*4 + leap(mYear - _Years) + (_Div-1) * (365*4+1);
		_Years -= _Div * 4;
	}
	//Sum to actual year (1st year might be a leap year)
	if (_Years)
		_Days += _Years * 365 + leap(mYear - _Years);

	//Add on monthly total
	_Days += MonthlyTotal[ leap(mYear) ][ mMonth-1 ];
	//And the day of month (less one to convert from 1-31 to 0-30)
	_Days += mDay - 1;

	return (_Days * Time::Day + mHour * Time::Hour + mMinute * Time::Minute
					+ mSecond * Time::Second + mMillisecond * Time::Millisecond);
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
int Date::day_of_week()
{
	return  (int) ((time() / Time::Day +6) % 7);
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
istream& operator>>(istream& is,Date& d)
{
	is>>dec>>d.mYear>>d.mMonth>>d.mDay>>d.mHour>>d.mMinute>>d.mSecond>>d.mMillisecond;
	return is;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
ostream& operator<<(ostream& os,Date& d)
{
	os<<dec<<d.mYear<<" "<<d.mMonth<<" "<<d.mDay<<" "<<d.mHour<<" "<<d.mMinute
		<<" "<<d.mSecond<<" "<<d.mMillisecond;
	return os;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
string Date::format(eFormat _DateFormat,eFormat _TimeFormat)
{
	const char* DayOfWeek[]={"Sunday","Monday","Tuesday","Wednesday","Thursday",
													 "Friday","Saturday"};
	const char* Month[] = {"January","February","March","April","May","June","July",
												 "August","September","October","November","December"};
	const char* DayOfMonth[] = {"1st","2nd","3rd","4th","5th","6th","7th","8th","9th",
												"10th","11th","12th","13th","14th","15th","16th","17th",
												"18th","19th","20th","21st","22nd","23rd","24th","25th",
												"26th","27th","28th","29th","30th","31st"};
	ostringstream ss;

	switch(_DateFormat)
	{
		 case Long:
				ss<<DayOfWeek[day_of_week()]<<' ';
		 case Medium:
				ss<<DayOfMonth[mDay-1]<<' '<<Month[mMonth-1]<<' '<<mYear;
				break;
		 case Short:
				ss<<setfill('0')<<setw(4)<<mYear<<'-'<<setw(2)<<mMonth<<'-'<<setw(2)<<mDay;
				break;
		 case None:
				break;
	}
	
	if (_TimeFormat!=None)
	{
		if (_DateFormat!=None) ss<<' ';
		ss<<setfill('0')<<setw(2)<<mHour<<':'<<setw(2)<<mMinute;
		if (_TimeFormat==Medium || _TimeFormat==Long)
			ss<<':'<<setw(2)<<mSecond;
		if (_TimeFormat==Long)
			ss<<':'<<setw(3)<<mMillisecond;
	}

	return ss.str();
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::system_time()
{
	struct timeb st;
	ftime(&st);
	return (st.time * Time::Second + st.millitm * Time::Millisecond);
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::elapsed_time(si64 _Start)
{
	return (system_time() - _Start);
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
Clock::Clock()
{
	mSystemBase = 0;
	mBase = 0;
	mbRunning = false;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::set_utc()
{
	lock();
	mSystemBase = 0;
	si64 _Time = mBase = Date(1970).time()+system_time();
	unlock();
	return _Time;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::set(si64 _Time)
{
	lock();
	mSystemBase = system_time();
	mBase = _Time;
	unlock();
	return _Time;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::start()
{
	lock();
	mSystemBase = system_time();
	mbRunning = true;
	si64 _Time = mBase;
	unlock();
	return _Time;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::stop()
{
	lock();
	if (mbRunning)
	{
		si64 _SysTime=system_time();
		mBase+=(_SysTime-mSystemBase);
		mSystemBase = _SysTime;
	}
	mbRunning = false;
	si64 _Time = mBase;
	unlock();
	return _Time;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
bool Clock::is_running() {return mbRunning;}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
si64 Clock::time()
{
	lock();
	si64 _SysTime=(mbRunning?system_time():mSystemBase);
	si64 _Time = mBase+(_SysTime-mSystemBase);
	unlock();
	return _Time;
}
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
} //namespace core
