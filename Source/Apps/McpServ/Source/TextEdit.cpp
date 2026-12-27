////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_TEXTEDIT_CPP_
#define _MCPSERV_TEXTEDIT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextEdit, see TextEdit.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "TextEdit.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_COMPARED		200u	//Characters of a line.
#define MAX_SHOWN			30u		//Lines of the similar place.
#define MIN_SIMILAR			40		//Percent. With less it is another text.
#define SHORT_LINE			3u		//"}" and "{" are everywhere.
#define MAX_TAB				8

bool TextEdit::Line::IsSameText(const Line &Other) const
{
	const uint uText = this->uLength - this->uIndent;
	return uText == Other.uLength - Other.uIndent && strncmp(this->pStart + this->uIndent, Other.pStart + Other.uIndent, uText) == 0;
}

void TextEdit::Split(const char *pText, uint uLength, List<Line> *pOut)
{
	const char *pEnd = pText + uLength;
	for(;;)
	{
		Line New;
		New.pStart = pText;
		while(pText < pEnd && *pText != '\n')
		{
			pText++;
		}
		New.uLength = (uint)(pText - New.pStart);
		while(New.uLength && IsSpace(New.pStart[New.uLength - 1]))
		{
			New.uLength--;
		}
		while(New.uIndent < New.uLength && IsSpace(New.pStart[New.uIndent]))
		{
			New.uIndent++;
		}
		pOut->Add(New);
		if(pText >= pEnd)
		{
			return;
		}
		pText++;
	}
}

