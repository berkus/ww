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
#include "libcore/crypt.hpp"
#include "libcore/socket.hpp"
//////////////////////////////////////////////////////////////////////////////////
using namespace std;
//////////////////////////////////////////////////////////////////////////////////
namespace core {

	 //////////////////////////////////////////////////////////////////////////////////
	 Digest::Digest(ui8* pData, ui32 _Length) {
			set(pData,_Length);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Digest::Digest(const string& _Digest)
	 {
			set(_Digest);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Digest::set(ui8* pData, ui32 _Length) {
			SHA1(pData,_Length,mBytes);
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 void Digest::set(const string& _Digest)
	 {
			if (_Digest.size() != (SHA_DIGEST_LENGTH*2)
					|| _Digest.find_first_not_of("0123456789abcdef") != string::npos)
				 throw rte("Illegal digest string");
			unsigned us;
			for (int i=0; i<SHA_DIGEST_LENGTH; i++) {				 
				 istringstream(_Digest.substr(i*2,2)) >> hex >> us;
				 mBytes[i] = (ui8)us;
			}
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 string Digest::str() const
	 {			
			const char HexAlphabet[]="0123456789abcdef";
			string _HexDigest(STRING_LENGTH,' ');
			for (int i=0; i<SHA_DIGEST_LENGTH; i++) {
				 _HexDigest[i*2] = HexAlphabet[(mBytes[i]&0xf0)>>4];
				 _HexDigest[i*2+1] = HexAlphabet[mBytes[i]&0x0f];
			}
			return _HexDigest;
			/*
			ostringstream _HexDigest;
			_HexDigest << hex << setfill('0') << internal;
			for (int i=0; i<SHA_DIGEST_LENGTH; i++)
				 _HexDigest << setw(2) << (unsigned)mBytes[i];
			return _HexDigest.str();
			*/
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Digest::operator ==(const Digest& d) const
	 {
			for (int i=0; i<SHA_DIGEST_LENGTH; i++)
				 if (mBytes[i] != d.mBytes[i]) return false;
			return true;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 bool Digest::operator !=(const Digest& d) const { return !(*this == d); }
	 bool Digest::operator <(const Digest& d) const { return str() < d.str(); }

	 //////////////////////////////////////////////////////////////////////////////////
	 ostream& operator<<(ostream& os, const Digest& d) {
			return (os << d.str());
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 istream& operator>>(istream& is, Digest& d)
	 {
			string s;
			is >> s;
			d.set(s);
			return is;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator<<(Socket& os, const Digest& d) {
			os.snbsend(d.mBytes,SHA_DIGEST_LENGTH);
			return os;
	 }

	 //////////////////////////////////////////////////////////////////////////////////
	 Socket& operator>>(Socket& is, Digest& d) {
			is.snbreceive(d.mBytes,SHA_DIGEST_LENGTH);
			return is;
	 }


	 /////////////////////////////////////////////////////////////////////////////////
	 Decryptor::Decryptor( int _KeySize )
	 {
			//Seed the random number generator
			struct timeb st;
			ftime( &st );
			srand( st.time ^ st.millitm );

			//Generate the key pair
			mKeyPair = RSA_generate_key( _KeySize, RSA_F4, NULL, NULL );

			//Get the public key
			mPublicKeySize = i2d_RSAPublicKey( mKeyPair, 0);	//Null second parameter - just returns required buffer size
			mPublicKey = new uchar[ mPublicKeySize ];
			uchar* p = mPublicKey;
			i2d_RSAPublicKey( mKeyPair, &p );

			//Useful constants
			mEncryptedBlockSize = RSA_size( mKeyPair ); //Always multiple of keySize/8, regardless of input data size
			mClearBlockSize = mEncryptedBlockSize - 11;	//See man 3 RSA_public_encrypt for details
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 Decryptor::~Decryptor()
	 {
			RSA_free( mKeyPair );
			delete [] mPublicKey;
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Decryptor::encrypted_size(int _ClearSize)
	 {
			return ((_ClearSize+mClearBlockSize-1)/mClearBlockSize)*mEncryptedBlockSize;
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Decryptor::max_clear_size(int _EncryptedSize)
	 {
			if (_EncryptedSize%mEncryptedBlockSize) return -1;
			return ((_EncryptedSize/mEncryptedBlockSize)*mClearBlockSize);
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 const uchar* Decryptor::public_key() { return mPublicKey; }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Decryptor::public_key_size() { return mPublicKeySize; }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Decryptor::decrypt(const void* pEncryptedData,int _EncryptedSize,void* pBuf )
	 {
			//Encrypted data must be an exact multiple of the block size
			if (_EncryptedSize%mEncryptedBlockSize) return -1;

			int _ClearSize=0;
			uchar* p = (uchar*) pBuf;
			const uchar* ped = reinterpret_cast<const ui8*>(pEncryptedData);
			for ( ;_EncryptedSize>0; _EncryptedSize -= mEncryptedBlockSize)
			{
				 int res = RSA_private_decrypt(mEncryptedBlockSize,ped,p, mKeyPair, RSA_PKCS1_PADDING );
				 if (res<=0) return res;
				 ped += mEncryptedBlockSize;
				 p += res;
				 _ClearSize += res;
			}
			return _ClearSize;
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 Encryptor::Encryptor( const uchar* pPublicKey, int _PublicKeySize )
	 {
			//Resurect the public key RSA structure
			//const uchar* p = (uchar*) pPublicKey;
			const uchar* p = pPublicKey;
			mPublicKey = d2i_RSAPublicKey( NULL, &p, _PublicKeySize );

			//Useful constants
			mEncryptedBlockSize = RSA_size( mPublicKey );	//Always multiple of keySize/8, regardless of input data size
			mClearBlockSize = mEncryptedBlockSize - 11;	//See man 3 RSA_public_encrypt for details
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 Encryptor::~Encryptor()
	 {
			RSA_free( mPublicKey );
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Encryptor::encrypted_size(int _ClearSize)
	 {
			return ((_ClearSize+mClearBlockSize-1)/mClearBlockSize)*mEncryptedBlockSize;
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Encryptor::max_clear_size(int _EncryptedSize)
	 {
			if (_EncryptedSize%mEncryptedBlockSize) return -1;
			return ((_EncryptedSize/mEncryptedBlockSize)*mClearBlockSize);
	 }

	 /////////////////////////////////////////////////////////////////////////////////
	 int Encryptor::encrypt(const void* pClearData,int _ClearSize,void* pBuf)
	 {
			return RSA_public_encrypt(_ClearSize,(uchar*) pClearData,(uchar*) pBuf,
																mPublicKey,RSA_PKCS1_PADDING);
	 }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

