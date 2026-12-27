////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_TOOLCALL_H_
#define _MCPSERV_TOOLCALL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    One call of a tool: its arguments, and the answer that the tool makes. And what describes a tool to the client.

    The answer is text for a language model: short, and without anything that it does not need. A tool that could not do its work says so with Fail(), with
        what to do about it.
    Text from the client is UTF-8. FontText() gives it as TediOS has it, in code page 437: for paths, names and forms.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/BuildTools/Strings.h"
#include "Common/Text/Text.h"
#include "Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum PARAMETERTYPE {
	PARAMETER_TEXT = 0,
	PARAMETER_NUMBER,		//A whole one.
	PARAMETER_BOOL,
	PARAMETER_TEXTS			//A list.
};

typedef struct _tag_Tool_Parameter {
	const char *sName;			//NULL after the last one.
	PARAMETERTYPE eType;
	bool bRequired;
	const char *sDescription;
	const char *sChoices;		//"left|right", or NULL.
} TOOLPARAMETER;

#define TOOL_READS		0x01	//It changes nothing.
#define TOOL_DESTROYS	0x02	//It can lose something.

class ToolCall;

typedef struct _tag_Tool {
	const char *sName;
	uint uFlags;				//TOOL_*
	const char *sDescription;
	const TOOLPARAMETER *pParameters;
	bool (*pRun)(ToolCall *pCall);	//False if it failed: use Fail().
} TOOL;

typedef struct _tag_Tool_List {
	const TOOL *pTools;
	uint uCount;
} TOOLLIST;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ToolCall {
public:
	ToolCall(const TOOL *pTool, const DataNode *pArguments);	//NULL if there are none.
	~ToolCall(void);

	bool Check(void);								//The arguments are those of the tool. Fail() was called if not.
	bool Run(void);

	bool Has(const char *sName) const;
	const char *Text(const char *sName, const char *sDefault = "") const;
	const char *FontText(const char *sName, const char *sDefault = "");	//As long as the call.
	int Number(const char *sName, int iDefault) const;
	bool Bool(const char *sName, bool bDefault = false) const;
	const DataNode *List(const char *sName) const;	//Its First() is the first text. NULL if there is none.
	bool Path(const char *sName, char *sOut);		//A complete path, with "/" or "\". Room for APPLICATION_MAX_PATH. Fail() was called if it is none.

	void Print(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));	//At most 2000 characters, in code page 437.
	void AddFont(const char *sText);
	void AddUTF8(const char *pText, uint uLength);
	void AddOutput(const char *pText, uint uLength);	//Of an application: UTF-8 if it can be that, and code page 437 if not.
	bool Fail(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));	//Returns false.
	void SetPicture(byte *pData, uint uBytes);			//A PNG, it is freed with the call.

	const TextBuffer &Answer(void) const { return this->Out; }
	const byte *Picture(void) const { return this->pPicture; }
	uint PictureBytes(void) const { return this->uPicture; }

private:
	ToolCall(const ToolCall &);
	ToolCall &operator=(const ToolCall &);

	const DataNode *Find(const char *sName) const;

	const TOOL *pTool;
	const DataNode *pArguments;
	TextBuffer Out;
	::List<char *> Converted;
	byte *pPicture;
	uint uPicture;
};

bool IsUTF8(const char *pText, uint uLength);
bool ParseNumber(const char *sText, ui64 *pOut);			//"0x1F" or "31".
bool ContainsText(const char *sText, const char *sPart);	//Capitals do not matter.

//The tools of each source.
extern const TOOLLIST gSystemTools;
extern const TOOLLIST gFileTools;
extern const TOOLLIST gKernelTools;
extern const TOOLLIST gFormTools;
extern const TOOLLIST gDebugTools;

#define TOOL_LIST(aTools)	{ aTools, sizeof(aTools) / sizeof(aTools[0]) }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
