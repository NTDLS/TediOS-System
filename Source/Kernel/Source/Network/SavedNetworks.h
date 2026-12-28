////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SAVEDNETWORKS_H_
#define _SAVEDNETWORKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Wi-Fi networks that the system has joined, for System\Wifi.yaml:

        - name: "Home"
          key: 0c1f...           The 64 digits that are made of the password and the name, or "none" for a network without a password.

    The one that was used last is the first. In a name, \" and \\ are these characters, and \x and two digits is any other byte.
    Nothing here is of the kernel, so that it can be tested without it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIFI_SAVED_NETWORKS		16
#define WIFI_SAVED_TEXT			8192	//Enough for all of them, whatever their names are.

typedef struct _tag_Saved_Network {
	byte uName[WIFI_MAX_NAME];
	uint uNameBytes;
	bool bKey;
	byte uKey[32];
} SAVEDNETWORK;

class SavedNetworks {
public:
	void Clear(void);
	uint Count(void) const { return this->uCount; }
	const SAVEDNETWORK *Get(uint uIndex) const { return &this->Networks[uIndex]; }
	const SAVEDNETWORK *Find(const byte *pName, uint uNameBytes) const;

	//As the first one. If there are too many, the last is forgotten. False if nothing has changed.
	bool Add(const SAVEDNETWORK *pNetwork);
	bool Remove(const byte *pName, uint uNameBytes);

	void Read(const char *sText);	//What it does not understand is left out.
	static bool ReadKey(const char *sDigits, byte *pOut);	//64 digits. False if there is something else among them.
	uint Write(char *sOut, uint uBytes) const;	//Returns the length. sOut should have WIFI_SAVED_TEXT bytes.

private:
	SAVEDNETWORK Networks[WIFI_SAVED_NETWORKS];
	uint uCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
