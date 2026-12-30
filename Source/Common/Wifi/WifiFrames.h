////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFIFRAMES_H_
#define _WIFIFRAMES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The numbers in the frames of IEEE 802.11. Only for WifiStation. All numbers of more than one byte are little endian there, except in the messages with
        the keys (EAPOL), which are big endian.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FRAME_KIND				0x0C	//In the first byte.
#define KIND_MANAGEMENT			0x00
#define KIND_CONTROL			0x04
#define KIND_DATA				0x08

#define FRAME_ASSOCIATION		0x00
#define FRAME_ASSOCIATED		0x10
#define FRAME_PROBE				0x40
#define FRAME_PROBE_ANSWER		0x50
#define FRAME_BEACON			0x80
#define FRAME_LEAVE				0xA0	//The end of the association.
#define FRAME_AUTHENTICATION	0xB0
#define FRAME_GOODBYE			0xC0	//The end of the authentication, and with it of everything.
#define FRAME_BLOCK_REQUEST		0x84	//Asks which frames of a group have arrived, and says which are not sent again.
#define FRAME_ACTION			0xD0
#define FRAME_DATA				0x08
#define FRAME_NULL				0x48	//Without data: only says that the station is there, and if it sleeps.
#define DATA_EMPTY				0x40
#define DATA_QOS				0x80

#define FRAME_TO_ACCESS			0x01	//In the second byte.
#define FRAME_FROM_ACCESS		0x02
#define FRAME_MORE_PARTS		0x04
#define FRAME_AGAIN				0x08
#define FRAME_SLEEP				0x10
#define FRAME_ENCRYPTED			0x40
#define FRAME_ORDER				0x80	//With DATA_QOS: there are 4 more bytes in the header.

#define FRAME_HEADER			24
#define LLC_BYTES				8		//In front of the data: says of which protocol it is.

#define ELEMENT_NAME			0
#define ELEMENT_RATES			1
#define ELEMENT_CHANNEL			3
#define ELEMENT_OLD_DEVICES		42		//ERP.
#define ELEMENT_HT_ABILITIES	45		//802.11n: what a station can do.
#define ELEMENT_SECURITY		48		//RSN: WPA2 and later.
#define ELEMENT_MORE_RATES		50
#define ELEMENT_HT				61		//802.11n. It starts with the channel.
#define ELEMENT_VENDOR			221		//Also for WPA, and for the key of the group.

#define HT_SHORT_GI				0x0020	//In the first two bytes of ELEMENT_HT_ABILITIES.
#define HT_NO_POWER_SAVING		0x000C	//All antennas stay on.
#define HT_ABILITIES_BYTES		26

#define QOS_BUNDLE				0x80	//In the first byte of the two for the kind of traffic: several frames in one (A-MSDU).
#define QOS_BYTES				2

#define ACTION_BLOCKS			3		//The category of an action frame.
#define BLOCKS_ADD				0
#define BLOCKS_ADD_ANSWER		1
#define BLOCKS_END				2
#define BLOCKS_AT_ONCE			0x0002	//In the parameters: the answer comes right after the group.

#define ABILITY_NETWORK			0x0001	//It is an access point.
#define ABILITY_PRIVATE			0x0010	//It wants encryption.
#define ABILITY_SHORT_PREAMBLE	0x0020
#define ABILITY_SHORT_SLOT		0x0400

#define PROTECT_OLD_DEVICES		0x02

#define WIFI_SECURITY_BYTES		22
extern const byte gWifiSecurity[WIFI_SECURITY_BYTES];	//The RSN element of this system.

//The messages with the keys: a header of 4 bytes, and these places after it.
#define ETHERTYPE_KEYS			0x888E
#define KEYS_VERSION			2
#define KEYS_TYPE				3
#define KEYS_KIND_WPA2			2
#define KEYS_KIND				0
#define KEYS_INFO				1
#define KEYS_LENGTH				3
#define KEYS_REPLAY				5
#define KEYS_NONCE				13
#define KEYS_SEQUENCE			61		//Of the key for the group: the number of its last packet.
#define KEYS_MIC				77
#define KEYS_DATA_BYTES			93
#define KEYS_DATA				95

#define INFO_METHOD				0x0007	//How the MIC is made, and the keys are packed.
#define METHOD_SHA1_AES			2
#define INFO_PAIR				0x0008	//Else it is only about the key for the group.
#define INFO_INSTALL			0x0040
#define INFO_ANSWER				0x0080
#define INFO_MIC				0x0100
#define INFO_SECURE				0x0200
#define INFO_ERROR				0x0400
#define INFO_REQUEST			0x0800
#define INFO_PACKED				0x1000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
