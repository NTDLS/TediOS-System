////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_OUTLINE_H_
#define _MCPSERV_OUTLINE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Outline: what is in a source file or a document, by its text alone: classes and functions of C, C++ and similar languages, labels of assembly and batch
        files, headings of Markdown. No compiler reads it, so it works without a project, and with mistakes in the file. What macros make is not seen.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/BuildTools/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum OUTLINEKIND {
	OUTLINE_SCOPE = 0,		//A class, a struct, an enum or a namespace.
	OUTLINE_FUNCTION,
	OUTLINE_DECLARATION,	//A function without its body.
	OUTLINE_DATA,			//A table, or a macro with parameters.
	OUTLINE_LABEL,
	OUTLINE_HEADING
};

class OutlineItem {
public:
	OutlineItem(void) : eKind(OUTLINE_SCOPE), uDepth(0), uComment(0), uLine(0), uEnd(0) { }

	OUTLINEKIND eKind;
	String Name;			//With the class: "MainForm::OnHello".
	String Text;			//As it is in the file, in one line.
	uint uDepth;			//0 at the outside.
	uint uComment;			//The first line of the comment before it, or uLine.
	uint uLine;				//From 1.
	uint uEnd;				//Its last line.
};

class Outline {
public:
	bool Read(const char *sPath, const char *pText, uint uLength);	//False if it does not know this kind of file. The extension decides.
	const List<OutlineItem> &Items(void) const { return this->Found; }	//In the order of the file.
	uint Lines(void) const { return this->uLines; }

private:
	void ReadDocument(const char *pText, uint uLength);
	void ReadLabels(const char *pText, uint uLength, bool bBatch);

	List<OutlineItem> Found;
	uint uLines;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
