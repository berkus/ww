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
#ifndef SOCKET_H
#define SOCKET_H

#include "libcore/core.hpp"
#include "libcore/ia.hpp"
#include "libcore/packet.hpp"
#include "libcore/descriptor.hpp"

namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 class SocketEx : public DescriptorEx { public: SocketEx(const std::string& msg) : DescriptorEx(msg) {} };
	 class SocketExRemoteClosure : public SocketEx { public: SocketExRemoteClosure() : SocketEx("Remote socket was closed") {} };

	 //////////////////////////////////////////////////////////////////////////////////
	 class Socket : public Descriptor
	 {
				 si32 mTimeout; //Millisecond timeout used by non-blocking sockets
			public:
				 static bool initialise();	//Must be called before using sockets interface
				 static void release();	//Must be called before terminating
			public:
				 enum Type { UDP, TCP, INVALID };
				 Socket(Type type = INVALID);
				 Socket(const Socket& s);
				 Socket(const Descriptor& d);
				 Socket& bind(const IA& _local);
				 Socket& connect(const IA& _Remote);
				 Socket& listen(int _backlog);		//pending connections that can be queued
				 Socket& enable_broadcast();
				 Socket& set_nonblocking();
				 Socket& set_reusable(); //sets socket option SO_REUSEADDR
				 ui32 timeout() { return mTimeout; }
				 Socket& timeout(si32 _Timeout) { mTimeout = _Timeout; return *this; }
				 Socket accept();
				 //Basic send and receive functions for STREAM or DGRAM sockets
				 // -ve error (defined below)
				 // 0 = empty datagram (SOCK_DGRAM) or remote socket closure (SOCK_STREAM)
				 // +ve = number of bytes sent/received
				 int send(const void* pBuffer,int _Count,const IA* pIARemote=0);
				 int receive(void* pBuffer,int _Count,IA* pIARemote=0);
				 //BSend/BReceive functions for blocking sockets.
				 //Used with blocking STREAM sockets to keep retrying until all data is transmitted
				 //Updates pBuffer and size, so can be resumed after signal
				 //Can throw SocketExInterrupted and SocketExRemoteClosure
				 void bsend(const char*& pBuffer,int& _Size,const IA* pIARemote=0);
				 void breceive(char*& pBuffer,int& _Size,IA* pIARemote=0);
				 //Simple wrappers if we don't need pBuffer or size updates
				 void sbsend(const void* pBuffer,int _Size,const IA* pIARemote=0);
				 void sbreceive(void* pBuffer,int _Size,IA* pIARemote=0);
				 //Simple packet send/receive
				 void sbsend(const Packet* pdg,const IA* pIARemote=0);
				 Packet* sbreceive(ui32 _MaxSize=999999,IA* pIARemote=0); //Returns a validated Packet
				 //NBSend/NBReceive functions for non-blocking sockets.
				 //Updates pBuffer and size, so can be resumed after signal. Updates Timeout
				 //Can throw SocketExInterrupted, SocketExRemoteClosure and SocketExTimeout
				 void nbsend(const char*& pBuffer,int& _Size,const IA* pIARemote=0);
				 void nbreceive(char*& pBuffer,int& _Size,IA* pIARemote=0);
				 //Simple wrappers if we don't need pBuffer or size updates
				 void snbsend(const void* pBuffer,int _Size,const IA* pIARemote=0);
				 void snbreceive(void* pBuffer,int _Size,IA* pIARemote=0);
				 //Simple non-blocking packet send/receive
				 void snbsend(const Packet* pdg,const IA* pIARemote=0);
				 Packet* snbreceive(ui32 _MaxSize=999999,IA* pIARemote=0); //Returns a validated packet
				 IA local_ia();
				 IA remote_ia();
				 friend class SocketGroup;
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 //iostream-like manipulators for sockets
	 struct bind {
				 const IA& mLocal;
				 bind(const IA& local) : mLocal(local) {}
				 void operator()(Socket& skt) const { skt.bind(mLocal); }
				 friend Socket& operator<<(Socket& skt,const bind& binder) { binder(skt); return skt; }
				 friend Socket& operator>>(Socket& skt,const bind& binder) { binder(skt); return skt; }
	 };
	 struct connect {
				 const IA& mRemote;
				 connect(const IA& remote) : mRemote(remote) {}
				 void operator()(Socket& skt) const { skt.connect(mRemote); }
				 friend Socket& operator<<(Socket& skt,const connect& connector) { connector(skt); return skt; }
				 friend Socket& operator>>(Socket& skt,const connect& connector) { connector(skt); return skt; }
	 };
	 struct listen {
				 const int mBacklog;
				 listen(const int backlog) : mBacklog(backlog) {}
				 void operator()(Socket& skt) const { skt.listen(mBacklog); }
				 friend Socket& operator<<(Socket& skt,const listen& listener) { listener(skt); return skt; }
				 friend Socket& operator>>(Socket& skt,const listen& listener) { listener(skt); return skt; }
	 };
	 struct enable_broadcast {
				 friend Socket& operator<<(Socket& skt,const enable_broadcast& eb) { skt.enable_broadcast(); return skt; }
				 friend Socket& operator>>(Socket& skt,const enable_broadcast& eb) { skt.enable_broadcast(); return skt; }
	 };
	 struct set_nonblocking {
				 friend Socket& operator<<(Socket& skt,const set_nonblocking& snb) { skt.set_nonblocking(); return skt; }
				 friend Socket& operator>>(Socket& skt,const set_nonblocking& snb) { skt.set_nonblocking(); return skt; }
	 };
	 struct timeout {
				 const si32 mTimeout;
				 timeout(const si32 timeout) : mTimeout(timeout) {}
				 void operator()(Socket& skt) const { skt.timeout(mTimeout); }
				 friend Socket& operator<<(Socket& skt,const timeout& to) { to(skt); return skt; }
				 friend Socket& operator>>(Socket& skt,const timeout& to) { to(skt); return skt; }
	 };

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& oskt,const ui8 ui);
	 Socket& operator>>(Socket& iskt,ui8& ui);
	 Socket& operator<<(Socket& oskt,const ui16 ui);
	 Socket& operator>>(Socket& iskt,ui16& ui);
	 Socket& operator<<(Socket& oskt,const ui32 ui);
	 Socket& operator>>(Socket& iskt,ui32& ui);

	 Socket& operator<<(Socket& oskt,const si8 si);
	 Socket& operator>>(Socket& iskt,si8& si);
	 Socket& operator<<(Socket& oskt,const si16 si);
	 Socket& operator>>(Socket& iskt,si16& si);
	 Socket& operator<<(Socket& oskt,const si32 si);
	 Socket& operator>>(Socket& iskt,si32& si);

	 Socket& operator<<(Socket& oskt,const std::string& s);
	 Socket& operator>>(Socket& iskt,std::string& s); // Note; Uses s.size() as max acceptible size to receive

} //namespace core

#endif	//SOCKET_H
