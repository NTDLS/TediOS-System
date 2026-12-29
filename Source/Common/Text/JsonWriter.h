////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_JSONWRITER_H_
#define _TEXT_JSONWRITER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    JsonWriter: makes JSON, at the end of a TextBuffer. DataDocument reads it.

        TextBuffer Out;
        JsonWriter Json(&Out);
        Json.BeginObject();
        Json.AddText("name", "TediOS");
        Json.BeginList("ports");
        Json.AddNumber(NULL, 80);
        Json.AddNumber(NULL, 8080);
        Json.EndList();
        Json.EndObject();				//{"name":"TediOS","ports":[80,8080]}

    What is in an object has a name, and what is in a list has NULL. JSON is UTF-8: AddText() converts from the characters of the font.

    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Text
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class JsonWriter {
public:
	JsonWriter(TextBuffer *pOut);

	void BeginObject(const char *sName = NULL);
	void EndObject(void);
	void BeginList(const char *sName = NULL);
	void EndList(void);

	void AddText(const char *sName, const char *sText);						//In code page 437, like all text of TediOS. NULL becomes null.
	void AddUTF8(const char *sName, const char *pText, uint uLength);		//Bytes that are not UTF-8 are taken as Windows-1252.
	void AddNumber(const char *sName, si64 iValue);
	void AddBool(const char *sName, bool bValue);
	void AddRaw(const char *sName, const char *sJson);						//Something that is JSON already, like "null" or "1.5".

private:
	JsonWriter(const JsonWriter &);
	JsonWriter &operator=(const JsonWriter &);

	void Start(const char *sName);
	void AddQuoted(const char *pText, uint uLength);

	TextBuffer *pOut;
	bool bFirst;		//Nothing is in this object or list yet.

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
