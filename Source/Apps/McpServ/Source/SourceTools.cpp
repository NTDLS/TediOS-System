////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_SOURCETOOLS_CPP_
#define _MCPSERV_SOURCETOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools for source files and documents, by their text: what is in one, and a part of it by its name.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "Outline.h"
#include "TextFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SECTIONS		8		//Functions with the same name that are all displayed.
#define MAX_NAMES			30		//When nothing has the name.
#define NO_RANK				99

//False after Fail().
static bool ReadOutline(ToolCall *pCall, char *sPath, TextFile *pSource, Outline *pOutline)
{
	if(!pCall->Path("path", sPath) || !pSource->Load(pCall, sPath))
	{
		return false;
	}
	if(!pOutline->Read(sPath, pSource->Text(), pSource->Length()))
	{
		return pCall->Fail("This works for C, C++, C#, Java, assembly, batch files and Markdown. Use read_file or search_files for %s.", sPath);
	}
	if(!pOutline->Items().Count())
	{
		return pCall->Fail("%s has %u lines, but no classes, functions or headings. Use read_file.", sPath, pOutline->Lines());
	}
	return true;
}

static void PrintItem(ToolCall *pCall, const OutlineItem &Item)
{
	char sLines[32];
	snprintf(sLines, sizeof(sLines), (Item.uEnd > Item.uLine) ? "%u-%u" : "%u", Item.uLine, Item.uEnd);
	pCall->Print("%-10s ", sLines);
	for(uint uDepth = 0; uDepth < Item.uDepth; uDepth++)
	{
		pCall->Print("  ");
	}
	pCall->AddUTF8(Item.Text.Text(), Item.Text.Length());
	pCall->Print("\n");
}

