////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_MCPSERVER_CPP_
#define _MCPSERV_MCPSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See McpServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Base64.h"
#include "Common/HttpText.h"
#include "Common/OS.h"

#include "McpServer.h"
#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_REQUEST			(16u * 1024 * 1024)
#define MAX_ANSWER			60000u		//Characters of text. More does not fit in what a model can read at once.
#define COPY_SIZE			65536u
#define FILES_PATH			"/files/"
#define JSON_TYPE			"application/json"
#define TEXT_TYPE			"text/plain; charset=utf-8"

//Of JSON-RPC.
#define RPC_PARSE			-32700
#define RPC_REQUEST			-32600
#define RPC_METHOD			-32601
#define RPC_PARAMETERS		-32602

//The newest one first.
static const char * const gVersions[] = { "2025-11-25", "2025-06-18", "2025-03-26" };

static const TOOLLIST * const gLists[] = { &gSystemTools, &gFileTools, &gSourceTools, &gSymbolTools, &gKernelTools, &gFormTools, &gDebugTools };
#define LIST_COUNT			(sizeof(gLists) / sizeof(gLists[0]))

//What the client gives to the model before anything else.
static const char gInstructions[] =
	"These tools run inside " OS_NAME " " OS_VERSION ", a small x86-64 operating system of its own (not Windows, not Linux), and control all of it. Use them to debug the "
	"system and to develop applications for it.\n"
	"- Read C:\\Documentation\\Guide\\McpTips.md before you start: what goes wrong most often, and how to make a test machine with this server on.\n"
	"- Paths look like C:\\Apps\\Notepad\\Notepad.bxe. Capitals do not matter. Applications are ELF files named .bxe, libraries .BXL, drivers .bxd. C:\\Documentation has everything about "
	"the system and its API as .md files: start with C:\\Documentation\\Guide\\README.md, and use search_files there before you guess.\n"
	"- run_command runs any command of the shell and gives its text: dir, copy, del, git, g++ and so on. \"help\" lists its commands.\n"
	"- To build an application in the system: With Visual Dev installed: g++ Main.cpp @\\Apps\\VisualDev\\Development\\SDK.rsp -o Main.bxe (with -g to debug it by lines). Its headers are "
	"<TightOS/API.h>, <TightOS/Forms/Forms.h> and so on, C:\\Apps\\VisualDev\\Development\\Examples has an example, and a normal main() with the C and C++ library works too.\n"
	"- The graphical interface consists of forms (windows). Read them with read_form, which is faster and more exact than screenshot. Click by text where you can.\n"
	"- Source code: outline_file and read_section read a part of a large file. For C and C++, find_definition, find_references and list_symbols know what a name means, and "
	"check_file has the errors without a build. edit_files changes several places at once, all or none.\n"
	"- Something hangs: list_threads with stacks shows where. Something crashed: list_crashes. The kernel crashed: the system restarts, then read_kernel_log with "
	"log=previous.\n"
	"- Large or binary files: HTTP GET and PUT to /files/C:/Path/File on this server, for example with curl -T.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpSession *McpServer::NewSession(void)
{
	return new McpSession(this->bLog);
}

