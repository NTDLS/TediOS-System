////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_TOOLCALL_CPP_
#define _MCPSERV_TOOLCALL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ToolCall.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/VAList.H"

#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PRINT_SIZE	2048

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ParseNumber(const char *sText, ui64 *pOut)
{
	const bool bHex = sText[0] == '0' && ToLower(sText[1]) == 'x';
	const char *pStart = bHex ? sText + 2 : sText;
	const char *pChar = pStart;
	*pOut = 0;
	for(; bHex ? isxdigit(*pChar) : isdigit(*pChar); pChar++)
	{
		*pOut = *pOut * (bHex ? 16 : 10) + (isdigit(*pChar) ? *pChar - '0' : ToLower(*pChar) - 'a' + 10);
	}
	return !*pChar && pChar != pStart;
}

bool ContainsText(const char *sText, const char *sPart)
{
	const uint uPart = strlen(sPart);
	for(; *sText; sText++)
	{
		if(strnicmp(sText, sPart, uPart) == 0)
		{
			return true;
		}
	}
	return uPart == 0;
}

bool IsUTF8(const char *pText, uint uLength)
{
	const byte *pByte = (const byte *)pText;
	const byte *pEnd = pByte + uLength;
	while(pByte < pEnd)
	{
		const uint uMore = (*pByte < 0x80) ? 0 : (*pByte >= 0xC2 && *pByte < 0xE0) ? 1 : (*pByte >= 0xE0 && *pByte < 0xF0) ? 2 : (*pByte >= 0xF0 && *pByte < 0xF5) ? 3 : 4;
		if(uMore == 4 || (uint)(pEnd - pByte) <= uMore)
		{
			return false;
		}
		for(uint uNext = 1; uNext <= uMore; uNext++)
		{
			if((pByte[uNext] & 0xC0) != 0x80)
			{
				return false;
			}
		}
		pByte += uMore + 1;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolCall::ToolCall(const TOOL *pTool, const DataNode *pArguments)
{
	this->pTool = pTool;
	this->pArguments = pArguments;
	this->pPicture = NULL;
	this->uPicture = 0;
}

ToolCall::~ToolCall(void)
{
	for(uint uText = 0; uText < this->Converted.Count(); uText++)
	{
		free(this->Converted[uText]);
	}
	free(this->pPicture);
}

static bool IsChoice(const char *sChoices, const char *sText)
{
	const uint uLength = strlen(sText);
	while(*sChoices)
	{
		uint uChoice = 0;
		while(sChoices[uChoice] && sChoices[uChoice] != '|')
		{
			uChoice++;
		}
		if(uChoice == uLength && strncmp(sChoices, sText, uLength) == 0)
		{
			return true;
		}
		sChoices += uChoice + (sChoices[uChoice] ? 1 : 0);
	}
	return false;
}

static bool IsBool(const char *sText)
{
	return strcmp(sText, "true") == 0 || strcmp(sText, "false") == 0;
}

//A model that guesses the name of an argument hears about it, instead of getting an answer to something else.
bool ToolCall::Check(void)
{
	return this->CheckValues(this->pArguments, this->pTool->pParameters);
}

//Also for each object of a list. pValues can be NULL.
bool ToolCall::CheckValues(const DataNode *pValues, const TOOLPARAMETER *pParameters)
{
	for(const DataNode *pArgument = pValues ? pValues->First() : NULL; pArgument; pArgument = pArgument->Next())
	{
		const TOOLPARAMETER *pParameter = pParameters;
		while(pParameter->sName && strcmp(pParameter->sName, pArgument->Name()) != 0)
		{
			pParameter++;
		}
		if(!pParameter->sName)
		{
			(void)this->Fail("%s has no argument \"%s\". It has:", this->pTool->sName, pArgument->Name());
			for(pParameter = pParameters; pParameter->sName; pParameter++)
			{
				this->Print(" %s", pParameter->sName);
			}
			return false;
		}
		const char *sText = pArgument->Text();
		ui64 uNumber;
		if(pArgument->Kind() == DATA_VALUE && !sText)
		{
			continue;	//null is the same as not there.
		}
		const bool bList = pParameter->eType == PARAMETER_TEXTS || pParameter->eType == PARAMETER_ITEMS;
		if(bList != (pArgument->Kind() == DATA_LIST) || pArgument->Kind() == DATA_OBJECT)
		{
			return this->Fail("The argument \"%s\" must be a %s.", pParameter->sName, (pParameter->eType == PARAMETER_ITEMS) ? "list of objects" : bList ? "list of texts" : "single value");
		}
		for(const DataNode *pItem = bList ? pArgument->First() : NULL; pItem; pItem = pItem->Next())
		{
			if((pItem->Kind() == DATA_OBJECT) != (pParameter->eType == PARAMETER_ITEMS) || pItem->Kind() == DATA_LIST)
			{
				return this->Fail("What is in \"%s\" must be %s.", pParameter->sName, (pParameter->eType == PARAMETER_ITEMS) ? "objects" : "texts");
			}
			if(pParameter->eType == PARAMETER_ITEMS && !this->CheckValues(pItem, pParameter->pFields))
			{
				return false;
			}
		}
		if(pParameter->eType == PARAMETER_NUMBER && !ParseNumber((*sText == '-') ? sText + 1 : sText, &uNumber))
		{
			return this->Fail("The argument \"%s\" must be a whole number.", pParameter->sName);
		}
		if(pParameter->eType == PARAMETER_BOOL && !IsBool(sText))
		{
			return this->Fail("The argument \"%s\" must be true or false.", pParameter->sName);
		}
		if(pParameter->sChoices && !IsChoice(pParameter->sChoices, sText))
		{
			return this->Fail("The argument \"%s\" must be one of: %s", pParameter->sName, pParameter->sChoices);
		}
	}
	for(const TOOLPARAMETER *pParameter = pParameters; pParameter->sName; pParameter++)
	{
		const DataNode *pValue = pValues ? pValues->Child(pParameter->sName) : NULL;
		if(pParameter->bRequired && (!pValue || (pValue->Kind() == DATA_VALUE && !pValue->Text())))
		{
			return this->Fail("%s needs the argument \"%s\": %s", this->pTool->sName, pParameter->sName, pParameter->sDescription);
		}
	}
	return true;
}

bool ToolCall::Run(void)
{
	return this->pTool->pRun(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Arguments.

const DataNode *ToolCall::Find(const char *sName) const
{
	const DataNode *pNode = this->pArguments ? this->pArguments->Child(sName) : NULL;
	return (pNode && pNode->Kind() == DATA_VALUE && !pNode->Text()) ? NULL : pNode;
}

bool ToolCall::Has(const char *sName) const
{
	return this->Find(sName) != NULL;
}

const char *ToolCall::Text(const char *sName, const char *sDefault) const
{
	const DataNode *pNode = this->Find(sName);
	return (pNode && pNode->Text()) ? pNode->Text() : sDefault;
}

const char *ToolCall::CleanText(const char *sName, const char *sDefault)
{
	const DataNode *pNode = this->Find(sName);
	return (pNode && pNode->Text()) ? this->ToText(pNode->Text()) : sDefault;
}

//Without what is not UTF-8. As long as the call.
const char *ToolCall::ToText(const char *pText)
{
	TextBuffer Text;
	const char *pEnd = pText + strlen(pText);
	while(pText < pEnd)
	{
		const uint uCode = Charset::NextUTF8(&pText, pEnd);
		if(uCode == '\n' || uCode == '\t' || uCode == '\r')
		{
			Text.Add((char)uCode);
		}
		else{
			Charset::AddText(&Text, uCode);
		}
	}
	char *sText = Text.Take();
	if(!sText)
	{
		return "";
	}
	this->Converted.Add(sText);
	return sText;
}

int ToolCall::Number(const char *sName, int iDefault) const
{
	const char *sText = this->Text(sName, NULL);
	ui64 uNumber;
	if(!sText || !ParseNumber((*sText == '-') ? sText + 1 : sText, &uNumber))
	{
		return iDefault;
	}
	uNumber = (uNumber > 0x7FFFFFFF) ? 0x7FFFFFFF : uNumber;
	return (*sText == '-') ? -(int)uNumber : (int)uNumber;
}

bool ToolCall::Bool(const char *sName, bool bDefault) const
{
	return strcmp(this->Text(sName, bDefault ? "true" : "false"), "true") == 0;
}

const char *FieldText(const DataNode *pItem, const char *sName)
{
	const DataNode *pValue = pItem->Child(sName);
	return (pValue && pValue->Text()) ? pValue->Text() : "";
}

const DataNode *ToolCall::List(const char *sName) const
{
	return this->Find(sName);
}

bool ToolCall::Path(const char *sName, char *sOut)
{
	return this->ToPath(this->Text(sName), sName, sOut);
}

bool ToolCall::ToPath(const char *sText, const char *sName, char *sOut)
{
	sText = this->ToText(sText);
	char sPath[APPLICATION_MAX_PATH];
	if(strlen(sText) >= sizeof(sPath))
	{
		return this->Fail("The path in \"%s\" is too long.", sName);
	}
	strcpy(sPath, sText);
	for(char *pChar = sPath; *pChar; pChar++)
	{
		*pChar = (*pChar == '/') ? '\\' : *pChar;
	}
	if(!isalpha(sPath[0]) || sPath[1] != ':' || !FullPath(sPath, sOut))
	{
		return this->Fail("\"%s\" must be a complete path, like C:\\Projects\\Hello.cpp.", sName);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The answer.

void ToolCall::Print(const char *sFormat, ...)
{
	char sText[PRINT_SIZE];
	va_list args;
	va_start(args, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, args);
	va_end(args);
	this->AddText(sText);
}

bool ToolCall::Fail(const char *sFormat, ...)
{
	char sText[PRINT_SIZE];
	va_list args;
	va_start(args, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, args);
	va_end(args);
	this->AddText(sText);
	return false;
}

void ToolCall::AddText(const char *sText)
{
	this->Out.Add(sText);
}

void ToolCall::AddUTF8(const char *pText, uint uLength)
{
	this->Out.Add(pText, uLength);
}

void ToolCall::AddOutput(const char *pText, uint uLength)
{
	if(IsUTF8(pText, uLength))
	{
		this->Out.Add(pText, uLength);
		return;
	}
	TextBuffer Copy;	//With a null at the end.
	Copy.Add(pText, uLength);
	Charset::ToText(&this->Out, Copy.Text());
}

void ToolCall::SetPicture(byte *pData, uint uBytes)
{
	free(this->pPicture);
	this->pPicture = pData;
	this->uPicture = uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