static bool OutlineOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	TextFile Source;
	Outline All;
	if(!ReadOutline(pCall, sPath, &Source, &All))
	{
		return false;
	}
	pCall->Print("%s, %u lines:\n", sPath, All.Lines());
	for(uint uItem = 0; uItem < All.Items().Count(); uItem++)
	{
		PrintItem(pCall, All.Items()[uItem]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//How well a name fits, 0 is the best: the same, the same behind the class, the start, a part of it.
static uint Rank(const OutlineItem &Item, const String &Wanted)
{
	const String &Name = Item.Name;
	if(Name.Is(Wanted.Text()))
	{
		return 0;
	}
	if(Name.IsSameName(Wanted.Text()))
	{
		return 1;
	}
	if(Name.Length() > Wanted.Length() + 2 && Name.From(Name.Length() - Wanted.Length()).IsSameName(Wanted.Text())
		&& Name.Text()[Name.Length() - Wanted.Length() - 1] == ':')
	{
		return 2;
	}
	if(strnicmp(Name.Text(), Wanted.Text(), Wanted.Length()) == 0)
	{
		return 3;
	}
	return ContainsText(Name.Text(), Wanted.Text()) ? 4 : NO_RANK;
}

//Lines from 1.
static void PrintLines(ToolCall *pCall, const TextFile &Source, uint uFirst, uint uLast, bool bNumbers)
{
	const char *pLine = Source.Text(), *pFileEnd = Source.Text() + Source.Length();
	for(uint uLine = 1; pLine < pFileEnd && uLine <= uLast; uLine++)
	{
		const char *pEnd = pLine;
		while(pEnd < pFileEnd && *pEnd != '\n')
		{
			pEnd++;
		}
		if(uLine >= uFirst)
		{
			if(bNumbers)
			{
				pCall->Print("%5u  ", uLine);
			}
			pCall->AddUTF8(pLine, (uint)(pEnd - pLine) - ((pEnd > pLine && pEnd[-1] == '\r') ? 1 : 0));
			pCall->AddUTF8("\n", 1);
		}
		pLine = pEnd + 1;
	}
}

static bool ReadSection(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	TextFile Source;
	Outline All;
	if(!ReadOutline(pCall, sPath, &Source, &All))
	{
		return false;
	}
	//"## The settings" and "OnHello()" are fine too.
	const char *sName = pCall->Text("name");
	while(*sName == '#' || *sName == ' ')
	{
		sName++;
	}
	String Wanted(sName);
	if(Wanted.Length() > 2 && Wanted.From(Wanted.Length() - 2).Is("()"))
	{
		Wanted = Wanted.Start(Wanted.Length() - 2);
	}
	if(Wanted.IsEmpty())
	{
		return pCall->Fail("name is empty. outline_file has the names.");
	}
	uint uBest = NO_RANK;
	bool bBody = false;		//One of the best has more than its declaration.
	for(uint uItem = 0; uItem < All.Items().Count(); uItem++)
	{
		const OutlineItem &Item = All.Items()[uItem];
		const uint uRank = Rank(Item, Wanted);
		if(uRank == NO_RANK || uRank > uBest)
		{
			continue;
		}
		bBody = (uRank == uBest && bBody) || Item.eKind != OUTLINE_DECLARATION;
		uBest = uRank;
	}
	uint uFits = 0;
	for(uint uItem = 0; uItem < All.Items().Count() && uBest != NO_RANK; uItem++)
	{
		const OutlineItem &Item = All.Items()[uItem];
		uFits += (Rank(Item, Wanted) == uBest && (!bBody || Item.eKind != OUTLINE_DECLARATION)) ? 1 : 0;
	}
	//Those with the whole name are all displayed. Of a part of a name, only one that is alone.
	const bool bShow = uFits && uFits <= ((uBest <= 2) ? MAX_SECTIONS : 1);
	if(!bShow)
	{
		pCall->AddUTF8(Wanted.Text(), Wanted.Length());
		if(uFits)
		{
			pCall->Print(" fits to %u names in %s. Which one?\n", uFits, sPath);
		}
		else{
			pCall->Print(" is not in %s. It has:\n", sPath);
		}
	}
	uint uPrinted = 0;
	for(uint uItem = 0; uItem < All.Items().Count(); uItem++)
	{
		const OutlineItem &Item = All.Items()[uItem];
		if(uFits && (Rank(Item, Wanted) != uBest || (bBody && Item.eKind == OUTLINE_DECLARATION)))
		{
			continue;
		}
		if(bShow)
		{
			pCall->Print("%s[%s, lines %u to %u]\n", uPrinted ? "\n" : "", sPath, Item.uComment, Item.uEnd);
			PrintLines(pCall, Source, Item.uComment, Item.uEnd, pCall->Bool("line_numbers"));
		}
		else if(uPrinted < MAX_NAMES)
		{
			PrintItem(pCall, Item);
		}
		uPrinted++;
	}
	if(!bShow && uPrinted > MAX_NAMES)
	{
		pCall->Print("[and %u more: outline_file has all of them]", uPrinted - MAX_NAMES);
	}
	if(bShow)
	{
		TextFile::Remember(sPath, Source.Text(), Source.Length());
	}
	return bShow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL, NULL }
#define PATH_PARAMETER		{ "path", PARAMETER_TEXT, true, "Complete, like C:\\Projects\\Main.cpp.", NULL, NULL }

static const TOOLPARAMETER gOutlineParameters[] = { PATH_PARAMETER, END };

static const TOOLPARAMETER gSectionParameters[] = { PATH_PARAMETER,
	{ "name", PARAMETER_TEXT, true, "Like MainForm::OnHello, OnHello, or the text of a heading.", NULL, NULL },
	{ "line_numbers", PARAMETER_BOOL, false, "Put the number before each line. Default false.", NULL, NULL }, END };

static const TOOL gTools[] = {
	{ "outline_file", TOOL_READS, "The classes and functions of a source file (C, C++, C#, Java), the labels of an assembly or batch file, or the headings of a .md file, with their "
		"lines. Use it before reading a large file.", gOutlineParameters, OutlineOne },
	{ "read_section", TOOL_READS, "Reads one function, class or chapter of a file by its name, with the comment before it. A chapter has those below it.", gSectionParameters, ReadSection }
};

extern const TOOLLIST gSourceTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
