////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_JSON_CPP_
#define _CODETOOLS_JSON_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Json.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "Json.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String Json::ToPath(const char *sText)
{
	String Path;
	for(; sText && *sText; sText++)
	{
		Path += (*sText == '/') ? '\\' : *sText;
	}
	return Path;
}

void Json::ReadList(const DataNode *pList, bool bPaths, List<String> *pOut)
{
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		if(pItem->Text() && pItem->Text()[0])
		{
			pOut->Add(bPaths ? ToPath(pItem->Text()) : String(pItem->Text()));
		}
	}
}

bool Json::Load(const char *sPath, const char *sWhat, DataDocument *pOut, String *pFullPath, String *pWhy)
{
	char sFull[APPLICATION_MAX_PATH];
	if(!FullPath(sPath, sFull))
	{
		*pWhy = String("The path of the ") + sWhat + " is too long: " + sPath;
		return false;
	}
	*pFullPath = sFull;
	if(pOut->Load(sFull, DATA_FORMAT_JSON))
	{
		return true;
	}
	char sReason[APPLICATION_MAX_PATH + 160];
	if(pOut->ErrorLine())
	{
		snprintf(sReason, sizeof(sReason), "%s, line %d: %s.", sFull, pOut->ErrorLine(), pOut->ErrorText());
	}
	else{
		snprintf(sReason, sizeof(sReason), "%s could not be opened: %s.", sFull, pOut->ErrorText());
	}
	*pWhy = sReason;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String Json::Quote(const String &Text, bool bPath)
{
	String Out("\"");
	for(const char *sText = Text.Text(); *sText; sText++)
	{
		const char cChar = (bPath && *sText == '\\') ? '/' : *sText;
		if(cChar == '"' || cChar == '\\')
		{
			Out += '\\';
			Out += cChar;
		}
		else if((byte)cChar < ' ')
		{
			char sCode[8];
			snprintf(sCode, sizeof(sCode), "\\u%04x", (byte)cChar);
			Out += sCode;
		}
		else{
			Out += cChar;
		}
	}
	Out += '"';
	return Out;
}

String Json::QuoteList(const List<String> &Texts, bool bPaths)
{
	String Out("[");
	for(uint uText = 0; uText < Texts.Count(); uText++)
	{
		Out += uText ? ", " : "";
		Out += Quote(Texts[uText], bPaths);
	}
	Out += "]";
	return Out;
}

bool Json::Save(const String &Path, const String &Text, String *pWhy)
{
	char sTemporary[APPLICATION_MAX_PATH] = "";
	File Output;
	bool bOK = FileSystem::MakeTemporary(Path.Text(), sTemporary) && Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(bOK)
	{
		bOK = Output.Write(Text.Text(), Text.Length()) == Text.Length();
		Output.Close();
		bOK = bOK && FileSystem::Replace(sTemporary, Path.Text());
	}
	if(!bOK)
	{
		*pWhy = Path + " could not be saved: " + FileSystem::LastErrorText() + ".";
		SYSFILEINFO Info;
		if(sTemporary[0] && FileSystem::GetFileInfo(Path.Text(), &Info))
		{
			(void)FileSystem::DeleteFile(sTemporary); //Not when the old file is gone: it is the only one then.
		}
	}
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
