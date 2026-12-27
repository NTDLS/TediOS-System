////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_MCPSERVER_H_
#define _MCPSERV_MCPSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Model Context Protocol over plain HTTP: a language model calls the tools in ToolCall.h.

        POST /mcp				JSON-RPC: initialize, ping, tools/list and tools/call. Each request gets one answer, as JSON. There are no sessions and no events.
        GET /files/C:/Dir/F		A file as it is, or the names in a directory. For what is too large to go through the model, with curl.
        PUT /files/C:/Dir/F		Writes that file, and makes its directory.
        GET /					What this is.

    There is no password and no encryption: it is for a network that is yours.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Http/HttpServer.h"
#include "Common/Text/JsonWriter.h"
#include "Common/Text/Text.h"
#include "Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MCP_NAME			"McpServ"
#define MCP_DEFAULT_PORT	8765
#define MCP_DEFAULT_RESTART	10		//Seconds.
#define RESTART_CODE		100		//Of a server that wants to be started again.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class McpServer : public HttpServer {
public:
	McpServer(bool bLog) { this->bLog = bLog; }

protected:
	friend class McpSession;

	virtual HttpSession *NewSession(void);
	virtual void OnRefused(uint uIp);

private:
	bool bLog;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class McpSession : public HttpSession {
public:
	McpSession(bool bLog) { this->bLog = bLog; }

protected:
	virtual bool OnRequest(void);

private:
	bool AnswerCall(void);
	bool AnswerFiles(const char *sPath);
	bool SendDirectory(const char *sPath);
	bool ReceiveFile(const char *sPath);

	void Handle(const DataNode *pRequest, const char *sJson, TextBuffer *pOut);
	void Initialize(const DataNode *pParameters, JsonWriter *pJson);
	void ListTools(JsonWriter *pJson);
	bool CallTool(const DataNode *pParameters, JsonWriter *pJson, TextBuffer *pError);

	bool bLog;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
