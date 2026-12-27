////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_JSONWRITER_CPP_
#define _TEXT_JSONWRITER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See JsonWriter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"

#include "JsonWriter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

JsonWriter::JsonWriter(TextBuffer *pOut)
{
	this->pOut = pOut;
	this->bFirst = true;
}

//The comma after the one before, and the name.
void JsonWriter::Start(const char *sName)
{
	if(!this->bFirst)
	{
		this->pOut->Add(',');
	}
	this->bFirst = false;
	if(sName)
	{
		this->AddQuoted(sName, strlen(sName));
		this->pOut->Add(':');
	}
}

void JsonWriter::BeginObject(const char *sName)
{
	this->Start(sName);
	this->pOut->Add('{');
	this->bFirst = true;
}

void JsonWriter::EndObject(void)
{
	this->pOut->Add('}');
	this->bFirst = false;
}

void JsonWriter::BeginList(const char *sName)
{
	this->Start(sName);
	this->pOut->Add('[');
	this->bFirst = true;
}

void JsonWriter::EndList(void)
{
	this->pOut->Add(']');
	this->bFirst = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void JsonWriter::AddQuoted(const char *pText, uint uLength)
{
	const char *pEnd = pText + uLength;
	this->pOut->Reserve(uLength + 2);
	this->pOut->Add('"');
	while(pText < pEnd)
	{
		const byte uByte = (byte)*pText;
		char sCode[8];
		if(uByte >= 0x80)
		{
			Charset::AddUTF8(this->pOut, Charset::NextUTF8(&pText, pEnd));
			continue;
		}
		pText++;
		switch(uByte)
		{
			case '"': this->pOut->Add("\\\""); break;
			case '\\': this->pOut->Add("\\\\"); break;
			case '\n': this->pOut->Add("\\n"); break;
			case '\r': this->pOut->Add("\\r"); break;
			case '\t': this->pOut->Add("\\t"); break;
			default:
				if(uByte < ' ')
				{
					snprintf(sCode, sizeof(sCode), "\\u%04x", uByte);
					this->pOut->Add(sCode);
				}
				else{
					this->pOut->Add((char)uByte);
				}
				break;
		}
	}
	this->pOut->Add('"');
}

void JsonWriter::AddText(const char *sName, const char *sText)
{
	if(!sText)
	{
		this->AddRaw(sName, "null");
		return;
	}
	TextBuffer Converted;
	Charset::FontToUTF8(&Converted, sText);
	this->AddUTF8(sName, Converted.Text(), Converted.Length());
}

void JsonWriter::AddUTF8(const char *sName, const char *pText, uint uLength)
{
	this->Start(sName);
	this->AddQuoted(pText, uLength);
}

void JsonWriter::AddNumber(const char *sName, si64 iValue)
{
	char sNumber[24];
	snprintf(sNumber, sizeof(sNumber), "%lld", iValue);
	this->AddRaw(sName, sNumber);
}

void JsonWriter::AddBool(const char *sName, bool bValue)
{
	this->AddRaw(sName, bValue ? "true" : "false");
}

void JsonWriter::AddRaw(const char *sName, const char *sJson)
{
	this->Start(sName);
	this->pOut->Add(sJson);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
