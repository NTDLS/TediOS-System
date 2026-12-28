////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFICRYPTO_H_
#define _WIFICRYPTO_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The cryptography of WPA2 with a password: the key of a network from its password, the keys of a connection, and the frames that are encrypted with AES
        (CCMP). The names in IEEE 802.11 are PSK, PTK, MIC, and AES key wrap.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define AES_BLOCK			16
#define SHA1_BYTES			20
#define WIFI_KEY_BYTES		32		//What a password becomes, together with the name of the network.
#define CCMP_HEADER			8		//Between the header and the data of an encrypted frame.
#define CCMP_MIC			8		//After the data.

//AES with a key of 128 bits, ready to be used.
typedef struct _tag_Aes_Key {
	uint uRounds[44];
} AESKEY;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace WifiCrypto {
	//Once, before everything else.
	void Initialize(void);

	void HmacSha1(const byte *pKey, uint uKeyBytes, const void *pData, uint uBytes, byte *pOut);

	//The key of a network, WIFI_KEY_BYTES. The password has 8 to 63 characters. This is slow on purpose: some milliseconds.
	void KeyFromPassword(const char *sPassword, const byte *pName, uint uNameBytes, byte *pOut);

	//As many bytes as are wanted from a key, a text and data ("PRF").
	void Derive(const byte *pKey, uint uKeyBytes, const char *sText, const byte *pData, uint uBytes, byte *pOut, uint uOutBytes);

	void SetKey(AESKEY *pKey, const byte *pBytes);
	void Encrypt(const AESKEY *pKey, const byte *pIn, byte *pOut);
	void Decrypt(const AESKEY *pKey, const byte *pIn, byte *pOut);

	//Unpacks keys that the access point has sent. pOut gets 8 bytes less than there are in pIn. False if they were not made with this key.
	bool Unwrap(const byte *pKey, const byte *pIn, uint uBytes, byte *pOut);

	//Both work on a frame in place: uHeader bytes of its header, CCMP_HEADER, uData bytes, and CCMP_MIC. The CCMP header must be filled in.
	void Seal(const AESKEY *pKey, byte *pFrame, uint uHeader, uint uData);
	bool Open(const AESKEY *pKey, byte *pFrame, uint uHeader, uint uData);	//False if someone has changed it, or the key is another one.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