static uint LineOf(const char *pText, const char *pPlace)
{
	uint uLine = 1;
	for(; pText < pPlace; pText++)
	{
		uLine += (*pText == '\n') ? 1 : 0;
	}
	return uLine;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Another indentation.

//How the indentation of the old piece becomes that of the file.
typedef struct _tag_Indent_Rule {
	int iSpaces;			//That many spaces are one tab. 0: the start is exchanged.
	const char *pOld;		//The start in the old piece and in the file.
	uint uOld;
	const char *pNew;
	uint uNew;
} INDENTRULE;

//False if the rule says nothing about it.
static bool AddIndent(TextBuffer *pOut, const INDENTRULE &Rule, const char *pIndent, uint uIndent)
{
	if(!Rule.iSpaces)
	{
		if(uIndent < Rule.uOld || strncmp(pIndent, Rule.pOld, Rule.uOld) != 0)
		{
			return false;
		}
		pOut->Add(Rule.pNew, Rule.uNew);
		pOut->Add(pIndent + Rule.uOld, uIndent - Rule.uOld);
		return true;
	}
	for(uint uChar = 0; uChar < uIndent; uChar++)
	{
		if(pIndent[uChar] != ' ')
		{
			return false;
		}
	}
	for(uint uTab = 0; uTab < uIndent / Rule.iSpaces; uTab++)
	{
		pOut->Add('\t');
	}
	return uIndent % Rule.iSpaces == 0;
}

//*pPlaces: how many there are when it returns false.
bool TextEdit::ReplaceIndented(const List<Line> &FileLines, const char *pText, uint uLength, bool bReturns, const char *sOld, const char *sNew, TextBuffer *pOut,
	String *pDone, uint *pPlaces)
{
	List<Line> Old;
	Split(sOld, strlen(sOld), &Old);
	const bool bWithEnd = Old.Count() > 1 && !Old[Old.Count() - 1].uLength;	//The line end is a part of it.
	if(bWithEnd)
	{
		Old.Remove(Old.Count() - 1);
	}
	uint uFirst = 0;		//The first line that is not empty.
	while(uFirst < Old.Count() && Old[uFirst].IsBlank())
	{
		uFirst++;
	}
	*pPlaces = 0;
	if(uFirst == Old.Count())
	{
		return false;
	}
	uint uPlace = 0;
	for(uint uStart = 0; uStart + Old.Count() <= FileLines.Count(); uStart++)
	{
		uint uSame = 0;
		while(uSame < Old.Count() && FileLines[uStart + uSame].IsSameText(Old[uSame]))
		{
			uSame++;
		}
		if(uSame == Old.Count())
		{
			uPlace = uStart;
			(*pPlaces)++;
		}
	}
	if(*pPlaces != 1)
	{
		return false;
	}

	//The rule must be right for all lines of the old piece, and possible for all of the new one.
	TextBuffer New;
	bool bFound = false;
	for(int iSpaces = 0; iSpaces <= MAX_TAB && !bFound; iSpaces++)
	{
		INDENTRULE Rule;
		Rule.iSpaces = iSpaces;
		Rule.pOld = Old[uFirst].pStart;
		Rule.uOld = Old[uFirst].uIndent;
		Rule.pNew = FileLines[uPlace + uFirst].pStart;
		Rule.uNew = FileLines[uPlace + uFirst].uIndent;
		bFound = true;
		for(uint uLine = uFirst; uLine < Old.Count() && bFound; uLine++)
		{
			const Line &There = FileLines[uPlace + uLine];
			TextBuffer Indent;
			bFound = Old[uLine].IsBlank() || (AddIndent(&Indent, Rule, Old[uLine].pStart, Old[uLine].uIndent) && Indent.Length() == There.uIndent
				&& strncmp(Indent.Text(), There.pStart, There.uIndent) == 0);
		}
		New.Clear();
		for(const char *sLine = sNew; *sLine && bFound; )
		{
			uint uIndent = 0;
			while(sLine[uIndent] == ' ' || sLine[uIndent] == '\t')
			{
				uIndent++;
			}
			const int iEnd = IndexOf(sLine, '\n');
			const uint uBytes = (iEnd < 0) ? strlen(sLine) : (uint)iEnd + 1;
			const bool bBlank = !sLine[uIndent] || sLine[uIndent] == '\r' || sLine[uIndent] == '\n';
			bFound = bBlank || AddIndent(&New, Rule, sLine, uIndent);
			New.Add(sLine + uIndent, uBytes - uIndent);
			sLine += uBytes;
		}
	}
	if(!bFound)
	{
		return false;
	}
	const char *pStart = FileLines[uPlace].pStart;
	const char *pEnd = FileLines[uPlace + Old.Count() - 1].pStart;
	while(pEnd < pText + uLength && *pEnd != '\n')
	{
		pEnd++;
	}
	if(bWithEnd)
	{
		pEnd += (pEnd < pText + uLength) ? 1 : 0;
	}
	else if(bReturns && pEnd > pStart && pEnd[-1] == '\r')
	{
		pEnd--;
	}
	pOut->Add(pText, (uint)(pStart - pText));
	pOut->Add(New.Text(), New.Length());
	pOut->Add(pEnd, (uint)(pText + uLength - pEnd));
	char sDone[80];
	snprintf(sDone, sizeof(sDone), "line %u (old_text had another indentation, new_text got that of the file)", uPlace + 1);
	*pDone = sDone;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//When it is not there.

//Percent, by the characters that both have in the same order.
static int Similarity(const char *pFirst, uint uFirst, const char *pSecond, uint uSecond)
{
	uFirst = (uFirst < MAX_COMPARED) ? uFirst : MAX_COMPARED;
	uSecond = (uSecond < MAX_COMPARED) ? uSecond : MAX_COMPARED;
	if(!uFirst || !uSecond)
	{
		return 0;
	}
	ushort uBest[MAX_COMPARED + 1];		//Of the start of pFirst, with that many characters of pSecond.
	memset(uBest, 0, sizeof(uBest));
	for(uint uRow = 0; uRow < uFirst; uRow++)
	{
		ushort uDiagonal = 0;
		for(uint uColumn = 1; uColumn <= uSecond; uColumn++)
		{
			const ushort uAbove = uBest[uColumn];
			const ushort uBoth = (pFirst[uRow] == pSecond[uColumn - 1]) ? (ushort)(uDiagonal + 1) : 0;
			ushort uNew = (uAbove > uBest[uColumn - 1]) ? uAbove : uBest[uColumn - 1];
			uNew = (uBoth > uNew) ? uBoth : uNew;
			uBest[uColumn] = uNew;
			uDiagonal = uAbove;
		}
	}
	return (int)(uBest[uSecond] * 200 / (uFirst + uSecond));
}

//The place where most lines are the same. If no line is, the one that is most like the longest line of the old piece.
bool TextEdit::FailWithPlace(ToolCall *pCall, const char *sPath, const List<Line> &FileLines, const char *sOld)
{
	List<Line> Old;
	Split(sOld, strlen(sOld), &Old);
	uint uLongest = 0, uUseful = 0;
	for(uint uLine = 0; uLine < Old.Count(); uLine++)
	{
		const uint uText = Old[uLine].uLength - Old[uLine].uIndent;
		uLongest = (uText > Old[uLongest].uLength - Old[uLongest].uIndent) ? uLine : uLongest;
		uUseful += (uText >= SHORT_LINE) ? 1 : 0;
	}
	uint uBest = 0;
	int iPlace = -1;
	for(uint uStart = 0; uStart < FileLines.Count(); uStart++)
	{
		uint uSame = 0;
		for(uint uLine = 0; uLine < Old.Count() && uStart + uLine < FileLines.Count(); uLine++)
		{
			uSame += (Old[uLine].uLength - Old[uLine].uIndent >= SHORT_LINE && FileLines[uStart + uLine].IsSameText(Old[uLine])) ? 1 : 0;
		}
		if(uSame > uBest)
		{
			uBest = uSame;
			iPlace = (int)uStart;
		}
	}
	if(iPlace < 0 && uUseful)
	{
		int iMost = MIN_SIMILAR - 1;
		const Line &Wanted = Old[uLongest];
		for(uint uLine = 0; uLine < FileLines.Count(); uLine++)
		{
			const Line &There = FileLines[uLine];
			const int iSimilar = Similarity(There.pStart + There.uIndent, There.uLength - There.uIndent, Wanted.pStart + Wanted.uIndent, Wanted.uLength - Wanted.uIndent);
			if(iSimilar > iMost)
			{
				iMost = iSimilar;
				iPlace = (uLine > uLongest) ? (int)(uLine - uLongest) : 0;
			}
		}
	}
	if(iPlace < 0)
	{
		return pCall->Fail("old_text is not in %s, and nothing like it. Nothing was changed.", sPath);
	}
	uint uEnd = (uint)iPlace + Old.Count();
	uEnd = (uEnd > FileLines.Count()) ? FileLines.Count() : uEnd;
	uEnd = (uEnd > (uint)iPlace + MAX_SHOWN) ? (uint)iPlace + MAX_SHOWN : uEnd;
	pCall->Print("old_text is not in %s. Nothing was changed. This is the most similar place, with line numbers that are not in the file:\n", sPath);
	for(uint uLine = (uint)iPlace; uLine < uEnd; uLine++)
	{
		pCall->Print("%5u  ", uLine + 1);
		pCall->AddUTF8(FileLines[uLine].pStart, FileLines[uLine].uLength);
		pCall->AddUTF8("\n", 1);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextEdit::Replace(ToolCall *pCall, const char *sPath, const char *pText, uint uLength, bool bReturns, const char *sOld, const char *sNew, bool bAll,
	TextBuffer *pOut, String *pDone)
{
	TextBuffer Old, New;
	TextFile::AddWithEnds(&Old, sOld, bReturns);
	TextFile::AddWithEnds(&New, sNew, bReturns);
	if(!Old.Length())
	{
		return pCall->Fail("old_text is empty. write_file makes a new file or adds to one.");
	}
	uint uFound = 0, uFirstLine = 0, uSecond = 0;
	const char *pDonePart = pText;
	const char *pEnd = pText + uLength;
	for(const char *pPlace = pText; pPlace + Old.Length() <= pEnd; )
	{
		if(*pPlace != *Old.Text() || strncmp(pPlace, Old.Text(), Old.Length()) != 0)
		{
			pPlace++;
			continue;
		}
		uFound++;
		if(uFound <= 2)
		{
			(uFound == 1 ? uFirstLine : uSecond) = LineOf(pText, pPlace);
		}
		pOut->Add(pDonePart, (uint)(pPlace - pDonePart));
		pOut->Add(New.Text(), New.Length());
		pPlace += Old.Length();
		pDonePart = pPlace;
	}
	if(uFound > 1 && !bAll)
	{
		return pCall->Fail("old_text is %u times in %s, first in lines %u and %u. Nothing was changed: give more text around it, or replace_all.", uFound, sPath, uFirstLine, uSecond);
	}
	if(uFound)
	{
		pOut->Add(pDonePart, (uint)(pEnd - pDonePart));
		char sDone[60];
		snprintf(sDone, sizeof(sDone), (uFound == 1) ? "line %u" : "line %u and %u more places", uFirstLine, uFound - 1);
		*pDone = sDone;
		return true;
	}
	List<Line> FileLines;
	Split(pText, uLength, &FileLines);
	uint uPlaces;
	if(ReplaceIndented(FileLines, pText, uLength, bReturns, Old.Text(), New.Text(), pOut, pDone, &uPlaces))
	{
		return true;
	}
	pOut->Clear();
	return FailWithPlace(pCall, sPath, FileLines, Old.Text());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