void McpServer::OnRefused(uint uIp)
{
	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(uIp, sIp);
	printf("%s was refused: it is not allowed, or there are too many connections.\n", sIp);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool McpSession::OnRequest(void)
{
	const char *sPath = this->Path();
	const bool bGet = strcmp(this->Method(), "GET") == 0 || this->IsHead();
	if(strnicmp(sPath, FILES_PATH, strlen(FILES_PATH)) == 0)
	{
		return this->AnswerFiles(sPath + strlen(FILES_PATH));
	}
	if(strcmp(sPath, "/mcp") == 0 || (strcmp(sPath, "/") == 0 && !bGet))
	{
		return (strcmp(this->Method(), "POST") == 0) ? this->AnswerCall() : this->SendError(405, "Allow: POST\r\n");
	}
	if(strcmp(sPath, "/") == 0)
	{
		return this->SendText(200, TEXT_TYPE, "McpServ of " OS_NAME " " OS_VERSION "\n\nPOST /mcp            The Model Context Protocol (Streamable HTTP)\n"
			"GET /files/C:/Path   A file, or what is in a directory\nPUT /files/C:/Path   Writes a file\n");
	}
	return this->SendError(404);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//JSON-RPC.

//The id of a request goes back as it came: 1 is not "1". The reader of JSON does not tell them apart, so this takes it from the text. It has to be JSON.
static bool FindId(const char *sJson, TextBuffer *pOut)
{
	uint uDepth = 0;
	bool bName = false;
	for(const char *pChar = sJson; *pChar; pChar++)
	{
		if(*pChar == '"')
		{
			const char *pStart = pChar++;
			while(*pChar && *pChar != '"')
			{
				pChar += (*pChar == '\\' && pChar[1]) ? 2 : 1;
			}
			if(!*pChar)
			{
				return false;
			}
			if(!bName || uDepth != 1 || pChar - pStart != 3 || strncmp(pStart, "\"id\"", 4) != 0)
			{
				bName = false;
				continue;
			}
			pChar++;
			while(IsSpace(*pChar) || *pChar == ':')
			{
				pChar++;
			}
			const char *pValue = pChar;
			if(*pChar == '"')
			{
				pChar++;
				while(*pChar && *pChar != '"')
				{
					pChar += (*pChar == '\\' && pChar[1]) ? 2 : 1;
				}
				pChar += *pChar ? 1 : 0;
			}
			else{
				while(*pChar && *pChar != ',' && *pChar != '}' && !IsSpace(*pChar))
				{
					pChar++;
				}
			}
			pOut->Add(pValue, (uint)(pChar - pValue));
			return pOut->Length() > 0;
		}
		if(*pChar == '{' || *pChar == '[')
		{
			uDepth++;
			bName = *pChar == '{';
		}
		else if(*pChar == '}' || *pChar == ']')
		{
			uDepth--;
		}
		else if(*pChar == ',')
		{
			bName = true;
		}
	}
	return false;
}

static void AddError(JsonWriter *pJson, int iCode, const char *sText)
{
	pJson->BeginObject("error");
	pJson->AddNumber("code", iCode);
	pJson->AddUTF8("message", sText, strlen(sText));
	pJson->EndObject();
}

static void BeginAnswer(JsonWriter *pJson, const char *sId)
{
	pJson->BeginObject();
	pJson->AddText("jsonrpc", "2.0");
	pJson->AddRaw("id", sId);
}

bool McpSession::AnswerCall(void)
{
	uint uLength = 0, uStatus = 0;
	char *sJson = this->ReadAll(MAX_REQUEST, &uLength, &uStatus);
	if(!sJson)
	{
		return this->SendError(uStatus);
	}
	DataDocument Request;
	TextBuffer Out;
	if(!Request.Parse(sJson, uLength, DATA_FORMAT_JSON) || Request.Root()->Kind() != DATA_OBJECT)
	{
		//Lists of requests are not in the protocol any more.
		JsonWriter Json(&Out);
		BeginAnswer(&Json, "null");
		AddError(&Json, Request.Root() ? RPC_REQUEST : RPC_PARSE, Request.Root() ? "The request must be one JSON object." : "This is not JSON.");
		Json.EndObject();
		free(sJson);
		return this->Send(400, JSON_TYPE, Out.Text(), Out.Length());
	}
	this->Handle(Request.Root(), sJson, &Out);
	free(sJson);
	if(!Out.Length())
	{
		return this->Send(202, NULL, NULL, 0);
	}
	return this->Send(200, JSON_TYPE, Out.Text(), Out.Length());
}

//Leaves pOut empty for a notification, and for an answer of the client.
void McpSession::Handle(const DataNode *pRequest, const char *sJson, TextBuffer *pOut)
{
	const DataNode *pMethod = pRequest->Child("method");
	const DataNode *pParameters = pRequest->Child("params");
	const char *sMethod = (pMethod && pMethod->Text()) ? pMethod->Text() : "";
	TextBuffer Id;
	if(!FindId(sJson, &Id) || !pMethod)
	{
		return;
	}
	TextBuffer Error;
	JsonWriter Json(pOut);
	BeginAnswer(&Json, Id.Text());
	if(strcmp(sMethod, "initialize") == 0)
	{
		this->Initialize(pParameters, &Json);
	}
	else if(strcmp(sMethod, "tools/list") == 0)
	{
		this->ListTools(&Json);
	}
	else if(strcmp(sMethod, "tools/call") == 0)
	{
		if(!this->CallTool(pParameters, &Json, &Error))
		{
			AddError(&Json, RPC_PARAMETERS, Error.Text());
		}
	}
	else if(strcmp(sMethod, "ping") == 0)
	{
		Json.BeginObject("result");
		Json.EndObject();
	}
	else{
		AddError(&Json, RPC_METHOD, "McpServ only has tools.");
	}
	Json.EndObject();
}

void McpSession::Initialize(const DataNode *pParameters, JsonWriter *pJson)
{
	const DataNode *pVersion = pParameters ? pParameters->Child("protocolVersion") : NULL;
	const char *sVersion = gVersions[0];
	for(uint uVersion = 0; pVersion && pVersion->Text() && uVersion < sizeof(gVersions) / sizeof(gVersions[0]); uVersion++)
	{
		sVersion = (strcmp(pVersion->Text(), gVersions[uVersion]) == 0) ? gVersions[uVersion] : sVersion;
	}
	pJson->BeginObject("result");
	pJson->AddText("protocolVersion", sVersion);
	pJson->BeginObject("capabilities");
	pJson->BeginObject("tools");
	pJson->EndObject();
	pJson->EndObject();
	pJson->BeginObject("serverInfo");
	pJson->AddText("name", "tightos");
	pJson->AddText("title", OS_NAME);
	pJson->AddText("version", OS_VERSION);
	pJson->EndObject();
	pJson->AddText("instructions", gInstructions);
	pJson->EndObject();
	if(this->bLog)
	{
		const char *sClient = NULL;
		const DataNode *pClient = pParameters ? pParameters->Find("clientInfo.name") : NULL;
		sClient = pClient ? pClient->Text() : NULL;
		printf("%s: %s has connected.\n", this->Peer(), sClient ? sClient : "a client");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Tools.

//sName: what has this schema.
static void AddSchema(const char *sName, const TOOLPARAMETER *pParameters, JsonWriter *pJson)
{
	pJson->BeginObject(sName);
	pJson->AddText("type", "object");
	pJson->BeginObject("properties");
	bool bRequired = false;
	for(const TOOLPARAMETER *pParameter = pParameters; pParameter->sName; pParameter++)
	{
		static const char * const gTypes[] = { "string", "integer", "boolean", "array", "array" };
		pJson->BeginObject(pParameter->sName);
		pJson->AddText("type", gTypes[pParameter->eType]);
		if(pParameter->eType == PARAMETER_TEXTS)
		{
			pJson->BeginObject("items");
			pJson->AddText("type", "string");
			pJson->EndObject();
		}
		if(pParameter->eType == PARAMETER_ITEMS)
		{
			AddSchema("items", pParameter->pFields, pJson);
		}
		pJson->AddText("description", pParameter->sDescription);
		if(pParameter->sChoices)
		{
			pJson->BeginList("enum");
			for(const char *sChoice = pParameter->sChoices; *sChoice; )
			{
				uint uLength = 0;
				while(sChoice[uLength] && sChoice[uLength] != '|')
				{
					uLength++;
				}
				pJson->AddUTF8(NULL, sChoice, uLength);
				sChoice += uLength + (sChoice[uLength] ? 1 : 0);
			}
			pJson->EndList();
		}
		pJson->EndObject();
		bRequired = bRequired || pParameter->bRequired;
	}
	pJson->EndObject();
	if(bRequired)
	{
		pJson->BeginList("required");
		for(const TOOLPARAMETER *pParameter = pParameters; pParameter->sName; pParameter++)
		{
			if(pParameter->bRequired)
			{
				pJson->AddText(NULL, pParameter->sName);
			}
		}
		pJson->EndList();
	}
	pJson->AddBool("additionalProperties", false);
	pJson->EndObject();
}

void McpSession::ListTools(JsonWriter *pJson)
{
	pJson->BeginObject("result");
	pJson->BeginList("tools");
	for(uint uList = 0; uList < LIST_COUNT; uList++)
	{
		for(uint uTool = 0; uTool < gLists[uList]->uCount; uTool++)
		{
			const TOOL *pTool = &gLists[uList]->pTools[uTool];
			pJson->BeginObject();
			pJson->AddText("name", pTool->sName);
			pJson->AddText("description", pTool->sDescription);
			AddSchema("inputSchema", pTool->pParameters, pJson);
			pJson->BeginObject("annotations");
			pJson->AddBool("readOnlyHint", (pTool->uFlags & TOOL_READS) != 0);
			if(!(pTool->uFlags & TOOL_READS))
			{
				pJson->AddBool("destructiveHint", (pTool->uFlags & TOOL_DESTROYS) != 0);
			}
			pJson->AddBool("openWorldHint", false);
			pJson->EndObject();
			pJson->EndObject();
		}
	}
	pJson->EndList();
	pJson->EndObject();
}

static const TOOL *FindTool(const char *sName)
{
	for(uint uList = 0; uList < LIST_COUNT; uList++)
	{
		for(uint uTool = 0; uTool < gLists[uList]->uCount; uTool++)
		{
			if(strcmp(gLists[uList]->pTools[uTool].sName, sName) == 0)
			{
				return &gLists[uList]->pTools[uTool];
			}
		}
	}
	return NULL;
}

//The text, without its middle if it is too long: the start says what it is, and the end how it went.
static void AddAnswerText(JsonWriter *pJson, const TextBuffer &Answer)
{
	const char *pText = Answer.Text();
	const uint uLength = Answer.Length();
	if(uLength <= MAX_ANSWER)
	{
		pJson->AddUTF8("text", uLength ? pText : "Done.", uLength ? uLength : 5);
		return;
	}
	uint uStart = MAX_ANSWER / 3;
	uint uEnd = uLength - (MAX_ANSWER - uStart);
	while(uStart && (pText[uStart] & 0xC0) == 0x80)	//Not in the middle of a character.
	{
		uStart--;
	}
	while(uEnd < uLength && (pText[uEnd] & 0xC0) == 0x80)
	{
		uEnd++;
	}
	char sCut[100];
	snprintf(sCut, sizeof(sCut), "\n\n[... %u characters left out here: ask for less at a time ...]\n\n", uEnd - uStart);
	TextBuffer Cut;
	Cut.Add(pText, uStart);
	Cut.Add(sCut);
	Cut.Add(pText + uEnd, uLength - uEnd);
	pJson->AddUTF8("text", Cut.Text(), Cut.Length());
}

//False with pError if there is no such tool.
bool McpSession::CallTool(const DataNode *pParameters, JsonWriter *pJson, TextBuffer *pError)
{
	const DataNode *pName = pParameters ? pParameters->Child("name") : NULL;
	const DataNode *pArguments = pParameters ? pParameters->Child("arguments") : NULL;
	const TOOL *pTool = (pName && pName->Text()) ? FindTool(pName->Text()) : NULL;
	if(!pTool)
	{
		pError->Add("There is no tool with this name. tools/list has them.");
		return false;
	}
	const uint uStart = GetTickCount();
	ToolCall Call(pTool, (pArguments && pArguments->Kind() == DATA_OBJECT) ? pArguments : NULL);
	const bool bOK = Call.Check() && Call.Run();
	if(this->bLog)
	{
		printf("%s: %s%s, %u ms\n", this->Peer(), pTool->sName, bOK ? "" : " failed", GetTickCount() - uStart);
	}
	pJson->BeginObject("result");
	pJson->BeginList("content");
	if(Call.Picture())
	{
		char *sPicture = (char *)malloc(BASE64_SIZE(Call.PictureBytes()));
		if(sPicture)
		{
			ToBase64(Call.Picture(), Call.PictureBytes(), sPicture);
			pJson->BeginObject();
			pJson->AddText("type", "image");
			pJson->AddUTF8("data", sPicture, strlen(sPicture));
			pJson->AddText("mimeType", "image/png");
			pJson->EndObject();
			free(sPicture);
		}
	}
	pJson->BeginObject();
	pJson->AddText("type", "text");
	AddAnswerText(pJson, Call.Answer());
	pJson->EndObject();
	pJson->EndList();
	pJson->AddBool("isError", !bOK);
	pJson->EndObject();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files.

bool McpSession::AnswerFiles(const char *sPath)
{
	char sText[APPLICATION_MAX_PATH];
	char sFull[APPLICATION_MAX_PATH];
	TextBuffer Name;
	(void)HttpDecode(sPath, strlen(sPath), sText, sizeof(sText));
	Charset::ToText(&Name, sText);
	if(Name.Length() >= sizeof(sText))
	{
		return this->SendError(414);
	}
	strcpy(sText, Name.Text());
	for(char *pChar = sText; *pChar; pChar++)
	{
		*pChar = (*pChar == '/') ? '\\' : *pChar;
	}
	if(!isalpha(sText[0]) || sText[1] != ':' || !FullPath(sText, sFull))
	{
		return this->SendText(400, TEXT_TYPE, "The address must have a complete path: /files/C:/Path/File\n");
	}
	if(strcmp(this->Method(), "PUT") == 0)
	{
		return this->ReceiveFile(sFull);
	}
	if(strcmp(this->Method(), "GET") != 0 && !this->IsHead())
	{
		return this->SendError(405, "Allow: GET, HEAD, PUT\r\n");
	}
	File Source;
	if(Source.Open(sFull, FILE_READ | FILE_SHARED) || Source.Open(sFull, FILE_READ))
	{
		return this->SendFile(200, "application/octet-stream", &Source, Source.Size());
	}
	return this->SendDirectory(sFull);
}

bool McpSession::SendDirectory(const char *sPath)
{
	uint uPosition = 0, uCount;
	SYSFILEINFO Info[16];
	TextBuffer Out;
	while((uCount = FileSystem::ReadDirectory(sPath, &uPosition, Info, 16)) != 0 && uCount != FILE_ERROR)
	{
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			Out.Add(Info[uFile].sName);
			Out.Add((Info[uFile].uAttributes & FILEATTRIB_DIRECTORY) ? "/\n" : "\n");
		}
	}
	SYSFILEINFO Self;
	if(!Out.Length() && strlen(sPath) > 3 && !FileSystem::GetFileInfo(sPath, &Self))
	{
		return this->SendError(404);
	}
	return this->Send(200, TEXT_TYPE, Out.Text(), Out.Length());
}

//Makes the directory that the file is in, and those above it.
void MakeDirectories(const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	strcpy(sPath, sFile);
	for(char *pChar = sPath + 3; *pChar; pChar++)
	{
		if(*pChar == '\\')
		{
			*pChar = '\0';
			(void)FileSystem::CreateDirectory(sPath);
			*pChar = '\\';
		}
	}
}

bool McpSession::ReceiveFile(const char *sPath)
{
	char sTemporary[APPLICATION_MAX_PATH];
	MakeDirectories(sPath);
	File Target;
	byte *pBuffer = (byte *)malloc(COPY_SIZE);
	bool bOK = pBuffer && FileSystem::MakeTemporary(sPath, sTemporary) && Target.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	const char *sError = bOK ? NULL : FileSystem::LastErrorText();
	uint uBytes = 0;
	while(bOK && (uBytes = this->Read(pBuffer, COPY_SIZE)) != 0 && uBytes != HTTP_BODY_FAILED)
	{
		if(Target.Write(pBuffer, uBytes) != uBytes)
		{
			sError = FileSystem::LastErrorText();
			bOK = false;
		}
	}
	free(pBuffer);
	if(uBytes == HTTP_BODY_FAILED)
	{
		bOK = false;
	}
	Target.Close();
	if(bOK && !FileSystem::Replace(sTemporary, sPath))
	{
		sError = FileSystem::LastErrorText();
		bOK = false;
	}
	if(!bOK)
	{
		(void)FileSystem::DeleteFile(sTemporary);
		char sText[200];
		snprintf(sText, sizeof(sText), "%s\n", sError ? sError : "The file did not come completely.");
		return this->SendText(500, TEXT_TYPE, sText);
	}
	return this->Send(201, TEXT_TYPE, "Written.\n", 9);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
