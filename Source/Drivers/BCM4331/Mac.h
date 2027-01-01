////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _MAC_H_
#define _MAC_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of the chip that keeps the times of 802.11, which the program of the firmware runs: how it is set up, and the ring of buffers that it writes the
        received frames into.

    The card reads a ring of descriptors, each with the address of a buffer. It fills one after the other: 38 bytes of words about the frame, then the rate and
        the length ("PLCP"), then the frame with its checksum.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Chip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A received frame, without its checksum.
typedef struct _tag_Mac_Frame {
	byte *pFrame;
	uint uBytes;
	int iSignal;				//In dBm.
} MACFRAME;

namespace Mac {
	//After the firmware runs and the radio is on. The MAC stays stopped.
	bool Start(Chip *pChip, const byte *pAddress);
	//The MAC has to be stopped while the channel is changed.
	void Run(bool bRun);
	//The next received frame, false if there is none. It is there until Release().
	bool Receive(MACFRAME *pOut);
	void Release(void);
	//Before the chip is switched off.
	void Stop(void);

	//Whether one more frame can be sent.
	bool HasRoom(void);
	//A frame of 802.11 without its checksum, at a rate in units of 500 kBit/s. False if there is no room, or if it is too large.
	bool Send(const byte *pFrame, uint uBytes, uint uRate, uint uChannel);
	//Frees the buffers of the frames that the card has taken.
	void Reap(void);
	//Lets the card interrupt when a frame has arrived or was sent.
	void AllowInterrupts(void);
	//Tells the card that the reasons of its interrupt are known.
	void TakeInterrupt(void);
	//The access point that frames are received from, NULL for none. With bScan, the beacons of all are wanted.
	void SetAccessPoint(const byte *pAddress, bool bScan);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
