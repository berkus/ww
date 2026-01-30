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
#ifndef IA_H
#define IA_H

#include "libcore/core.hpp"
#include "libcore/mutex.hpp"

namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 //Internet Address
	 class IA : public sockaddr_in
	 {
				 static Mutex smMutex;
				 static ui32 smCacheSize;
				 static ui64 smCacheTime;
				 static std::map<std::string,std::pair<ui32,ui64> > smCache;
			public:
				 static void cache_size(int _Size);
				 IA(ui32 _Ip=0, ui16 _Port=0); //Zero port usually means 'pick one for me please'
				 IA(const std::string& _Address); //Format ip<:port> or domainname<:port>
				 void set(ui32 _Ip=0,ui16 _Port=0);
				 void set(std::string _Address);
				 void ip(ui32 _Ip);
				 ui32 ip() const;          //Returns the broadcast address if a subnet
				 void port(ui16 _Port);
				 ui16 port() const;
				 bool is_valid() const;
				 operator bool() const { return is_valid(); }
				 std::string ip_string() const; //Returns a.b.c.d
				 std::string str() const; // Returns ip<:port>
				 std::string fqdn() const;
				 bool friend operator==(const IA& a,const IA& b);
				 bool friend operator!=(const IA& a,const IA& b);
				 bool friend operator<(const IA& a,const IA& b);
				 friend std::ostream& operator<<(std::ostream& os,const IA& ia);
				 friend std::istream& operator>>(std::istream& is,IA& ia);
				 friend class Socket& operator<<(class Socket& oskt, const IA& ia);
				 friend class Socket& operator>>(class Socket& iskt, IA& ia);
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 //Internet Subnet
	 struct IS : public IA
	 {
				 ui32 mSubnet;  //Number between 0 and 32
				 IS(ui32 _Ip=0, ui16 _Port=0, ui32 _Subnet=32); //Zero port usually means 'pick one for me please'
				 IS(const std::string& _Address); //Format ip<:port></subnet bits> or domainname<:port></subnet bits>
				 void set(ui32 _Ip=0,ui16 _Port=0,ui32 _Subnet=32);
				 void set(std::string _Address);
				 void subnet(ui32 _Numbits);
				 ui32 subnet() const;
				 ui32 subnet_mask() const;
				 bool contains(const IA& _Ia) const;
				 std::string str() const; // Returns ip<:port></subnet>
				 bool friend operator==(const IS& a,const IS& b);
				 bool friend operator!=(const IS& a,const IS& b);
				 bool friend operator<(const IS& a,const IS& b);
				 friend std::ostream& operator<<(std::ostream& os,const IS& ia);
				 friend std::istream& operator>>(std::istream& is,IS& ia);
				 friend class Socket& operator<<(class Socket& oskt, const IS& ia);
				 friend class Socket& operator>>(class Socket& iskt, IS& ia);
	 };

} //namespace core

#endif	//IA_H
