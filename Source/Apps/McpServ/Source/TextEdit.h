////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_TEXTEDIT_H_
#define _MCPSERV_TEXTEDIT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextEdit: replaces a piece of a text. For edit_file and edit_files.

    The old piece must be there as it is. If it only has another indentation, like spaces for tabs, it is still found when there is only one such place, and
        the new piece gets the indentation of the file. A piece that is only similar is never replaced: the client sees where it is, and decides.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "TextFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TextEdit {
public:
	//Adds the new text of the whole file to pOut, and says in pDone where it was, like "line 12". False after Fail(). sPath is only for that.
	static bool Replace(ToolCall *pCall, const char *sPath, const char *pText, uint uLength, bool bReturns, const char *sOld, const char *sNew, bool bAll,
		TextBuffer *pOut, String *pDone);

private:
	class Line {			//Without its end.
	public:
		Line(void) : pStart(NULL), uLength(0), uIndent(0) { }
		const char *pStart;
		uint uLength;		//Also without spaces at the end.
		uint uIndent;		//Its spaces and tabs.
		bool IsBlank(void) const { return this->uLength == this->uIndent; }
		bool IsSameText(const Line &Other) const;
	};

	static void Split(const char *pText, uint uLength, List<Line> *pOut);
	static bool ReplaceIndented(const List<Line> &FileLines, const char *pText, uint uLength, bool bReturns, const char *sOld, const char *sNew, TextBuffer *pOut,
		String *pDone, uint *pPlaces);
	static bool FailWithPlace(ToolCall *pCall, const char *sPath, const List<Line> &FileLines, const char *sOld);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
