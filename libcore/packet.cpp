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
#include "libcore/packet.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 using namespace std;

	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Packet::create(ui32 _Size)
	 {
			Packet* pdg = static_cast<Packet*>(malloc(_Size));
			if (pdg) pdg->mSize = _Size;
			return pdg;
	 }
	 
	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Packet::create(const dqstring* pStr,ui32 _DataSize,const void* pData)
	 {
			//Get the size of the string data
			ui32 _StringsSize=0;
			if (pStr)
				 for (dqstring::const_iterator cit=pStr->begin();cit!=pStr->end();cit++)
						_StringsSize += cit->size() + 1;

			//Now we can sum the total size
			ui32 _Size = sizeof(Packet) + _DataSize + _StringsSize;

			//Allocate and fill-in the datagram
			Packet* pdg = static_cast<Packet*>(malloc(_Size));
			if (pdg)
			{
				 pdg->mSize = _Size;
				 pdg->mDataSize = _DataSize;
				 //Put data before strings so we know it will be nicely aligned
				 char* p = ((char*)pdg)+sizeof(Packet);
				 if (pData) memcpy(p,pData,_DataSize);
				 p += _DataSize;
				 if (pStr)
						for (dqstring::const_iterator cit=pStr->begin();cit!=pStr->end();cit++)
						{
							 strcpy(p,cit->c_str());
							 p += cit->size()+1;
						}
			}

			return pdg;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Packet::create(const Packet* pdg)
	 {
			Packet* pdgc=0;
			pdgc = static_cast<Packet*>(malloc(pdg->size()));
			if (pdgc) memcpy(pdgc,pdg,pdg->size());
			return pdgc;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Packet::destroy(Packet* pdg)
	 {
			free(pdg);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 ui32 Packet::size() const
	 {
			return mSize;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Packet::validate(ui32 _Size) const
	 {
			//Make sure we've at least got a full header before we access the data...
			if (_Size<sizeof(Packet)) return false;
			//Make sure the sizes match
			if (_Size!=mSize) return false;
			return validate();
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Packet::validate() const
	 {
			//Make sure mSize makes sense
			if (mSize<sizeof(Packet)) return false;
			//Make sure the data size makes sense
			if (mDataSize>(mSize-sizeof(Packet))) return false;
			//If there are strings, make sure the last byte is zero
			if ((mSize-sizeof(Packet)-mDataSize)>0 && *(((char*)this)+mSize-1)!=0)
				 return false;
			//If we got here, the transaction is probably OK
			return true;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Packet::get_strings(dqstring& _Strings) const
	 {
			char* pCmd = ((char*)this)+sizeof(Packet)+mDataSize;
			char* pEnd = ((char*)this)+mSize;

			while (pCmd<pEnd)
			{
				 _Strings.push_back(pCmd);
				 while (*pCmd++);
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 string Packet::get_string(ui32 _Index) const
	 {
			char* pCmd = ((char*)this)+sizeof(Packet)+mDataSize;
			char* pEnd = ((char*)this)+mSize;

			while (pCmd<pEnd && _Index--)
				 while (*pCmd++);

			return string(pCmd<pEnd ? pCmd : "");
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void* Packet::get_data() const
	 {
			return (((char*)this)+sizeof(Packet));
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 ui32 Packet::get_data_size() const
	 {
			return mDataSize;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Packet::encrypt(Encryptor& _Encryptor) const
	 {
			int _ESize = _Encryptor.encrypted_size(mSize);
			Packet* pdg=create(0,_ESize,0);
			if (pdg) _Encryptor.encrypt(this,mSize,pdg->get_data());
			return pdg;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Packet* Packet::decrypt(Decryptor& _Decryptor) const
	 {
			int _MaxSize = _Decryptor.max_clear_size(get_data_size());
			if (_MaxSize>0)
			{
				 Packet* pdg = static_cast<Packet*>(malloc(_MaxSize));
				 if (pdg)
				 {
						int _ActualSize = _Decryptor.decrypt(get_data(),get_data_size(),pdg);
						if (_ActualSize>0)
						{
							 //Free up any unused space (the maxSize allocated might be bigger than we needed)
							 realloc(pdg,pdg->mSize);
							 return pdg;
						}
						Packet::destroy(pdg);
				 }
			}
			return 0;
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

