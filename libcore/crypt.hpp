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
#ifndef CCRYPT_H
#define CCRYPT_H
#include <openssl/rsa.h>
#include <openssl/sha.h>
#include "libcore/core.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {


	 //////////////////////////////////////////////////////////////////////////////////
	 struct Digest
	 {
				 static const ui32 BYTE_LENGTH = SHA_DIGEST_LENGTH;
				 static const ui32 STRING_LENGTH = SHA_DIGEST_LENGTH*2;
				 ui8 mBytes[SHA_DIGEST_LENGTH];
				 Digest() {}
				 Digest(ui8* pData, ui32 _Length);
				 Digest(const std::string& _Digest);
				 void set(ui8* pData, ui32 _Length);
				 void set(const std::string& _Digest);
				 std::string str() const;
				 bool operator ==(const Digest& d) const;
				 bool operator !=(const Digest& d) const;
				 bool operator <(const Digest& d) const;	
				 friend std::ostream& operator<<(std::ostream& os, const Digest& d);
				 friend std::istream& operator>>(std::istream& is, Digest& d);
				 friend class Socket& operator<<(Socket& os, const Digest& d);
				 friend class Socket& operator>>(Socket& is, Digest& d);
	 };

	 /////////////////////////////////////////////////////////////////////////////////
	 class Digestor
	 {
				 SHA_CTX mContext;
			public:
				 Digestor() { SHA1_Init(&mContext); }
				 void feed(const void* pData, ui32 _Length) { SHA1_Update(&mContext,pData,_Length); }
				 Digest extract() { Digest d; SHA1_Final(d.mBytes,&mContext); return d; }				 
	 };

	 /////////////////////////////////////////////////////////////////////////////////
	 class Decryptor
	 {
				 RSA* mKeyPair;
				 uchar* mPublicKey;
				 int mPublicKeySize;
				 int mEncryptedBlockSize;
				 int mClearBlockSize;
			public:
				 Decryptor( int _KeySize=1024 );
				 ~Decryptor();
				 int encrypted_size(int _ClearSize);
				 int max_clear_size(int _EncryptedSize);	//Returns -1 if illegal encrypted size
				 const uchar* public_key();	//Returns const pointer to public key
				 int public_key_size();
				 //Returns -1 on error
				 int decrypt(const void* pEncryptedData,int _EncryptedSize,void* pBuf);
	 };

	 /////////////////////////////////////////////////////////////////////////////////
	 class Encryptor
	 {
				 RSA* mPublicKey;
				 int mEncryptedBlockSize;
				 int mClearBlockSize;
			public:
				 Encryptor( const uchar* pPublicKey, int _PublicKeySize );
				 ~Encryptor();
				 int encrypted_size(int _ClearSize);
				 int max_clear_size(int _EncryptedSize);	//Returns -1 if illegal encrypted size
				 //If pBuf=0, returns required buffer size, otherwise returns encrypted data size
				 int encrypt(const void* pClearData,int _ClearSize,void* pBuf);
	 };


} //namespace core
//////////////////////////////////////////////////////////////////////////////////

#endif	//CCRYPT_H
