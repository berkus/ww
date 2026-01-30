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
#include "libcore/socket.hpp"
#include "libcore/mutex.hpp"
#include "libcore/clock.hpp"

//////////////////////////////////////////////////////////////////////////////
namespace core {

	 using std::string;
	 using std::ostream;
	 using std::istream;

	 //////////////////////////////////////////////////////////////////////////////
	 debug_only(static bool mbIsInitialised = false);

	 //////////////////////////////////////////////////////////////////////////////
	 bool Socket::initialise()
	 {
			assert(!mbIsInitialised);
			debug_only(mbIsInitialised = true);
			return true;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void Socket::release()
	 {
			assert(mbIsInitialised);
			debug_only(mbIsInitialised = false);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket::Socket(Type _Type)
	 {
			mTimeout=0;
			switch (_Type) {
				 case core::Socket::UDP:
						assert(mbIsInitialised);
						set(socket(AF_INET,SOCK_DGRAM,0));
						break;
				 case core::Socket::TCP:
						assert(mbIsInitialised);
						set(socket(AF_INET,SOCK_STREAM,0));
						break;
				 case core::Socket::INVALID:
						//Do nothing; Descriptor already constructed invalid
						return;
			};
			
			if (!is_valid())
				 throw SocketEx("Couldn't create a socket");
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket::Socket(const Socket& s) : Descriptor(s) {
			assert(mbIsInitialised);
			mTimeout = s.mTimeout;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket::Socket(const Descriptor& d) : Descriptor(d) {
			assert(mbIsInitialised);
			mTimeout = 0;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket& Socket::bind(const IA& _Local)
	 {
			assert(is_valid());
			if (0 != ::bind(get(),(sockaddr*) &_Local,sizeof(sockaddr_in)))
				 throw SocketEx("Bind failed");
			return *this;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket& Socket::connect(const IA& _Remote)
	 {
			assert(is_valid());
			if (0 != ::connect(get(),(sockaddr*) &_Remote,sizeof(sockaddr_in)))
				 throw SocketEx("Connect failed");
			return *this;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket& Socket::listen(int _Backlog)
	 {
			assert(mbIsInitialised && is_valid());
			if (0 != ::listen(get(),_Backlog))
				 throw SocketEx("Listen failed");
			return *this;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket& Socket::enable_broadcast()
	 {
			const int on = 1;
			if (0 != setsockopt(get(),SOL_SOCKET,SO_BROADCAST,(char*) &on,sizeof(on)))
				 throw SocketEx("enable_broadcast() failed");
			return *this;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket& Socket::set_nonblocking()
	 {
			int val = fcntl(get(),F_GETFL,0);
			if (-1 == val)
				 throw SocketEx("set_nonblocking() failed");
			if (-1 == fcntl(get(),F_SETFL,val | O_NONBLOCK))
				 throw SocketEx("set_nonblocking() failed");
			return *this;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket& Socket::set_reusable()
	 {
			int on=1;
			if (0 != setsockopt(get(), SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)))
				 throw SocketEx("set_reusable() failed");
			return *this;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 Socket Socket::accept()
	 {
			assert(mbIsInitialised && is_valid());
			Socket s;
			s.set(throw_error(::accept(get(),0,0)));
			return s;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 int Socket::send(const void* pBuffer,int _Count,const IA* pIARemote)
	 {
			assert(mbIsInitialised && is_valid());
			int _Res = (pIARemote)
				 ? ::sendto(get(),(const char*)pBuffer,_Count,0,(sockaddr*) pIARemote,sizeof(sockaddr_in))
				 : ::send(get(),(const char*)pBuffer,_Count,0);

			return throw_error(_Res);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 int Socket::receive(void* pBuffer,int _Count,IA* pIARemote)
	 {
			assert(mbIsInitialised && is_valid());
			socklen_t fromLen = sizeof(sockaddr_in);
			int _Res = (pIARemote)
				 ? ::recvfrom(get(),(char*)pBuffer,_Count,0,(sockaddr*) pIARemote,&fromLen)
				 : ::recv(get(),(char*)pBuffer,_Count,0);

			return throw_error(_Res);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void Socket::bsend(const char*& pBuffer,int& _Size,const IA* pIARemote)
	 {
			assert(mbIsInitialised && is_valid());

			//0 size datagrams are legal, so do loop at least once
			do {
				 int _Sent = send(pBuffer,_Size,pIARemote);
				 if (_Size>0 and _Sent==0) throw SocketExRemoteClosure();
				 pBuffer+=_Sent; _Size-=_Sent;
			} while (_Size>0);
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void Socket::breceive(char*& pBuffer,int& _Size,IA* pIARemote)
	 {
			assert(mbIsInitialised && is_valid());
	
			while (_Size>0)
			{
				 int _Received = receive(pBuffer,_Size,pIARemote);
				 if (_Received==0) throw SocketExRemoteClosure();
				 pBuffer+=_Received; _Size-=_Received;
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Socket::sbsend(const void* pBuffer,int _Size,const IA* pIARemote)
	 {
			bsend((const char*&)pBuffer,_Size,pIARemote);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Socket::sbreceive(void* pBuffer,int _Size,IA* pIARemote)
	 {
			breceive((char*&)pBuffer,_Size,pIARemote);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Socket::sbsend(const Packet* pdg,const IA* pIARemote)
	 {
			int _Size = pdg->size();
			bsend((const char*&)pdg,_Size,pIARemote);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Socket::sbreceive(ui32 _MaxSize,IA* pIARemote)
	 {
			ui32 _Size;
			char* p = (char*)&_Size;
			int _Count = sizeof(_Size);
			breceive(p,_Count,pIARemote);
			if (_Size<sizeof(Packet) || _Size>_MaxSize) throw SocketEx("Illegal packet size received");
			Packet* pdg = Packet::create(_Size);
			try {
				 p = (char*)&(pdg->mDataSize);
				 _Count = _Size-sizeof(_Size);
				 breceive(p,_Count,pIARemote);
				 if (!pdg->validate())
						throw SocketEx("Packet validation failed");
			} catch (const SocketEx& ex) {
				 Packet::destroy(pdg);
				 throw ex;
			}
			return pdg;
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void Socket::nbsend(const char*& pBuffer,int& _Size,const IA* pIARemote)
	 {
			assert(mbIsInitialised && is_valid());

			DescriptorGroup grp;
			grp.add(DescriptorGroup::Writeable,*this);

			while (_Size>0)
			{
				 grp.select(mTimeout);	  //Select updates timeout
				 si64 _BaseTime = Clock::system_time();
				 int _Sent = send(pBuffer,_Size,pIARemote);
				 if (_Sent==0) throw SocketExRemoteClosure();
				 pBuffer+=_Sent; _Size-=_Sent;
				 mTimeout -= (int) Clock::elapsed_time(_BaseTime);
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////
	 void Socket::nbreceive(char*& pBuffer,int& _Size,IA* pIARemote)
	 {
			assert(mbIsInitialised && is_valid());
	
			DescriptorGroup grp;
			grp.add(DescriptorGroup::Readable,*this);

			while (_Size>0)
			{
				 grp.select(mTimeout);	  //Select updates timeout
				 si64 _BaseTime = Clock::system_time();
				 int _Received = receive(pBuffer,_Size,pIARemote);
				 if (_Received==0) throw SocketExRemoteClosure();
				 pBuffer+=_Received; _Size-=_Received;
				 mTimeout -= (int) Clock::elapsed_time(_BaseTime);
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Socket::snbsend(const void* pBuffer,int _Size,const IA* pIARemote)
	 {
			nbsend((const char*&)pBuffer,_Size,pIARemote);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Socket::snbreceive(void* pBuffer,int _Size,IA* pIARemote)
	 {
			nbreceive((char*&)pBuffer,_Size,pIARemote);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Socket::snbsend(const Packet* pdg,const IA* pIARemote)
	 {
			int _Size = pdg->mSize;
			nbsend((const char*&)pdg,_Size,pIARemote);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Socket::snbreceive(ui32 _MaxSize,IA* pIARemote)
	 {
			ui32 _Size;
			char* p = (char*)&_Size;
			int _Count = sizeof(_Size);
			nbreceive(p,_Count,pIARemote);
			if (_Size<sizeof(Packet) || _Size>_MaxSize) throw SocketEx("Illegal packet size received");
			Packet* pdg = Packet::create(_Size);
			try {
				 p = (char*)&(pdg->mDataSize);
				 _Count = _Size-sizeof(_Size);
				 nbreceive(p,_Count,pIARemote);
				 if (!pdg->validate()) throw SocketEx("Package validation failed");
			} catch (const SocketEx& ex) {
				 Packet::destroy(pdg);
				 throw ex;
			}
			return pdg;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 IA Socket::local_ia()
	 {
			IA _Local;
			socklen_t _Len = sizeof(sockaddr_in);
			getsockname(get(),(sockaddr*)&_Local,&_Len);
			return _Local;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 IA Socket::remote_ia()
	 {
			IA _Remote;
			socklen_t _Len = sizeof(sockaddr_in);
			getpeername(get(),(sockaddr*)&_Remote,&_Len);
			return _Remote;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const ui8 ui) {
			os.snbsend(&ui,sizeof(ui));
			return os;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is,ui8& ui) {
			is.snbreceive(&ui,sizeof(ui));
			return is;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const ui16 ui) {
			ui16 _Tmp = htons(ui);
			os.snbsend(&_Tmp,sizeof(_Tmp));
			return os;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is,ui16& ui) {
			ui16 _Tmp;
			is.snbreceive(&_Tmp,sizeof(_Tmp));
			ui = ntohs(_Tmp);
			return is;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const ui32 ui) {
			ui32 _Tmp = htonl(ui);
			os.snbsend(&_Tmp,sizeof(_Tmp));
			return os;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is,ui32& ui) {
			ui32 _Tmp;
			is.snbreceive(&_Tmp,sizeof(_Tmp));
			ui = ntohl(_Tmp);
			return is;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const si8 si) {
			os.snbsend(&si,sizeof(si));
			return os;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is,si8& si) {
			is.snbreceive(&si,sizeof(si));
			return is;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const si16 si) {
			si16 _Tmp = htons(si);
			os.snbsend(&_Tmp,sizeof(_Tmp));
			return os;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is,si16& si) {
			si16 _Tmp;
			is.snbreceive(&_Tmp,sizeof(_Tmp));
			si = ntohs(_Tmp);
			return is;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const si32 si) {
			si32 _Tmp = htonl(si);
			os.snbsend(&_Tmp,sizeof(_Tmp));
			return os;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is,si32& si) {
			si32 _Tmp;
			is.snbreceive(&_Tmp,sizeof(_Tmp));
			si = ntohl(_Tmp);
			return is;
	 }

//////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os,const string& s) {
			ui32 _Size = htonl(s.size());
			os.snbsend(&_Size,sizeof(_Size));
			os.snbsend(s.c_str(),s.size());
			return os;
	 }

//////////////////////////////////////////////////////////////////////////////////
// Note; Uses s.size() as max acceptible size to receive
	 Socket& operator>>(Socket& is,string& s) {
			ui32 _Size;
			is.snbreceive(&_Size,sizeof(_Size));
			_Size = ntohl(_Size);
			if (_Size > s.size()) throw SocketEx("string::>> string too big");
			char _Buf[_Size+1];
			is.snbreceive(_Buf,_Size);
			_Buf[_Size]=0;
			s = _Buf;
			return is;
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////
