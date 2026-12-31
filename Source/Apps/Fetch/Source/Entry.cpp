////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FETCH_ENTRY_CPP_
#define _FETCH_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Gets a web page or file over HTTP or HTTPS: "FETCH https://name[:port]/path [file]". Displays it on the screen, or saves it
        in a file. Without "https://" it is plain HTTP.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Application/API.h"
#include "Common/Http/HttpClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		15000
#define ANSWER_TIMEOUT		15000
#define PIECE_SIZE			32768

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays text, without the characters that would do something else to the screen.
static void PrintText(const char *pText, uint uBytes)
{
	for(uint uChar = 0; uChar < uBytes; uChar++)
	{
		const char c = pText[uChar];
		if(c != '\r' && (c >= ' ' || c == '\n' || c == '\t'))
		{
			printf("%c", c);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sTyped[URL_MAX], sUrl[URL_MAX], sFile[APPLICATION_MAX_PATH];
	const char *sArguments = GetArguments();
	if(!NextArgument(&sArguments, sTyped, sizeof(sTyped)) || !Url::FromTyped(sTyped, "", sUrl) || !Url::IsWeb(sUrl))
	{
		printf("Usage: FETCH [http://|https://]name[:port]/path [file]\n");
		return 1;
	}
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	const bool bSave = (*sArguments != '\0');
	if(bSave && !FullPath(sArguments, sFile))
	{
		printf("The file name is too long.\n");
		return 1;
	}

	Keyboard::KillCommand(false);
	HttpClient Client;
	Client.SetAgent("TightOS-Fetch");
	Client.SetTimeouts(CONNECT_TIMEOUT, ANSWER_TIMEOUT);
	printf("Connecting to %s\n", sUrl);
	if(!Client.Get(sUrl))
	{
		printf("%s\n", Client.ErrorText());
		return 1;
	}
	if(strcmp(Client.Url(), sUrl) != 0)
	{
		printf("Sent on to %s\n", Client.Url());
	}
	if(Client.Encryption()[0])
	{
		printf("Encrypted with %s\n", Client.Encryption());
	}
	printf("%s\n", Client.StatusLine());

	File Output;
	if(bSave && !Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		printf("Could not create %s: %s\n", sFile, FileSystem::LastErrorText());
		return 1;
	}
	static char Piece[PIECE_SIZE];
	ui64 uTotal = 0;
	uint uBytes;
	while((uBytes = Client.Read(Piece, sizeof(Piece))) != 0)
	{
		if(uBytes == HTTP_FAILED)
		{
			printf("\n%s\n", Client.ErrorText());
			return 1;
		}
		uTotal += uBytes;
		if(!bSave)
		{
			PrintText(Piece, uBytes);
		}
		else if(Output.Write(Piece, uBytes) != uBytes)
		{
			printf("Could not write %s: %s\n", sFile, FileSystem::LastErrorText());
			return 1;
		}
	}
	if(Client.WasCutOff())
	{
		printf("\nThe server did not say that this was all, so there can be more.\n");
	}
	if(bSave)
	{
		Output.Close();
		printf("Saved %llu bytes in %s\n", uTotal, sFile);
	}
	else{
		printf("\n");
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
