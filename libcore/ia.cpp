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
#include "libcore/ia.hpp"
#include "libcore/socket.hpp"
#include "libcore/mutex.hpp"

//////////////////////////////////////////////////////////////////////////////
namespace core {

	 using std::string;
	 using std::istream;
	 using std::ostream;
	 using std::map;
	 using std::pair;

	 //////////////////////////////////////////////////////////////////////////////////
	 Mutex IA::smMutex;
	 ui32 IA::smCacheSize=0;
	 ui64 IA::smCacheTime=0;
	 map<string,pair<ui32,ui64> > IA::smCache; //cache of resolved internet addresses

	 //////////////////////////////////////////////////////////////////////////////////
	 void IA::cache_size(int _Size) {
			smMutex.lock();
			smCacheSize = _Size;
			if (_Size==0) smCache.clear();
			smMutex.unlock();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 IA::IA(ui32 _Ip, ui16 _Port) { set(_Ip,_Port); }

	 //////////////////////////////////////////////////////////////////////////////
	 IA::IA(const string& _Address) { set(_Address); }

	 //////////////////////////////////////////////////////////////////////////////
	 void IA::set(ui32 _Ip, ui16 _Port)
	 {
			sin_family = AF_INET;
			memset(&sin_zero,0,8);
			ip(_Ip);
			port(_Port);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void IA::set(string _Address)
	 {
			sin_family = AF_INET;
			memset(&sin_zero,0,8);

			sin_addr.s_addr = htonl(INADDR_ANY);

			//See if we have a colon seperated port or  a slash seperated subnet
			string::size_type colon = _Address.find(':');
			sin_port = htons(colon != string::npos ? atoi(_Address.substr(colon+1).c_str()) : 0);
			_Address = _Address.substr(0,colon);

			if (!_Address.empty()) {
				 if (string::npos == _Address.find_first_not_of("1234567890.",0)) {
						//Dot seperated IP _Address a<.b<.c<.d>>>
						_Address += ".0.0.0.";
						string::size_type dot1 = _Address.find('.');
						string::size_type dot2 = _Address.find('.',dot1+1);
						string::size_type dot3 = _Address.find('.',dot2+1);
						string::size_type dot4 = _Address.find('.',dot3+1);
						ip(((atoi(_Address.substr(0,dot1).c_str())<<24)&0xff000000)
							 | ((atoi(_Address.substr(dot1+1,dot2-dot1-1).c_str())<<16)&0x00ff0000)
							 | ((atoi(_Address.substr(dot2+1,dot3-dot2-1).c_str())<<8)&0x0000ff00)
							 | ((atoi(_Address.substr(dot3+1,dot4-dot3-1).c_str()))&0xff));
				 } else {
						//Must be a dns name then...
						smMutex.lock();
						if (smCacheSize>0) {
							 map<string,pair<ui32,ui64> >::iterator iter = smCache.find(_Address);
							 if (iter != smCache.end()) {
									ip(iter->second.first);
									iter->second.second = smCacheTime++;
							 }
							 else {
									addrinfo* pAddrInfoList=0;
									if (0 == getaddrinfo(_Address.c_str(),NULL,NULL,&pAddrInfoList)) {
										 sin_addr = reinterpret_cast<sockaddr_in*>(pAddrInfoList->ai_addr)->sin_addr;
										 freeaddrinfo(pAddrInfoList);
										 smCache[_Address] = pair<ui32,ui64>(ip(),smCacheTime++);
										 while (smCache.size() > smCacheSize) {
												map<string,pair<ui32,ui64> >::iterator oldest = smCache.end();
												for (map<string,pair<ui32,ui64> >::iterator i=smCache.begin(); i!=smCache.end(); i++)
													 if (oldest==smCache.end() or i->second.second < oldest->second.second)
															oldest = i;
												smCache.erase(oldest);
										 }
									}
							 }
							 smMutex.unlock();
						} else {
							 smMutex.unlock();
							 addrinfo* pAddrInfoList=0;
							 if (0 == getaddrinfo(_Address.c_str(),NULL,NULL,&pAddrInfoList)) {
									sin_addr = reinterpret_cast<sockaddr_in*>(pAddrInfoList->ai_addr)->sin_addr;
									freeaddrinfo(pAddrInfoList);
							 }
						}
				 }
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void IA::ip(ui32 _Ip) { sin_addr.s_addr = htonl(_Ip); }

	 //////////////////////////////////////////////////////////////////////////////////
	 ui32 IA::ip() const { return (ntohl(sin_addr.s_addr)); }

	 //////////////////////////////////////////////////////////////////////////////
	 void IA::port(ui16 _Port) { sin_port = htons(_Port); }

	 //////////////////////////////////////////////////////////////////////////////
	 ui16 IA::port() const { return ntohs(sin_port); }

	 //////////////////////////////////////////////////////////////////////////////
	 bool IA::is_valid() const  { return (INADDR_ANY != sin_addr.s_addr); }

	 //////////////////////////////////////////////////////////////////////////////
	 string IA::ip_string() const
	 {
			ui32 _Ip = ip();
			return (String((_Ip>>24)&0xff) + string(".") +
							String((_Ip>>16)&0xff) + string(".") +
							String((_Ip>>8)&0xff) + string(".") +
							String(_Ip&0xff));
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 string IA::str() const
	 {
			return (ip_string()+(port() != 0 ? string(":") + String(port()) : string("")));
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 string IA::fqdn() const {
			string fqdn;
			addrinfo* pAddrInfoList=0;
			if (0 == getaddrinfo(ip_string().c_str(),NULL,NULL,&pAddrInfoList)) {
				 if (pAddrInfoList->ai_canonname != 0)
						fqdn = string(pAddrInfoList->ai_canonname);
				 freeaddrinfo(pAddrInfoList);
			}
			return fqdn;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator==(const IA& a,const IA& b) {
			return (a.sin_addr.s_addr == b.sin_addr.s_addr
							&& a.sin_port == b.sin_port);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator!=(const IA& a,const IA& b) { return !(a == b); }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator<(const IA& a,const IA& b)
	 {
			return ((a.sin_addr.s_addr < b.sin_addr.s_addr)
							|| (a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port < b.sin_port));
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 ostream& operator<<(ostream& os,const IA& ia) {
			return (os << ia.str());
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 istream& operator>>(istream& is,IA& ia) {
			string ias;
			is >> ias;
			ia.set(ias);
			return is;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& oskt, const IA& ia) {
			return oskt << ia.ip() << ia.port();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& iskt, IA& ia) {
			ui32 ip;
			ui16 port;
			iskt >> ip >> port;
			ia.set(ip,port);
			return iskt;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 IS::IS(ui32 _Ip, ui16 _Port, ui32 _Subnet) { set(_Ip,_Port,_Subnet); }

	 //////////////////////////////////////////////////////////////////////////////
	 IS::IS(const string& _Address) { set(_Address); }

	 //////////////////////////////////////////////////////////////////////////////
	 void IS::set(ui32 _Ip, ui16 _Port, ui32 _Subnet)
	 {
			assert(_Subnet <= 32);
			IA::set(_Ip,_Port);
			mSubnet = _Subnet;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void IS::set(string _Address)
	 {
			string::size_type _Slash = _Address.find('/');
			IA::set(_Address.substr(0,_Slash));
		  mSubnet = (_Slash != string::npos ? atoi(_Address.substr(_Slash+1).c_str()) : 32);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void IS::subnet(ui32 _Subnet) { mSubnet = _Subnet; }

	 //////////////////////////////////////////////////////////////////////////////
	 ui32 IS::subnet() const { return mSubnet; }

	 //////////////////////////////////////////////////////////////////////////////
	 ui32 IS::subnet_mask() const { return (0xffffffff << (32-mSubnet)); }

	 //////////////////////////////////////////////////////////////////////////////
	 bool IS::contains(const IA& ia) const {
			return ((ip() & subnet_mask()) == (ia.ip() & subnet_mask()));
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 string IS::str() const
	 {
			return (IA::str() + (mSubnet < 32 ? string("/") + String(mSubnet) : string("")));
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator==(const IS& a,const IS& b) {
			return (a.sin_addr.s_addr == b.sin_addr.s_addr
							&& a.sin_port == b.sin_port
							&& a.mSubnet == b.mSubnet);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator!=(const IS& a,const IS& b) { return !(a == b); }

	 //////////////////////////////////////////////////////////////////////////////
	 bool operator<(const IS& a,const IS& b)
	 {
			return ((a.sin_addr.s_addr < b.sin_addr.s_addr)
							|| (a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port < b.sin_port));
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 ostream& operator<<(ostream& s,const IS& is) {
			return (s << is.str());
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 istream& operator>>(istream& s,IS& is) {
			string iss;
			s >> iss;
			is.set(iss);
			return s;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& oskt, const IS& is) {
			return oskt << is.ip() << is.port() << is.subnet();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& iskt, IS& is) {
			ui32 ip;
			ui16 port;
			ui32 subnet;
			iskt >> ip >> port >> subnet;
			is.set(ip,port,subnet);
			return iskt;
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////
