////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_KERNELTOOLS_CPP_
#define _MCPSERV_KERNELTOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools for the kernel: its log, crashes, memory, symbols and hardware.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "Symbols.h"
#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_LOG_LINES	150
#define LOG_BYTES			(300u * 1024)	//A little more than the kernel keeps.
#define DEFAULT_BYTES		256
#define MAX_TOOL_BYTES		8192
#define MAX_PCI				256
#define MAX_REGISTERS		64

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"kernel", "device", or the id of a process.
static bool SpaceOf(ToolCall *pCall, uint *pSpace)
{
	const char *sSpace = pCall->Text("space", "kernel");
	ui64 uProcess;
	if(strcmpi(sSpace, "kernel") == 0)
	{
		*pSpace = MEMORYSPACE_KERNEL;
		return true;
	}
	if(strcmpi(sSpace, "device") == 0)
	{
		*pSpace = MEMORYSPACE_DEVICE;
		return true;
	}
	if(!ParseNumber(sSpace, &uProcess) || !uProcess || uProcess >= MEMORYSPACE_DEVICE)
	{
		return pCall->Fail("space is \"kernel\", \"device\", or the id of a process.");
	}
	*pSpace = (uint)uProcess;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The log.

//The kernel writes only the addresses when it crashes. This adds their names.
static void PrintCode(ToolCall *pCall, const char *sLine)
{
	const bool bCode = strncmp(sLine, "Code at:", 8) == 0;
	if(!bCode && strncmp(sLine, "Called from:", 12) != 0)
	{
		return;
	}
	const char *sText = sLine + (bCode ? 8 : 12);
	while(*sText)
	{
		const int iEnd = IndexOf(sText, ' ');
		const uint uLength = (iEnd < 0) ? strlen(sText) : (uint)iEnd;
		ui64 uAddress;
		//Behind a driver is "(Name.bxd at 0x1234)".
		if(uLength >= 8 && *sText != '(' && ParseNumber((String("0x") + String(sText, uLength)).Text(), &uAddress))
		{
			pCall->Print("  %s\n", Symbols::Describe(0, uAddress - (bCode ? 0 : 1)).Text());	//A call can be the last instruction.
		}
		sText += uLength + ((iEnd < 0) ? 0 : 1);
	}
}

static bool ReadLog(ToolCall *pCall)
{
	const uint uLog = (strcmp(pCall->Text("log", "current"), "previous") == 0) ? KERNELLOG_PREVIOUS : KERNELLOG_CURRENT;
	const int iLines = pCall->Number("lines", DEFAULT_LOG_LINES);
	const char *sContains = pCall->CleanText("contains");
	ui64 uAfter = 0;
	if(pCall->Has("after") && !ParseNumber(pCall->Text("after"), &uAfter))
	{
		return pCall->Fail("after is the position that an earlier call returned.");
	}
	KERNELLOGINFO Info;
	char *pText = (char *)malloc(LOG_BYTES + 1);
	if(!pText)
	{
		return pCall->Fail("There is not enough memory.");
	}
	const uint uBytes = Diagnostics::ReadLog(uLog, uAfter, pText, LOG_BYTES, &Info);
	if(!Info.uEnd)
	{
		free(pText);
		return pCall->Fail("There is no log of before the last restart: the PC was turned off, or its memory was cleared.");
	}
	pText[uBytes] = '\0';
	::List<uint> Lines;	//Where those that are wanted start.
	for(uint uLine = 0; uLine < uBytes; )
	{
		uint uEnd = uLine;
		while(uEnd < uBytes && pText[uEnd] != '\n')
		{
			pText[uEnd] = pText[uEnd] ? pText[uEnd] : ' ';
			uEnd++;
		}
		pText[uEnd] = '\0';
		if(!*sContains || ContainsText(pText + uLine, sContains))
		{
			Lines.Add(uLine);
		}
		uLine = uEnd + 1;
	}
	for(uint uIndex = ((int)Lines.Count() > iLines) ? Lines.Count() - (uint)iLines : 0; uIndex < Lines.Count(); uIndex++)
	{
		pCall->AddText(pText + Lines[uIndex]);
		pCall->AddUTF8("\n", 1);
		PrintCode(pCall, pText + Lines[uIndex]);
	}
	free(pText);
	pCall->Print("[position %llu%s]", Info.uEnd, Info.bCrashed ? ": the kernel crashed here" : "");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Crashes.

static bool ListCrashes(ToolCall *pCall)
{
	static const char * const gRegisters[] = { "rax", "rdx", "rcx", "rbx", "rsi", "rdi", "rbp", "rsp", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15" };
	const int iWanted = pCall->Number("count", 3);
	const ui64 uNow = GetTickCount64();
	CRASHINFO *pCrashes = new CRASHINFO[MAX_CRASHES];
	const uint uCount = Diagnostics::ListCrashes(pCrashes, MAX_CRASHES);
	for(uint uCrash = 0; uCrash < uCount && uCrash < MAX_CRASHES && (int)uCrash < iWanted; uCrash++)
	{
		const CRASHINFO &Crash = pCrashes[uCrash];
		pCall->Print("%s, process %u, thread %u, %u seconds ago: %s", Crash.sPath, Crash.uProcess, Crash.uThread, (uint)((uNow - Crash.uTime) / 1000), Crash.sReason);
		if(Crash.bMemory)
		{
			pCall->Print(", it tried to %s 0x%llX", Crash.bWrite ? "write to" : "read", Crash.uMemory);
		}
		pCall->Print("\n");
		for(uint uFrame = 0; uFrame < Crash.uFrames && uFrame < MAX_CRASH_FRAMES; uFrame++)
		{
			const CRASHFRAME &Frame = Crash.Frames[uFrame];
			const String Name = Symbols::DescribeInFile(Crash.sPath, Frame.sModule, Frame.uOffset - (uFrame ? 1 : 0));
			pCall->Print("  %s 0x%llX %s\n", uFrame ? "called from" : "at", Frame.uAddress, Name.IsEmpty() ? (*Frame.sModule ? Frame.sModule : "?") : Name.Text());
		}
		pCall->Print(" ");
		for(uint uRegister = 0; uRegister < DEBUG_REGISTERS; uRegister++)
		{
			pCall->Print(" %s=%llX", gRegisters[uRegister], Crash.Registers.uGeneral[uRegister]);
		}
		pCall->Print(" rip=%llX flags=%llX\n\n", Crash.Registers.uAddress, Crash.Registers.uFlags);
	}
	pCall->Print(uCount ? "[%u since the start, the kernel remembers %u]" : "Nothing has crashed since the start.", uCount, MAX_CRASHES);
	delete[] pCrashes;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Memory and symbols.

static bool FindSymbols(ToolCall *pCall)
{
	uint uSpace;
	ui64 uAddress;
	if(!SpaceOf(pCall, &uSpace))
	{
		return false;
	}
	if(uSpace == MEMORYSPACE_DEVICE)
	{
		return pCall->Fail("A device has no symbols.");
	}
	const char *sName = pCall->CleanText("name");
	if(ParseNumber(sName, &uAddress))
	{
		pCall->Print("%s", Symbols::Describe(uSpace, uAddress).Text());
		return true;
	}
	Symbols::Search(pCall, uSpace, sName, 100);
	return true;
}

static void PrintHex(ToolCall *pCall, ui64 uAddress, const byte *pData, uint uBytes)
{
	for(uint uLine = 0; uLine < uBytes; uLine += 16)
	{
		char sText[17];
		pCall->Print("%llX ", uAddress + uLine);
		for(uint uByte = 0; uByte < 16; uByte++)
		{
			const bool bThere = uLine + uByte < uBytes;
			const byte uValue = bThere ? pData[uLine + uByte] : 0;
			pCall->Print(bThere ? " %02X" : "   ", uValue);
			sText[uByte] = !bThere ? '\0' : (uValue >= 32 && uValue < 127) ? (char)uValue : '.';
		}
		sText[16] = '\0';
		pCall->Print("  %s\n", sText);
	}
}

static bool ReadMemory(ToolCall *pCall)
{
	uint uSpace;
	ui64 uAddress;
	if(!SpaceOf(pCall, &uSpace) || !Symbols::Resolve(pCall, uSpace, pCall->CleanText("address"), &uAddress))
	{
		return false;
	}
	const char *sFormat = pCall->Text("format", "hex");
	const int iBytes = pCall->Number("bytes", DEFAULT_BYTES);
	if(iBytes < 1 || iBytes > MAX_TOOL_BYTES)
	{
		return pCall->Fail("bytes is 1 to %d.", MAX_TOOL_BYTES);
	}
	byte *pData = (byte *)calloc(1, iBytes + 1);
	uint uRead = 0;
	while(pData && uRead < (uint)iBytes)	//A page at a time, or less.
	{
		const uint uPart = Diagnostics::ReadMemory(uSpace, uAddress + uRead, pData + uRead, (uint)iBytes - uRead);
		uRead += uPart;
		if(!uPart)
		{
			break;
		}
	}
	if(!uRead)
	{
		free(pData);
		return pCall->Fail("There is no memory at 0x%llX in this space, or no such process.", uAddress);
	}
	if(strcmp(sFormat, "text") == 0)
	{
		pCall->Print("%llX \"", uAddress);
		pCall->AddOutput((const char *)pData, strlen((const char *)pData));
		pCall->Print("\"\n");
	}
	else if(strcmp(sFormat, "u32") == 0)
	{
		for(uint uByte = 0; uByte + 4 <= uRead; uByte += 4)
		{
			if(uByte % 32 == 0)
			{
				pCall->Print("%s%llX ", uByte ? "\n" : "", uAddress + uByte);
			}
			pCall->Print(" %08X", *(uint *)(pData + uByte));
		}
	}
	else if(strcmp(sFormat, "u64") == 0)
	{
		for(uint uByte = 0; uByte + 8 <= uRead; uByte += 8)
		{
			const ui64 uValue = *(ui64 *)(pData + uByte);
			const String Name = (uValue >= 0x100000 && uSpace != MEMORYSPACE_DEVICE) ? Symbols::Describe(uSpace, uValue) : String();
			const int iSpace = IndexOf(Name.Text(), ' ');
			pCall->Print("%llX  %016llX%s\n", uAddress + uByte, uValue, (iSpace > 0) ? Name.Text() + iSpace : "");
		}
	}
	else{
		PrintHex(pCall, uAddress, pData, uRead);
	}
	if(uRead < (uint)iBytes)
	{
		pCall->Print("[only %u bytes are there]", uRead);
	}
	free(pData);
	return true;
}

static int HexDigit(char c)
{
	return isdigit(c) ? c - '0' : isxdigit(c) ? ToLower(c) - 'a' + 10 : -1;
}

static bool WriteMemory(ToolCall *pCall)
{
	uint uSpace, uBytes = 0;
	ui64 uAddress;
	if(!SpaceOf(pCall, &uSpace) || !Symbols::Resolve(pCall, uSpace, pCall->CleanText("address"), &uAddress))
	{
		return false;
	}
	const char *sData = pCall->Text("data");
	byte *pData = (byte *)malloc(strlen(sData) / 2 + 1);
	bool bOK = pData != NULL;
	while(bOK && *sData)
	{
		if(IsSpace(*sData))
		{
			sData++;
			continue;
		}
		bOK = HexDigit(sData[0]) >= 0 && HexDigit(sData[1]) >= 0;
		if(bOK)
		{
			pData[uBytes++] = (byte)(HexDigit(sData[0]) * 16 + HexDigit(sData[1]));
			sData += 2;
		}
	}
	if(!bOK || !uBytes || uBytes > MAX_TOOL_BYTES)
	{
		free(pData);
		return pCall->Fail("data is bytes in hexadecimal, two digits each: \"90 90 C3\". At most %d.", MAX_TOOL_BYTES);
	}
	const bool bWritten = Diagnostics::WriteMemory(uSpace, uAddress, pData, uBytes);
	free(pData);
	if(!bWritten)
	{
		return pCall->Fail("%u bytes at 0x%llX can not be written: there is no such memory or process.", uBytes, uAddress);
	}
	pCall->Print("Wrote %u bytes at 0x%llX.", uBytes, uAddress);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Hardware.

static const char *ClassName(byte uClass, byte uSubClass)
{
	switch((uClass << 8) | uSubClass)
	{
		case 0x0101: return "IDE controller";
		case 0x0106: return "SATA controller";
		case 0x0108: return "NVMe disk";
		case 0x0200: return "Ethernet card";
		case 0x0280: return "Network card (Wi-Fi)";
		case 0x0300: return "Video card";
		case 0x0401: return "Sound card";
		case 0x0403: return "HD Audio";
		case 0x0600: return "Host bridge";
		case 0x0601: return "ISA bridge";
		case 0x0604: return "PCI bridge";
		case 0x0805: return "SD card reader";
		case 0x0C03: return "USB controller";
		case 0x0C05: return "SMBus";
		case 0x0D11: return "Bluetooth";
		default: break;
	}
	static const char * const gClasses[] = { "Old device", "Disk controller", "Network card", "Display", "Multimedia", "Memory", "Bridge", "Communication", "System device",
		"Input device", "Docking station", "Processor", "Serial bus", "Wireless device" };
	return (uClass < sizeof(gClasses) / sizeof(gClasses[0])) ? gClasses[uClass] : "Other";
}

static bool ListPci(ToolCall *pCall)
{
	PCIINFO *pDevices = new PCIINFO[MAX_PCI];
	const uint uCount = Diagnostics::ListPciDevices(pDevices, MAX_PCI);
	for(uint uDevice = 0; uDevice < uCount && uDevice < MAX_PCI; uDevice++)
	{
		const PCIINFO &Info = pDevices[uDevice];
		pCall->Print("%u:%u.%u  %04X:%04X  class %02X%02X%02X %s, revision %02X", Info.uBus, Info.uDevice, Info.uFunction, Info.uVendor, Info.uDeviceId, Info.uClass,
			Info.uSubClass, Info.uInterface, ClassName(Info.uClass, Info.uSubClass), Info.uRevision);
		if(Info.uInterrupt && Info.uInterrupt != 0xFF)
		{
			pCall->Print(", IRQ %u", Info.uInterrupt);
		}
		for(uint uBar = 0; uBar < 6; uBar++)
		{
			const uint uValue = Info.uBars[uBar];
			if(!uValue)
			{
				continue;
			}
			if(uValue & 1)
			{
				pCall->Print(", BAR%u port 0x%X", uBar, uValue & ~3u);
			}
			else if((uValue & 6) == 4 && uBar < 5)
			{
				pCall->Print(", BAR%u memory 0x%llX", uBar, ((ui64)Info.uBars[uBar + 1] << 32) | (uValue & ~15u));
				uBar++;
			}
			else{
				pCall->Print(", BAR%u memory 0x%X", uBar, uValue & ~15u);
			}
		}
		pCall->Print("\n");
	}
	delete[] pDevices;
	if(!uCount)
	{
		pCall->Print("This PC has no PCI devices. A Hyper-V VM of generation 2 has its devices on the VMBus: system_info has their drivers.");
	}
	return true;
}

//For PCI "bus:device.function+offset", a number for the others.
static bool HardwareAddress(ToolCall *pCall, uint *pWhat, uint *pAddress, uint *pSize)
{
	static const struct { const char *sName; uint uWhat; uint uSize; } gKinds[] = { { "port8", HARDWARE_PORT8, 1 }, { "port16", HARDWARE_PORT16, 2 },
		{ "port32", HARDWARE_PORT32, 4 }, { "pci", HARDWARE_PCI, 4 }, { "msr", HARDWARE_MSR, 1 }, { "control", HARDWARE_CONTROL, 1 } };
	const char *sKind = pCall->Text("kind");
	const char *sAddress = pCall->Text("address");
	uint uKind = 0;
	while(strcmp(gKinds[uKind].sName, sKind) != 0)
	{
		uKind++;
	}
	*pWhat = gKinds[uKind].uWhat;
	*pSize = gKinds[uKind].uSize;
	ui64 uParts[4] = { 0, 0, 0, 0 };
	if(*pWhat != HARDWARE_PCI)
	{
		if(!ParseNumber(sAddress, &uParts[0]) || uParts[0] > 0xFFFFFFFF)
		{
			return pCall->Fail("address is a number, like 0x3F8.");
		}
		*pAddress = (uint)uParts[0];
		return true;
	}
	static const char gEnds[] = { ':', '.', '+', '\0' };
	bool bOK = true;
	for(uint uPart = 0; uPart < 4 && bOK; uPart++)
	{
		const int iEnd = gEnds[uPart] ? IndexOf(sAddress, gEnds[uPart]) : (int)strlen(sAddress);
		bOK = iEnd > 0 && ParseNumber(String(sAddress, (uint)iEnd).Text(), &uParts[uPart]);
		sAddress += bOK ? iEnd + (gEnds[uPart] ? 1 : 0) : 0;
	}
	if(!bOK || uParts[0] > 255 || uParts[1] > 31 || uParts[2] > 7 || uParts[3] > 252 || (uParts[3] & 3))
	{
		return pCall->Fail("For pci, address is bus:device.function+offset, like 0:3.0+0x10. The offset is a multiple of 4.");
	}
	*pAddress = HARDWARE_PCI_ADDRESS((uint)uParts[0], (uint)uParts[1], (uint)uParts[2], (uint)uParts[3]);
	return true;
}

static bool ReadHardware(ToolCall *pCall)
{
	uint uWhat, uAddress, uSize;
	const int iCount = pCall->Number("count", 1);
	if(!HardwareAddress(pCall, &uWhat, &uAddress, &uSize))
	{
		return false;
	}
	if(iCount < 1 || iCount > MAX_REGISTERS)
	{
		return pCall->Fail("count is 1 to %d.", MAX_REGISTERS);
	}
	for(uint uIndex = 0; uIndex < (uint)iCount; uIndex++)
	{
		const uint uAt = uAddress + uIndex * uSize;
		ui64 uValue;
		if(!Diagnostics::ReadHardware(uWhat, uAt, &uValue))
		{
			return pCall->Fail("There is nothing at 0x%X.", (uWhat == HARDWARE_PCI) ? uAt & 0xFF : uAt);
		}
		pCall->Print("0x%X: 0x%llX\n", (uWhat == HARDWARE_PCI) ? uAt & 0xFF : uAt, uValue);
	}
	return true;
}

static bool WriteHardware(ToolCall *pCall)
{
	uint uWhat, uAddress, uSize;
	ui64 uValue;
	if(!HardwareAddress(pCall, &uWhat, &uAddress, &uSize))
	{
		return false;
	}
	if(!ParseNumber(pCall->Text("value"), &uValue))
	{
		return pCall->Fail("value is a number, like 0x80.");
	}
	if(!Diagnostics::WriteHardware(uWhat, uAddress, uValue))
	{
		return pCall->Fail("That can not be written.");
	}
	pCall->Print("Written.");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL }
#define SPACE_PARAMETER		{ "space", PARAMETER_TEXT, false, "Whose memory: kernel (default), device (registers at a physical address), or the id of a process.", NULL }

static const TOOLPARAMETER gNoParameters[] = { END };

static const TOOLPARAMETER gLogParameters[] = {
	{ "log", PARAMETER_TEXT, false, "previous is the log from before the last restart: after a crash of the kernel, its end says why. Default current.", "current|previous" },
	{ "lines", PARAMETER_NUMBER, false, "The last this many. Default 150.", NULL },
	{ "contains", PARAMETER_TEXT, false, "Only lines with this text.", NULL },
	{ "after", PARAMETER_TEXT, false, "Only what is new since the position that an earlier call returned.", NULL }, END };

static const TOOLPARAMETER gCrashParameters[] = { { "count", PARAMETER_NUMBER, false, "The last this many. Default 3.", NULL }, END };

static const TOOLPARAMETER gSymbolParameters[] = {
	{ "name", PARAMETER_TEXT, true, "A part of a name like Scheduler::, or an address like 0x10A2F0 to get its name.", NULL },
	{ "space", PARAMETER_TEXT, false, "kernel (default, with the drivers), or the id of a process.", NULL }, END };

static const TOOLPARAMETER gReadParameters[] = {
	{ "address", PARAMETER_TEXT, true, "0x10A2F0, or a symbol like gScheduler or gScheduler+0x10.", NULL }, SPACE_PARAMETER,
	{ "bytes", PARAMETER_NUMBER, false, "Default 256, at most 8192.", NULL },
	{ "format", PARAMETER_TEXT, false, "hex (default), text up to its null, or numbers. u64 also names what is an address of code or data.", "hex|text|u32|u64" }, END };

static const TOOLPARAMETER gWriteParameters[] = {
	{ "address", PARAMETER_TEXT, true, "A number or a symbol.", NULL }, SPACE_PARAMETER,
	{ "data", PARAMETER_TEXT, true, "Bytes in hexadecimal, in the order of the memory: \"90 90 C3\".", NULL }, END };

#define KIND_PARAMETER		{ "kind", PARAMETER_TEXT, true, "An I/O port with 8, 16 or 32 bits, a PCI register, an MSR, or a control register.", "port8|port16|port32|pci|msr|control" }
#define PLACE_PARAMETER		{ "address", PARAMETER_TEXT, true, "The port or the number of the register. For pci: bus:device.function+offset, like 0:3.0+0x10.", NULL }

static const TOOLPARAMETER gReadHardwareParameters[] = { KIND_PARAMETER, PLACE_PARAMETER,
	{ "count", PARAMETER_NUMBER, false, "This many after each other. Default 1, at most 64.", NULL }, END };

static const TOOLPARAMETER gWriteHardwareParameters[] = { KIND_PARAMETER, PLACE_PARAMETER, { "value", PARAMETER_TEXT, true, "Like 0x80.", NULL }, END };

static const TOOL gTools[] = {
	{ "read_kernel_log", TOOL_READS, "The log of the kernel, the same as on its serial port.", gLogParameters, ReadLog },
	{ "list_crashes", TOOL_READS, "Applications that crashed: why, where, the call stack with function names, and the registers. Also after the process is gone.", gCrashParameters,
		ListCrashes },
	{ "find_symbols", TOOL_READS, "Functions and variables by a part of their name, or the name of an address: in the kernel or a process.", gSymbolParameters, FindSymbols },
	{ "read_memory", TOOL_READS, "Reads memory of the kernel, a process or a device, while everything runs.", gReadParameters, ReadMemory },
	{ "write_memory", TOOL_DESTROYS, "Writes memory of the kernel, a process or a device. A mistake in the kernel stops the system.", gWriteParameters, WriteMemory },
	{ "list_pci_devices", TOOL_READS, "All PCI devices: place, vendor:device, what it is, IRQ, and where its registers are.", gNoParameters, ListPci },
	{ "read_hardware", TOOL_READS, "Reads I/O ports, PCI registers, MSRs and control registers. Reading can change the state of a device.", gReadHardwareParameters, ReadHardware },
	{ "write_hardware", TOOL_DESTROYS, "Writes an I/O port, a PCI register or an MSR. A mistake stops the system.", gWriteHardwareParameters, WriteHardware }
};

extern const TOOLLIST gKernelTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
