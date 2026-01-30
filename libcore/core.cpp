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
#include "libcore/core.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core
{
	 using namespace std;

	 char tolower(char a) {return ::tolower(a);}
	 string lower_case(const string& s)
	 {
			string lc(s);
			transform(lc.begin(),lc.end(),lc.begin(),tolower);
			return lc;
	 }
	 string String(si8 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(ui8 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(si16 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(ui16 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(si32 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(ui32 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(si64 n) {ostringstream ss;ss<<n;return ss.str();}
	 string String(ui64 n) {ostringstream ss;ss<<n;return ss.str();}

	 //////////////////////////////////////////////////////////////////////////////////
	 string error_string(int _Errno) {
			char _Buf[100];
			char* pResult = strerror_r(_Errno,_Buf,100);
			return (pResult ? string(pResult) : String(_Errno));
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool parse_param(int argc, char* argv[],map<string,vstring>& params)
	 {
			string label;
			for (int p=1; p<argc; p++) {
				 string sp = argv[p];
				 if (sp.compare(0,2,"--")==0) {
						label = sp.substr(2);
						params[label] = vstring();
				 }
				 else {
						if (!label.empty()) {
							 params[label].push_back(sp);
						}
						else
							 return false;
				 }
			}
			return true;
	 }

//////////////////////////////////////////////////////////////////////////////////
#ifdef _DEBUG
	 void debug_msg(const std::string& msg)
	 {
			perror((msg+std::string("\n")).c_str());
	 }

	 void drStruct::init(const std::string& msg)
	 {
			buf = std::string("(")+core::String(getpid())+std::string(") -> ")+msg+std::string("\n");
			perror(buf.c_str());
	 }

	 drStruct::~drStruct()
	 {
			buf.replace(buf.find("->"),2,"<-");
			perror(buf.c_str());
	 }
#endif
//////////////////////////////////////////////////////////////////////////////////

} //namespace core
