////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPNAMES_H_
#define _RDPSERV_RDPNAMES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The names and times of files of Windows, as TightOS has them.

    Names are UTF-16 there, and UTF-8 here. A name with characters that a file can not have, or a longer one than TightOS can have, gets another one: "R_sum_~3F2A.txt".
        The table remembers which one it is, so that the file can still be used.
    Times are those of the time zone of the client, which it tells at the start.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "RdpPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ZONE_DATE_WORDS		8

typedef struct _tag_Rdp_Time_Zone {
	int iBias;					//Minutes that UTC is later.
	int iStandardBias;			//Added to it, in the time of the year that starts with the date.
	int iDaylightBias;
	ushort Standard[ZONE_DATE_WORDS];	//Year, month, day of the week, which one of the month (5 is the last), hour, minute, second, millisecond.
	ushort Daylight[ZONE_DATE_WORDS];
} RDPTIMEZONE;

namespace RdpTimes {
	void FromWindows(ui64 uTime, SYSFILETIME *pOut);
	ui64 ToWindows(const SYSFILETIME *pTime);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RdpNames {
public:
	RdpNames(void);
	~RdpNames(void);

	//The name of a file in a directory of TightOS, which has no "\" at the end but for the root. sOut has FILE_MAX_NAME characters. False if it is none.
	//A code point as the one or two units of UTF-16, and returns how many.
	static uint Units(uint uCode, ushort *pOut);

	bool FromWindows(const char *sDirectory, const byte *pUnits, uint uUnits, char *sOut);

	//A path of TightOS that starts with "\". Without a null.
	void ToWindows(const char *sPath, RdpWriter *pOut) const;

private:
	RdpNames(const RdpNames &);
	RdpNames &operator=(const RdpNames &);

	typedef struct _tag_Other_Name {
		char *sPath;			//Complete, with the name that TightOS uses.
		byte *pUnits;			//The name of Windows.
		uint uUnits;
	} OTHERNAME;

	const OTHERNAME *Find(const char *sPath, uint uLength) const;
	bool Remember(const char *sPath, const byte *pUnits, uint uUnits);

	OTHERNAME *pOthers;
	uint uOthers;
	uint uRoom;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
