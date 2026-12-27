////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARY_CPP_
#define _LIBRARY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Library.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"

#include "Common/BuildTools/Files.h"
#include "Library.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BuildTarget::BuildTarget(const String &Line)
{
	const int iQuote = LastIndexOf(Line.Text(), '"');
	if(iQuote >= 2 && Line.Text()[0] == '"')
	{
		this->Directory = Files::Full(String(Line.Text() + 1, iQuote - 1).Text());
		String Word;
		for(const char *sChar = Line.Text() + iQuote + 1; ; sChar++)
		{
			if(*sChar && *sChar != ' ')
			{
				Word += *sChar;
				continue;
			}
			if(!Word.IsEmpty())
			{
				if(this->Name.IsEmpty())
				{
					this->Name = Word;
				}
				else{
					this->Libraries.Add(Word);
				}
				Word = String();
			}
			if(!*sChar)
			{
				break;
			}
		}
	}
	if(this->Name.IsEmpty())
	{
		FailBuild("This is not an application: %s", Line.Text());
	}
	bool bForms = false;
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		bForms = bForms || this->Libraries[uLibrary].IsSameName("Forms");
	}
	this->OutputDirectory = bForms ? String(APPS_DIRECTORY "\\") + this->Name : String(UTILITY_DIRECTORY);
}

String BuildTarget::SourceRoot(void) const
{
	const char *sText = this->Directory.Text();
	for(uint uEnd = this->Directory.Length(); uEnd > 0; uEnd--)
	{
		if(sText[uEnd - 1] == '\\' && Files::Name(this->Directory.Start(uEnd - 1)).IsSameName("Apps"))
		{
			const String Root = Files::Directory(this->Directory.Start(uEnd - 1));
			if(Files::Name(Root).IsSameName("Source"))
			{
				return Root;
			}
		}
	}
	FailBuild("%s is not in a directory Source\\Apps.", sText);
	return String();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
