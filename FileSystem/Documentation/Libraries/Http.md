# Http

`Source/Common/Http` asks web servers for something, and is a web server itself. The [browser](../Guide/Applications.md#browser), [`git`](../Guide/Applications.md#git) and `fetch` use
its client, and [`webserv`](../Guide/Applications.md#webserv) its server. Name `Http Text Tls` in the [project](../Guide/Building.md#the-project-of-an-application).

| Header | What is in it |
|---|---|
| `Http/HttpClient.h` | [HttpClient](#httpclient): requests over `http` and `https` |
| `Http/HttpServer.h` | [HttpServer](#httpserver) and [HttpSession](#httpsession): answers requests |
| `Http/Url.h` | [Url and WEBADDRESS](#url): addresses |
| `Http/HttpConnections.h` | [HttpConnections](#httpconnections): those that stay open for the next request |
| `HttpText.h` | [Reads headers and `%20`](#httptext). It is in `Common`, and needs no name in the project |

An application that only makes a page of `webserv` does not need it: see [Web](Web.md).

`httptest` checks all of it, and measures it. `httptest serve [port]` only runs its server, to try it from another system.

## A page

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"
#include "Common/Http/HttpClient.h"

extern "C" int ApplicationMain(void)
{
	HttpClient Client;
	TextBuffer Page;
	if(!Client.Get("https://example.com/") || !Client.ReadAll(&Page, 1024 * 1024))
	{
		printf("%s\n", Client.ErrorText());
		return 1;
	}
	printf("%u\n%s\n", Client.Status(), Page.Text());
	return 0;
}
```

`Get()` returns `true` when the server answered, also when it says 404: look at `Status()`. With `Post()`, something is sent, like JSON:

```cpp
const char *sBody = "{\"name\": \"Ted\"}";
if(Client.Post("http://10.0.0.5:8080/users", "application/json", sBody, strlen(sBody)) && Client.Status() == 200)
```

A file can be larger than the memory. `Read()` gets it in pieces:

```cpp
static byte Piece[32768];
uint uBytes = 0;
if(Client.Get("https://example.com/large.zip"))
{
	while((uBytes = Client.Read(Piece, sizeof(Piece))) != 0 && uBytes != HTTP_FAILED)
	{
		Output.Write(Piece, uBytes);
	}
}
```

## HttpClient

One object can do one request after the other. Each ends the one before. Only one thread at a time can use it, and it is not copied. A wait ends when Ctrl+C is pressed.

These are for all requests that come after:

| Setting | What it does |
|---|---|
| `void SetAgent(const char *sAgent)` | Who asks, for the server. `TediOS` if it is not set. Up to 127 characters |
| `void SetTimeouts(uint uConnect, uint uAnswer)` | Milliseconds: for connecting, and how long nothing may come while it waits for the answer. 15000 and 30000 if it is not set |
| `void SetRedirects(uint uMost, bool bStaySecure = false)` | How often it goes where the server sends it, `HTTP_REDIRECTS` (10) if it is not set. With 0 it does not: then `Status()` is like 302, and `GetHeader("Location", ...)` says where. `bStaySecure`: not from `https` to `http` |
| `void SetKeepAlive(bool bKeep)` | Leaves the connection open, so that the next request of the process to this server is faster. Off if it is not set |
| `void SetCancel(const volatile bool *pCancel)` | Another thread can set `*pCancel` to `true` to end it, within a quarter of a second. `NULL` for none |
| `bool AddHeader(const char *sName, const char *sValue)` | A header for each request, like `Accept`. `false` if there is a line break in it. `Authorization` and `Cookie` are not sent on to another server |
| `void ClearHeaders()` | Removes them |

A request:

| Function | What it does |
|---|---|
| `bool Get(const char *sUrl)` | Asks for an address. `false` if there is no answer |
| `bool Post(const char *sUrl, const char *sType, const void *pBody, uint uBytes)` | Sends something. `sType` is what it is, like `application/json` |
| `bool Request(const char *sMethod, const char *sUrl, const char *sType = NULL, const void *pBody = NULL, uint uBytes = 0)` | Any other method, like `HEAD`, `PUT` or `DELETE` |
| `bool Begin(const char *sMethod, const WEBADDRESS *pAddress, const char *sType, ui64 uBodySize)` | The start of a request whose body is sent in pieces. It never goes where the server sends it. Without a body, `sType` is `NULL` |
| `bool Write(const void *pIn, uint uBytes)` | The next piece. Together they must have the size that `Begin()` was told |
| `bool ReadAnswer()` | After the last piece: waits for the answer |

After a redirection with 301, 302 or 303 it goes on with `GET` and without the body, like browsers do. With 307 and 308 everything is sent again.

The answer:

| Function | What it does |
|---|---|
| `uint Status() const` | Like 200 |
| `const char *StatusLine() const` | Like `HTTP/1.1 200 OK` |
| `bool GetHeader(const char *sName, char *sOut, uint uSize) const` | A header, like `Content-Type`. `false` if it is not there. Cuts off what does not fit |
| `ui64 Length() const` | The size of the body. `HTTP_NO_LENGTH` if the server did not say |
| `const char *Url() const` | The address, after all redirections |
| `const char *Encryption() const` | Like `TLSv1.3, TLS1-3-AES-256-GCM-SHA384`. Empty for `http` |
| `bool WasCutOff() const` | The body ended because the connection did, without the server saying that it was all. Some servers always do this |
| `uint Read(void *pOut, uint uMaxBytes)` | The next bytes of the body, as many as there are. 0 at the end, `HTTP_FAILED` after an error |
| `bool ReadExact(void *pOut, uint uBytes)` | Exactly so many. `false` also if the body ends before that |
| `bool ReadAll(TextBuffer *pOut, uint uMaxBytes)` | The rest of the body, after what is in [`pOut`](Text.md#textbuffer-and-charset). `false` also if it is larger than `uMaxBytes` |
| `void Close()` | Ends it, if the rest is not needed. The destructor does it too |
| `const char *ErrorText() const` | Why the last function failed, a sentence. Empty if none did |

`HTTP_ERROR_SIZE` (384) is the longest text of an error with its null, and `HTTP_MAX_HEADERS` (65536) the most that all headers of an answer can have. It asks for no compression, and takes none.

With `SetKeepAlive(true)`, the server can close the connection at the moment that it is used again. `GET` and `HEAD` are then sent again over a new one. Everything else always gets a new one, because nobody would
know whether the server has already done it.

## A server

```cpp
#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Common/Http/HttpServer.h"

class HelloSession : public HttpSession {
protected:
	virtual bool OnRequest(void)
	{
		if(strcmp(this->Path(), "/hello") != 0)
		{
			return this->SendError(404);
		}
		return this->SendText(200, "text/plain; charset=utf-8", "Hello!\n");
	}
};

class HelloServer : public HttpServer {
protected:
	virtual HttpSession *NewSession(void) { return new HelloSession(); }
};

extern "C" int ApplicationMain(void)
{
	HelloServer Server;
	if(!Server.Start(8080))
	{
		printf("Port 8080 is in use.\n");
		return 1;
	}
	Server.Run();	//Until Ctrl+C.
	return 0;
}
```

Each connection has an `HttpSession` of its own, on a thread of its own, which answers all its requests one after the other. So what the sessions share needs a [`Mutex`](../API/Threads.md).

It does HTTP/1.1 and 1.0. Connections stay open for the next request, bodies can come and go in chunks, and wrong requests get their error without `OnRequest()`. There is no encryption and no compression.

## HttpServer

| Function | What it does |
|---|---|
| `void SetIdleTime(uint uMilliseconds)` | How long a connection can be silent. `HTTP_DEFAULT_IDLE` (15000) if it is not set |
| `bool SetAllowed(const char *sAddress)` | Who can connect: `HTTP_EVERYONE` (`0.0.0.0`), which it is if it is not set, one address like `10.0.0.5`, or a network like `10.0.0.0/24`. The system itself always can, at `127.0.0.1`. `false` if it is something else |
| `bool Start(uint uPort, uint uMaxClients = HTTP_DEFAULT_CLIENTS)` | Listens. `HTTP_DEFAULT_CLIENTS` is 32. `false` if the port is in use, or there is no network |
| `void Run()` | Accepts connections until `Stop()` or Ctrl+C. At the end it waits for all sessions |
| `void Stop()`<br>`bool Stopping() const` | Another thread, or a session, can end it. It takes up to half a second |
| `uint ClientCount()`<br>`uint Port() const` | The connections that are open, and the port |

To override, all `protected`:

| Function | What it is for |
|---|---|
| `virtual HttpSession *NewSession() = 0` | Makes a session with `new`. The server deletes it |
| `virtual void OnIdle()` | Is called at least twice a second on the thread of `Run()`, and once after the last session. For writing a log, for example |
| `virtual void OnRefused(uint uIp)` | Somebody could not connect: there were too many, who get a 503, or `SetAllowed()` does not allow it |

## HttpSession

`Number()` and `Server()` are public. All others are `protected`, for the class that is derived from it.

| Function | What it is for |
|---|---|
| `virtual bool OnRequest() = 0` | Answers one request. `false` closes the connection |
| `virtual void OnAnswered(uint uStatus, ui64 uBytes)` | After each answer, for a log. Also for the errors that the server sends itself. `Method()` and `Path()` can be empty then |
| `virtual void OnClose()` | The connection ended |
| `virtual bool SendError(uint uStatus, const char *sHeaders = NULL)` | Sends a line like `404 Not Found`. Override it for pages of your own |

The request:

| Function | What it does |
|---|---|
| `const char *Method() const` | Like `GET`, in capitals |
| `const char *Path() const` | Like `/a%20page`, as the client sent it. [`HttpDecode()`](#httptext) decodes it |
| `const char *Query() const` | What comes after the `?`, or empty |
| `bool GetHeader(const char *sName, char *sOut, uint uSize) const` | A header. `false` if it is not there. Cuts off what does not fit |
| `const char *Headers() const` | All of them, for `HttpFindHeader()` |
| `const char *Peer() const` | The address of the client, like `10.0.0.5` |
| `uint Number() const`<br>`HttpServer *Server() const` | 1 for the first connection of the server, then 2 and so on. And the server |
| `bool HasBody() const`<br>`ui64 BodySize() const` | Something was sent, like with `POST`, and its size. `HTTP_CHUNKED` if the client did not say |
| `uint Read(void *pOut, uint uMaxBytes)` | The next bytes of it. 0 at the end, `HTTP_BODY_FAILED` if the connection ended |
| `char *ReadAll(uint uMaxBytes, uint *pLength, uint *pStatus)` | All of it, with a null after it, to `free()`. `NULL` if it is larger than `uMaxBytes`, or did not come: `*pStatus` is then the status for `SendError()` |

What is not read of a body is skipped.

The answer, one for each request. All return `false` if the connection can not be used any more, so `OnRequest()` can return what they do:

| Function | What it does |
|---|---|
| `bool SendText(uint uStatus, const char *sType, const char *sText, const char *sHeaders = NULL)` | A text. `sType` is like `text/html; charset=utf-8` |
| `bool Send(uint uStatus, const char *sType, const void *pContent, uint uBytes, const char *sHeaders = NULL)` | Bytes. Without content, `sType` is `NULL` |
| `bool SendFile(uint uStatus, const char *sType, File *pFile, ui64 uBytes, const char *sHeaders = NULL)` | The next `uBytes` of a file that is open. Closes it |
| `bool Begin(uint uStatus, const char *sType, ui64 uLength, const char *sHeaders = NULL)` | The start of an answer in pieces. `uLength` is their size together, or `HTTP_CHUNKED` if it is not known yet |
| `bool Write(const void *pContent, uint uBytes)` | The next piece. They are collected until 32 KB are there |
| `bool Flush()` | Sends what was collected now, for a client that waits for each piece |
| `bool End()` | The end of the answer. `false` also if it was less than `uLength` |
| `bool IsHead() const` | The method is `HEAD`. The answer then goes without its content, whatever is written |
| `void CloseAfterwards()` | Before the answer: closes the connection after it |

`sHeaders` has more headers, each with `\r\n` at the end, like `"Cache-Control: no-store\r\n"`. All headers of an answer together can have about 4000 characters.

| Function or constant | Value | Meaning |
|---|---|---|
| `const char *HttpStatusText(uint uStatus)` | | `Not Found` for 404 |
| `HTTP_REQUEST_SIZE` | 16384 | The longest request without its body, more is a 431 |
| `HTTP_BODY_BUFFER`, `HTTP_HEADER_BUFFER`, `HTTP_DATA_BUFFER` | 4096, 4096, 32768 | The buffers of a session: for a body, for the headers of an answer, and for its content |
| `HTTP_CHUNK_START`, `HTTP_CHUNK_END` | 10, 16 | Room for what is around a chunk |

## Url

| Function | What it does |
|---|---|
| `bool Url::Parse(const char *sUrl, WEBADDRESS *pOut)` | The parts of an `http` or `https` address. `false` if it is not valid |
| `void Url::Format(const WEBADDRESS *pAddress, char *sOut, uint uSize)` | Back to a text, without the user and the password |
| `bool Url::SameServer(const WEBADDRESS *pFirst, const WEBADDRESS *pSecond)` | The same name and port, and both or none with encryption |
| `bool Url::Resolve(const char *sBase, const char *sLink, char *sOut)` | The complete address of a link on the page `sBase`, like `../a.html` or `?q=1`. `sOut` needs `URL_MAX`. `false` if it is too long |
| `bool Url::FromTyped(const char *sText, const char *sSearch, char *sOut)` | What somebody typed: an address without `http://`, the path of a file, or words. `sSearch` is where words are looked up, with `%s` for them, or empty |
| `bool Url::FromPath(const char *sPath, char *sOut)`<br>`bool Url::ToPath(const char *sUrl, char *sOut)` | `C:\Folder\Page.html` to `file:///C:/Folder/Page.html`, and back. For `ToPath()`, `sOut` needs `APPLICATION_MAX_PATH` |
| `bool Url::Is(const char *sUrl, const char *sScheme)`<br>`bool Url::IsWeb(const char *sUrl)` | It starts with this, like `file`, or with `http` or `https` |
| `uint Url::DefaultPort(const char *sUrl)` | 443 for `https`, otherwise 80 |
| `const char *Url::Fragment(const char *sUrl)`<br>`bool Url::SamePage(const char *sUrl, const char *sOther)` | What comes after the `#`, or `NULL`. And whether two addresses are the same without it |
| `void Url::FileName(const char *sUrl, char *sOut, uint uSize)` | The last name in it, as a file can have it. `page.html` if there is none |
| `void Url::Encode(TextBuffer *pOut, const char *sText)` | Adds a text of code page 437 as a form sends it: UTF-8 with `%XX`, and `+` for a space |

| `WEBADDRESS` | Meaning |
|---|---|
| `bool bSecure` | `https` |
| `char sHost[URL_MAX_HOST]`<br>`uint uPort` | The name, and the port, also if it is not in the text |
| `char sPath[URL_MAX]` | Starts with `/`. The query is in it, but not the `#` |
| `char sUser[URL_MAX_USER]`<br>`char sPassword[URL_MAX_USER]` | Of `https://user:password@name/`, or empty. `HttpClient` does not send them |

`URL_MAX` is 2048, `URL_MAX_HOST` and `URL_MAX_USER` are 256, each with the null.

## HttpConnections

`HttpClient` uses it by itself. An application with `SetKeepAlive(true)` can call `HttpConnections::CloseOld()` when it has nothing to do, so that servers do not wait for it.

| Function | What it does |
|---|---|
| `HTTPCONNECTION *HttpConnections::Open(const WEBADDRESS *pAddress, uint uTimeout, char *sError, uint uErrorSize)` | A new connection. `NULL` if it failed, `sError` is why |
| `HTTPCONNECTION *HttpConnections::TakeKept(const WEBADDRESS *pAddress)` | One that was kept and is still open, or `NULL` |
| `void HttpConnections::Keep(HTTPCONNECTION *pConnection)` | Keeps it for the next request, when the whole answer was read. At most 8, for 15 seconds |
| `void HttpConnections::Close(HTTPCONNECTION *pConnection)` | Closes and frees it |
| `void HttpConnections::CloseOld()` | Closes those that were kept for too long |

| `HTTPCONNECTION` | Meaning |
|---|---|
| `TcpConnection *pStream`<br>`TlsConnection *pSecure` | What to send to and receive from. For `https` both are the same object, otherwise `pSecure` is `NULL` |
| `bool bUsedBefore` | It was kept: the server can close it at any time |
| `char sHost[URL_MAX_HOST]`<br>`uint uPort` | The server |
| `uint uKeptAt`<br>`HTTPCONNECTION *pNext` | For the list: since when, and the next one |

## HttpText

`Common/HttpText.h`, which every application has:

| Function | What it does |
|---|---|
| `bool HttpFindHeader(const char *pHeaders, const char *sName, char *sOut, uint uSize)` | Looks for a header in a text with many of them, that starts with the `\n` before the first one |
| `uint HttpDecode(const char *pText, uint uLength, char *sOut, uint uSize)` | Decodes a part of an address or a form, with `%20` and `+`. Returns the length |
| `int HexValue(char c)` | The value of one hexadecimal digit, -1 if it is none |
