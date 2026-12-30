////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFI_CPP_
#define _WIFI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Wifi.h. The password, and what is made of it, must never be in the log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../Core/Locks.h"
#include "../Core/MemoryManager.h"
#include "../Core/Random.h"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/FileManager.h"
#include "Network.h"
#include "SavedNetworks.h"
#include "Wifi.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SAVED_FILE			"System\\Wifi.yaml"
#define SAVED_FILE_MAX		65536
#define THREAD_STACK		32768

#define RX_FRAMES			256		//For the network stack.
#define TX_FRAMES			64		//From it.

#define MAX_ADAPTERS		4
#define START_TRIES			5
#define GOOD_TIME			60000	//If it worked for this long, it is allowed to break again.
#define CHOOSE_TIME			5000	//How often the thread looks for another saved network, while there is no connection.

typedef struct _tag_Ethernet_Frame {
	uint uBytes;
	byte uData[ETH_MAX_FRAME];
} ETHERNETFRAME;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MUTEX gWifiLock;					//Everything below that does not say something else.
static MUTEX gSaveLock;				//While the file is read or written. Before gStorageLock and gWifiLock.

static WIFIDEVICE gDevices[MAX_ADAPTERS];	//All adapters, the last one is used. Only for the USB thread, and while the kernel starts.
static uint gDeviceCount;
static WIFIDEVICE gDevice;			//The one that is used. Changes only while there is no thread.
static THREAD *gpThread;			//NULL while there is no adapter. As gDevices.
static WAITQUEUE gWake;
static volatile bool gStop;
static volatile bool gHaveAdapter;
static volatile bool gLinked;		//What Network::SetLink() was told.

static WifiStation gStation;
static bool gReady;					//The adapter works, and gStation has been initialized.
static volatile bool gBroken;		//It does not work, and the thread has given up. False again when somebody wants a search or a connection.

//What the system calls want.
static bool gSearchWanted;
static bool gChanged;				//The network below is another one.
static bool gWanted;
static bool gKeep;					//It is saved as soon as it works.
static bool gAutomatic;				//Another saved one is as good, if this one is not there.
static SAVEDNETWORK gNetwork;

static SavedNetworks gSaved;
static bool gSavedRead;
static uint gRefused;				//Bits of those in gSaved that did not work.
static uint gChooseTime;

//The rings. The thread writes gRxNext, and the network stack gRxRead. They go on when another adapter is used: the network stack can be in the functions for the
//	one before.
static ETHERNETFRAME *gRx;
static volatile uint gRxNext;
static volatile uint gRxRead;
static ETHERNETFRAME *gTx;
static KLOCK gTxLock;				//For those that put frames in.
static volatile uint gTxNext;
static volatile uint gTxRead;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The functions of the network device.
static bool WifiSend(const byte *pFrame, uint uLength, uint uQueue)
{
	(void)uQueue;
	if(uLength > ETH_MAX_FRAME || !gLinked)
	{
		return false;
	}
	const uint uFlags = KLock_Acquire(&gTxLock);
	const uint uNext = gTxNext;
	const bool bRoom = uNext - AtomicLoad(&gTxRead) < TX_FRAMES;
	if(bRoom)
	{
		ETHERNETFRAME *pOut = &gTx[uNext % TX_FRAMES];
		memcpy(pOut->uData, pFrame, uLength);
		pOut->uBytes = uLength;
		AtomicStore(&gTxNext, uNext + 1);
	}
	KLock_Release(&gTxLock, uFlags);
	Wifi::Wake();
	return bRoom;
}

//Only one thread of the network calls it.
static uint WifiReceive(byte *pOut, uint uQueue)
{
	(void)uQueue;
	const uint uRead = gRxRead;
	if(uRead == AtomicLoad(&gRxNext))
	{
		return 0;
	}
	const ETHERNETFRAME *pFrame = &gRx[uRead % RX_FRAMES];
	const uint uBytes = pFrame->uBytes;
	memcpy(pOut, pFrame->uData, uBytes);
	AtomicStore(&gRxRead, uRead + 1);
	return uBytes;
}

