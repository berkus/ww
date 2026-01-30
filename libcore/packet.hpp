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
#ifndef PACKET_H
#define PACKET_H
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
#include "libcore/core.hpp"
#include "libcore/crypt.hpp"
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
namespace core {
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
class Packet
{
	friend class Socket;
	ui32 mSize; // = sizeof(Packet) + mStringSize + dataSize
	ui32 mDataSize; // = size of data
 private:
	//Make constructor/Destructor private so they won't get used...
	Packet() {}
	~Packet() {}
 public:
	static Packet* create(ui32 _Size);
	static Packet* create(const dqstring* pStr=0,ui32 _DataSize=0,const void* pData=0);
	static Packet* create(const Packet* pdg);
	static void destroy(Packet* pdg);
	ui32 size() const; //Total size of datagram
	bool validate(ui32 _Size) const;
	bool validate() const;
	void get_strings(dqstring& _Strings) const;
	std::string get_string(ui32 _Index) const; //Returns "" if index out of range
	void* get_data() const;
	ui32 get_data_size() const;
	Packet* encrypt(Encryptor& _Encryptor) const;
	Packet* decrypt(Decryptor& _Decryptor) const;
};
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
} //namespace core
//////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////
#endif	//PACKET_H
