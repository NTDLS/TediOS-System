////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_TEXTFILE_H_
#define _MCPSERV_TEXTFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextFile: a text file that a tool works on, as it is on the disk. And what the client has seen of the files: so write_file does not replace what somebody
        else has changed since then.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TextFile {
public:
	TextFile(void);
	~TextFile(void);

	bool Load(ToolCall *pCall, const char *sPath);		//False after Fail(), also when it is no text.

	const char *Text(void) const { return this->pText; }	//With a null after it.
	uint Length(void) const { return this->uLength; }
	bool HasReturns(void) const;						//Its lines end with CRLF. The first one decides.

	//The old file stays until the new one is complete. False after Fail().
	static bool Save(ToolCall *pCall, const char *sPath, const char *pText, uint uLength);
	static bool IsBinary(const char *pText, uint uLength);

	//Each line end as "\r\n" with bReturns, otherwise as "\n".
	static void AddWithEnds(TextBuffer *pOut, const char *sText, bool bReturns);

	//The client knows this text of the file. Forget(): it does not know it any more.
	static void Remember(const char *sPath, const char *pText, uint uLength);
	static void Forget(const char *sPath);
	static bool IsOther(const char *sPath, const char *pText, uint uLength);	//Than what it knows. False if it knows none.

private:
	TextFile(const TextFile &);
	TextFile &operator=(const TextFile &);

	char *pText;
	uint uLength;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