//Gives the adapter what the network stack wants to send, as much as fits.
static void SendFrames(void)
{
	uint uRead = gTxRead;
	while(uRead != AtomicLoad(&gTxNext) && gDevice.HasRoom(gDevice.pContext))
	{
		const ETHERNETFRAME *pFrame = &gTx[uRead % TX_FRAMES];
		(void)gStation.Send(pFrame->uData, pFrame->uBytes); //Without a connection, it is lost.
		uRead++;
		AtomicStore(&gTxRead, uRead);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the station needs, see WIFIRADIO.
static bool RadioSetChannel(void *pContext, uint uChannel)
{
	return gDevice.SetChannel(pContext, uChannel);
}

static bool RadioSetLink(void *pContext, const WIFILINK *pLink)
{
	return gDevice.SetLink(pContext, pLink);
}

static bool RadioSend(void *pContext, const byte *pFrame, uint uBytes, uint uRate)
{
	return gDevice.Send(pContext, pFrame, uBytes, uRate);
}

static void RadioDeliver(void *pContext, const byte *pFrame, uint uBytes)
{
	(void)pContext;
	const uint uNext = gRxNext;
	if(uBytes > ETH_MAX_FRAME || uNext - AtomicLoad(&gRxRead) >= RX_FRAMES)
	{
		return;
	}
	ETHERNETFRAME *pOut = &gRx[uNext % RX_FRAMES];
	memcpy(pOut->uData, pFrame, uBytes);
	pOut->uBytes = uBytes;
	AtomicStore(&gRxNext, uNext + 1);
	Network::Interrupt(gDevice.pNetwork, 0);
}

static void RadioRandom(void *pContext, void *pOut, uint uBytes)
{
	(void)pContext;
	Random::Get(pOut, uBytes);
}

static void RadioLog(void *pContext, const char *sText)
{
	(void)pContext;
	Serial->Log("Wi-Fi: %s", sText);
}

static void StartStation(void)
{
	WIFIRADIO Radio;
	memset(&Radio, 0, sizeof(Radio));
	Radio.pContext = gDevice.pContext;
	Radio.pChannels = gDevice.pChannels;
	Radio.uChannels = gDevice.uChannels;
	Radio.SetChannel = RadioSetChannel;
	Radio.SetLink = RadioSetLink;
	Radio.Send = RadioSend;
	Radio.Deliver = RadioDeliver;
	Radio.Random = RadioRandom;
	Radio.Log = RadioLog;
	Radio.Ht = gDevice.Ht;
	gStation.Initialize(&Radio, gDevice.pNetwork->uMac);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The text of the file, NULL if there is none. The caller frees it.
static char *ReadSavedFile(void)
{
	MutexGuard Guard(&gStorageLock);
	SYSFILEINFO File;
	if(!Files->GetFileInfo(SAVED_FILE, &File) || File.uSize > SAVED_FILE_MAX)
	{
		return NULL;
	}
	char *sText = (char *)calloc((uint)File.uSize + 1, 1);
	const uint uHandle = sText ? Files->OpenFile(SAVED_FILE, FILE_READ) : 0;
	if(uHandle)
	{
		if(Files->ReadFile(uHandle, sText, (uint)File.uSize) != File.uSize)
		{
			sText[0] = '\0';
		}
		Files->CloseFile(uHandle);
	}
	return sText;
}

//Reads the saved networks, if that has not been done. Without a lock.
static void ReadSaved(void)
{
	MutexGuard Saving(&gSaveLock);
	if(gSavedRead)
	{
		return;
	}
	char *sText = ReadSavedFile();
	MutexGuard Guard(&gWifiLock);
	gSaved.Clear();
	if(sText)
	{
		gSaved.Read(sText);
	}
	gRefused = 0;
	gSavedRead = true;
	free(sText);
}

//Writes them. Without a lock.
static void WriteSaved(void)
{
	MutexGuard Saving(&gSaveLock);
	char *sText = (char *)calloc(WIFI_SAVED_TEXT, 1);
	if(!sText)
	{
		return;
	}
	uint uBytes;
	{
		MutexGuard Guard(&gWifiLock);
		uBytes = gSaved.Write(sText, WIFI_SAVED_TEXT);
	}
	bool bWritten = false;
	{
		MutexGuard Storage(&gStorageLock);
		const uint uHandle = Files->OpenFile(SAVED_FILE, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
		if(uHandle)
		{
			bWritten = (Files->WriteFile(uHandle, sText, uBytes) == uBytes);
			Files->CloseFile(uHandle);
		}
	}
	free(sText);
	if(!bWritten)
	{
		Serial->Log("Wi-Fi: %s can not be written, the network is only known until the next start.", SAVED_FILE);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//From now on, this network is wanted.
static void Want(const SAVEDNETWORK *pNetwork, bool bKeep, bool bAutomatic)
{
	gNetwork = *pNetwork;
	gWanted = gChanged = true;
	gKeep = bKeep;
	gAutomatic = bAutomatic;
	gChooseTime = GetTickCount();
}

//Is there an access point of this network? pList is what the station has found.
static bool IsThere(const SAVEDNETWORK *pNetwork, const WIFINETWORK *pList, uint uCount)
{
	for(uint uFound = 0; uFound < uCount; uFound++)
	{
		if(strlen(pList[uFound].sName) == pNetwork->uNameBytes && memcmp(pList[uFound].sName, pNetwork->uName, pNetwork->uNameBytes) == 0)
		{
			return true;
		}
	}
	return false;
}

//The saved network that is wanted is not there, or does not work: takes another one that is there.
static void ChooseSaved(void)
{
	WIFISTATUS Status;
	gStation.GetStatus(&Status);
	const bool bFailed = (Status.uState == WIFI_FAILED);
	if(!gAutomatic || gSaved.Count() < 2 || Status.bSearch || !(bFailed || (Status.uState == WIFI_SEARCHING && Status.uError))
		|| GetTickCount() - gChooseTime < CHOOSE_TIME)
	{
		return;
	}
	gChooseTime = GetTickCount();
	static WIFINETWORK Found[WIFI_MAX_FOUND];
	const uint uCount = gStation.List(Found, WIFI_MAX_FOUND, GetTickCount());
	for(uint uNetwork = 0; uNetwork < gSaved.Count(); uNetwork++)
	{
		const SAVEDNETWORK *pNetwork = gSaved.Get(uNetwork);
		if(pNetwork->uNameBytes == gNetwork.uNameBytes && memcmp(pNetwork->uName, gNetwork.uName, gNetwork.uNameBytes) == 0)
		{
			gRefused |= bFailed ? 1u << uNetwork : 0;
		}
		else if(!(gRefused & (1u << uNetwork)) && IsThere(pNetwork, Found, uCount))
		{
			Want(pNetwork, true, true);
			return;
		}
	}
	gSearchWanted = bFailed; //Perhaps one of them comes later. Otherwise the station already looks for its own.
}

//Tells the station what the system calls want.
static void HandleRequests(void)
{
	if(gChanged)
	{
		gChanged = false;
		if(gWanted)
		{
			gStation.Connect(gNetwork.uName, gNetwork.uNameBytes, gNetwork.bKey ? gNetwork.uKey : NULL, GetTickCount());
		}
		else{
			gStation.Disconnect(GetTickCount());
		}
	}
	if(gSearchWanted)
	{
		gSearchWanted = false;
		gStation.Search();
	}
}

//One round of the thread. Returns how long it can wait, WIFI_ADAPTER_BROKEN is possible with *pBroken only.
static uint Round(bool *pConnected, bool *pSave, bool *pBroken)
{
	MutexGuard Guard(&gWifiLock);
	HandleRequests();
	uint uWait = gDevice.Work(gDevice.pContext, GetTickCount());
	if(uWait == WIFI_ADAPTER_BROKEN)
	{
		*pBroken = true;
		gReady = false;
		return 0;
	}
	const uint uStation = gStation.Work(GetTickCount());
	uWait = (uStation < uWait) ? uStation : uWait;
	SendFrames();
	*pConnected = gStation.IsConnected();
	if(*pConnected)
	{
		if(gKeep)
		{
			gKeep = false;
			gAutomatic = true;
			*pSave = gSaved.Add(&gNetwork);
			gRefused = 0;
		}
	}
	else{
		ChooseSaved();
		uWait = (gChanged || gSearchWanted) ? 0 : (uWait < CHOOSE_TIME) ? uWait : CHOOSE_TIME;
	}
	return uWait;
}

static void SetLinked(bool bLinked)
{
	if(gLinked != bLinked)
	{
		gLinked = bLinked;
		Network::SetLink(gDevice.pNetwork, bLinked);
	}
}

//Until the adapter breaks, or is gone.
static void Run(void)
{
	{
		MutexGuard Guard(&gWifiLock);
		StartStation();
		gReady = true;
		gChanged = gWanted; //Also after it broke.
		gSearchWanted = true;
	}
	bool bBroken = false;
	while(!gStop && !bBroken)
	{
		const uint uSeen = gWake.uGeneration;
		bool bConnected = false;
		bool bSave = false;
		const uint uWait = Round(&bConnected, &bSave, &bBroken);
		SetLinked(bConnected); //Without the lock: it takes those of the network.
		if(bSave)
		{
			WriteSaved();
		}
		if(uWait && !gStop && !bBroken)
		{
			(void)Scheduler::Wait(&gWake, uSeen, uWait, false);
		}
	}
	SetLinked(false);
	MutexGuard Guard(&gWifiLock);
	if(!bBroken)
	{
		gStation.Disconnect(GetTickCount());
	}
	gReady = false;
}

//Waits for this time, or until the adapter is gone.
static void Rest(uint uTime)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = gWake.uGeneration;
		const uint uPassed = GetTickCount() - uStart;
		if(gStop || uPassed >= uTime || (uTime == WAIT_FOREVER && !gBroken))
		{
			return;
		}
		(void)Scheduler::Wait(&gWake, uSeen, uTime - uPassed, false);
	}
}

static void WifiThread(void *pArgument)
{
	(void)pArgument;
	(void)Bkl::ReleaseAll();
	ReadSaved();
	{
		MutexGuard Guard(&gWifiLock);
		if(!gWanted && gSaved.Count())
		{
			Want(gSaved.Get(0), true, true);
		}
	}
	AtomicStore(&gTxRead, AtomicLoad(&gTxNext)); //Those were for the connection of another adapter.
	uint uFailures = 0;
	while(!gStop)
	{
		const uint uStart = GetTickCount();
		if(gDevice.Start(gDevice.pContext))
		{
			Run();
			uFailures = (GetTickCount() - uStart >= GOOD_TIME) ? 0 : uFailures;
		}
		gDevice.Stop(gDevice.pContext);
		if(!gStop && ++uFailures == START_TRIES)
		{
			Serial->Log("Wi-Fi: the adapter does not work. A search tries it again, or plug it out and in.");
			gBroken = true;
			while(gBroken && !gStop)
			{
				Rest(WAIT_FOREVER);
			}
			uFailures = 0;
		}
		else if(!gStop)
		{
			Serial->Log("Wi-Fi: the adapter is started again.");
			Rest(uFailures * 1000);
		}
	}
	Scheduler::ExitThread();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Wifi::Initialize(void)
{
	KLock_Init(&gTxLock, "wireless frames", LOCK_RANK_NETWORK);
}

//Starts to use an adapter. False if there is not enough memory.
static bool Use(const WIFIDEVICE *pDevice)
{
	if(!gRx)
	{
		gRx = (ETHERNETFRAME *)calloc(RX_FRAMES, sizeof(ETHERNETFRAME));
	}
	if(!gTx)
	{
		gTx = (ETHERNETFRAME *)calloc(TX_FRAMES, sizeof(ETHERNETFRAME));
	}
	{
		MutexGuard Guard(&gWifiLock);
		gStop = gReady = gBroken = gLinked = false;
		gDevice = *pDevice;
	}
	gpThread = (gRx && gTx) ? Scheduler::CreateThread("Wi-Fi", WifiThread, NULL, THREAD_STACK, NULL, NULL, false) : NULL;
	gHaveAdapter = (gpThread != NULL);
	if(gpThread)
	{
		Scheduler::StartThread(gpThread);
	}
	return gpThread != NULL;
}

//Stops to use the adapter. After this, none of its functions is called.
static void StopUsing(void)
{
	if(!gpThread)
	{
		return;
	}
	gHaveAdapter = false;
	gStop = true;
	Wifi::Wake();
	while(AtomicLoad(&gpThread->uState) != THREAD_DEAD)
	{
		Sleep(5);
	}
	Scheduler::FreeThread(gpThread);
	gpThread = NULL;
}

//Uses the adapter that came last. False if that is not possible.
static bool UseLast(void)
{
	return gDeviceCount && Use(&gDevices[gDeviceCount - 1]);
}

bool Wifi::Add(const WIFIDEVICE *pDevice)
{
	NETDEVICE *pNetwork = pDevice->pNetwork;
	pNetwork->uIrq = NO_IRQ;
	pNetwork->bOwnInterrupts = true;
	pNetwork->bParallel = true;
	pNetwork->bWireless = true;
	pNetwork->bNoLink = true; //Until there is a connection.
	pNetwork->Send = WifiSend;
	pNetwork->Receive = WifiReceive;
	if(gDeviceCount == MAX_ADAPTERS)
	{
		return false;
	}
	StopUsing();
	gDevices[gDeviceCount++] = *pDevice;
	if(UseLast())
	{
		return true;
	}
	gDeviceCount--;
	(void)UseLast();
	return false;
}

void Wifi::Remove(NETDEVICE *pNetwork)
{
	uint uDevice = 0;
	while(uDevice < gDeviceCount && gDevices[uDevice].pNetwork != pNetwork)
	{
		uDevice++;
	}
	if(uDevice == gDeviceCount)
	{
		Network::RemoveAdapter(pNetwork);
		return;
	}
	const bool bUsed = gpThread && gDevice.pNetwork == pNetwork;
	if(bUsed)
	{
		StopUsing();
	}
	for(gDeviceCount--; uDevice < gDeviceCount; uDevice++)
	{
		gDevices[uDevice] = gDevices[uDevice + 1];
	}
	Network::RemoveAdapter(pNetwork);
	if(bUsed)
	{
		(void)UseLast();
	}
	if(!gDeviceCount)
	{
		free(gRx); //Nobody uses the rings anymore.
		free(gTx);
		gRx = gTx = NULL;
	}
}

void Wifi::Wake(void)
{
	Scheduler::WakeAll(&gWake);
}

void Wifi::Input(byte *pFrame, uint uBytes, const WIFIRECEIVED *pReceived)
{
	gStation.Input(pFrame, uBytes, pReceived, GetTickCount());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Wifi::GetStatus(WIFISTATUS *pOut)
{
	memset(pOut, 0, sizeof(WIFISTATUS));
	if(!gHaveAdapter)
	{
		return false;
	}
	MutexGuard Guard(&gWifiLock);
	if(gReady && !gChanged)
	{
		gStation.GetStatus(pOut);
		pOut->bSearch = pOut->bSearch || gSearchWanted;
	}
	else{
		//The adapter starts, or the thread has not seen yet what is wanted.
		pOut->uState = gBroken ? WIFI_FAILED : gWanted ? WIFI_SEARCHING : WIFI_IDLE;
		pOut->uError = gBroken ? WIFIERROR_ADAPTER : WIFIERROR_NONE;
		pOut->bSearch = !gBroken;
		if(gWanted)
		{
			memcpy(pOut->sName, gNetwork.uName, gNetwork.uNameBytes);
		}
	}
	strncpy(pOut->sCard, gDevice.pNetwork->sName, sizeof(pOut->sCard) - 1);
	return true;
}

bool Wifi::Search(void)
{
	if(!gHaveAdapter)
	{
		return false;
	}
	{
		MutexGuard Guard(&gWifiLock);
		gSearchWanted = true;
		gBroken = false;
	}
	Wake();
	return true;
}

uint Wifi::List(WIFINETWORK *pOut, uint uMaxCount)
{
	if(!gHaveAdapter)
	{
		return 0;
	}
	MutexGuard Guard(&gWifiLock);
	if(!gReady)
	{
		return 0;
	}
	const uint uCount = gStation.List(pOut, uMaxCount, GetTickCount());
	for(uint uNetwork = 0; uNetwork < uCount && uNetwork < uMaxCount; uNetwork++)
	{
		pOut[uNetwork].bSaved = gSaved.Find((const byte *)pOut[uNetwork].sName, strlen(pOut[uNetwork].sName)) != NULL;
	}
	return uCount;
}

//The key of a password: 64 digits are the key itself. False if it is neither.
static bool MakeKey(const char *sPassword, SAVEDNETWORK *pOut)
{
	const uint uLength = strlen(sPassword);
	if(uLength >= 8 && uLength < WIFI_MAX_PASSWORD)
	{
		WifiCrypto::KeyFromPassword(sPassword, pOut->uName, pOut->uNameBytes, pOut->uKey);
		return true;
	}
	return uLength == WIFI_MAX_PASSWORD && SavedNetworks::ReadKey(sPassword, pOut->uKey);
}

bool Wifi::Connect(const WIFICONNECT *pIn)
{
	SAVEDNETWORK Network;
	memset(&Network, 0, sizeof(Network));
	Network.uNameBytes = strlen(pIn->sName);
	if(!gHaveAdapter || !Network.uNameBytes || Network.uNameBytes > WIFI_MAX_NAME)
	{
		return false;
	}
	memcpy(Network.uName, pIn->sName, Network.uNameBytes);
	Network.bKey = (pIn->sPassword[0] != '\0');
	if(Network.bKey && !MakeKey(pIn->sPassword, &Network))
	{
		return false;
	}
	ReadSaved();
	{
		MutexGuard Guard(&gWifiLock);
		const SAVEDNETWORK *pSaved = gSaved.Find(Network.uName, Network.uNameBytes);
		Want((pSaved && !Network.bKey) ? pSaved : &Network, pIn->bSave, false);
		gBroken = false;
	}
	Wake();
	return true;
}

bool Wifi::Disconnect(void)
{
	if(!gHaveAdapter)
	{
		return false;
	}
	{
		MutexGuard Guard(&gWifiLock);
		gWanted = gKeep = gAutomatic = false;
		gChanged = true;
		memset(&gNetwork, 0, sizeof(gNetwork));
	}
	Wake();
	return true;
}

bool Wifi::Forget(const char *sName)
{
	ReadSaved();
	bool bRemoved;
	{
		MutexGuard Guard(&gWifiLock);
		bRemoved = gSaved.Remove((const byte *)sName, strlen(sName));
		gRefused = 0;
		if(strlen(sName) == gNetwork.uNameBytes && memcmp(sName, gNetwork.uName, gNetwork.uNameBytes) == 0)
		{
			gKeep = false; //The connection stays, but it is not saved again.
		}
	}
	if(bRemoved)
	{
		WriteSaved();
	}
	return bRemoved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
