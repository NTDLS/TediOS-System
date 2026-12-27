# SSH

What [`ssh`](../Guide/Applications.md#ssh), [`scp`](../Guide/Applications.md#scp) and [`sshserv`](../Guide/Applications.md#sshserv) share: name
`Ssh Text TweetNaCl Crypto` in the [project](../Guide/Building.md#the-project-of-an-application). With it, an application can run commands on another system and copy files from and to it.

| Header | What is in it |
|---|---|
| `Ssh/SshLogin.h` | Connects, checks the key of the server and logs in, with the questions to the user |
| `Ssh/SshClient.h` | The connection: a terminal, a command, or a subsystem like SFTP |
| `Ssh/SftpClient.h` | The files of the server |
| `Ssh/SshKeys.h` | Ed25519 keys in the forms of OpenSSH, and their files |
| `Ssh/TerminalKeys.h` | Keys as the sequences that terminals send, and back |
| `Ssh/SshTransport.h`, `Ssh/SshPacket.h` | Encryption, the key exchange and the messages, for the client and the server |
| `Ssh/SftpProtocol.h` | The numbers of SFTP, and its times |

## Files of a server

```cpp
#include "Common/Application/API.h"
#include "Common/Ssh/SftpClient.h"
#include "Common/Ssh/SshLogin.h"
#include "Common/sprintf.H"

static bool OnEntry(void *, const char *sName, const SFTPINFO *pInfo)
{
	printf("%s%s\n", sName, IsSftpDirectory(pInfo) ? "/" : "");
	return true;
}

extern "C" int ApplicationMain(void)
{
	SSHTARGET Target;
	Target.uPort = SSH_DEFAULT_PORT;
	SshClient *pClient = new SshClient(); //Both are large for a stack.
	SftpClient *pFiles = new SftpClient();
	if(!pClient || !pFiles || !SshLogin::ParseTarget("user@10.0.0.5", &Target) || !SshLogin::Open(pClient, &Target))
	{
		return 1; //Open() has displayed why.
	}
	if(!pFiles->Start(pClient) || !pFiles->ListDirectory(".", OnEntry, NULL))
	{
		printf("%s.\n", pFiles->Error());
		return 1;
	}
	pClient->Disconnect();
	return 0;
}
```

| Function of `SftpClient` | What it does |
|---|---|
| `bool Start(SshClient *pClient)` | First: opens a channel for the files |
| `bool GetInfo(const char *sPath, SFTPINFO *pOut, bool bLink = false)` | The size, the kind and the time. `bLink`: of a link, and not of what it leads to |
| `bool ListDirectory(const char *sPath, SFTPENTRY pOnEntry, void *pUserData)` | Calls a function for each name |
| `bool Download(const char *sFrom, File *pTo, SFTPPROGRESS pProgress, void *pUserData)` | Copies to an open `File` |
| `bool Upload(File *pFrom, const char *sTo, SFTPPROGRESS pProgress, void *pUserData)` | Copies from an open `File` |
| `bool MakeDirectory(const char *sPath)` | Makes a directory |
| `bool SetTime(const char *sPath, uint uModified)` | When a file was changed, in seconds since 1970 in UTC |
| `bool GetRealPath(const char *sPath, char *sOut)` | The complete path. `sOut` has room for `SFTP_PATH_SIZE` (4096) characters |
| `bool NotFound() const`<br>`const char *Error()` | Why the last one failed: there is no such file, and a sentence without its dot |
| `void OnData(const byte *pData, uint uBytes, bool bErrors)` | `SshClient` calls it, applications do not |

All return `false` when they fail. `HasEnded()` of the `SshClient` tells if anything else can work.

| Member of `SFTPINFO` | Meaning |
|---|---|
| `bool bSize`<br>`ui64 uSize` | The size in bytes, if `bSize` is `true` |
| `uint uMode` | `SFTP_MODE_*` and the permissions, 0 if it is not known. `bool IsSftpDirectory(const SFTPINFO *pInfo)` looks at it |
| `uint uModified` | Seconds since 1970 in UTC, 0 if it is not known |

An `SFTPPROGRESS` is `bool Progress(void *pUserData, ui64 uDone)`, and an `SFTPENTRY` is `bool OnEntry(void *pUserData, const char *sName, const SFTPINFO *pInfo)`. Both return `false` to stop.
Inside the library, an `SFTPHANDLE` is a file that is open on the server: `byte Data[SFTP_HANDLE_SIZE]` with `uint uBytes` of them used. `SFTP_HANDLE_SIZE` is 256, and `SFTP_REQUESTS` (64) are on their way at the same time.

The names that a server gives are not to be trusted: one can be `..\System\Startup.yaml`. Check them before they become a path here, as `scp` does.

## A command

After `SshLogin::Open()`, give `OpenChannel()` an `SshReceiver` that gets the text, call `Run()`, and then `Process()` until it returns `SSH_CLOSED`:

```cpp
class Printer : public SshReceiver {
public:
	virtual void OnData(const byte *pData, uint uBytes, bool) { printf("%.*s", (int)uBytes, (const char *)pData); }
};

Printer Text;
if(Client.OpenChannel(&Text, 65536) && Client.Run("uname -a"))
{
	while(Client.Process(10000) != SSH_CLOSED);
	printf("Exit code: %d\n", Client.ExitCode());
}
```

`AskTerminal()` before `Run()` gives the command a terminal. `Send()` is its input, also from another thread, and `SendEnd()` ends that.

An application that asks its own questions, like one with forms, does what `SshLogin` does with `SshClient` itself: `Connect()`, compare `ServerKey()`
with the one from before, `StartLogin()`, and `TryKey()`, `TryQuestions()` or `TryPassword()`. Never leave out comparing the key: without it, somebody
between the two systems can read everything, also the password.

| To override in an `SshReceiver` | What it does |
|---|---|
| `void OnData(const byte *pData, uint uBytes, bool bErrors)` | Text or bytes came. `bErrors`: what a command wrote as an error |

| To override in an `SshUser` | What it does |
|---|---|
| `void OnText(const char *sText)` | The server says something, like who may use it. One or more lines |
| `bool OnQuestion(const char *sQuestion, bool bShow, char *sAnswer, uint uMaxSize)` | Asks the user, and puts the answer in `sAnswer`. `bShow`: the answer is no secret. `false` to give up |

## SshClient

| Member | What it does |
|---|---|
| `bool Connect(const char *sHost, uint uPort)` | Connects and agrees on the keys. The usual port is `SSH_DEFAULT_PORT` (22). `false`: see `Error()` |
| `const byte *ServerKey() const`<br>`const char *ServerVersion() const` | The public key of the server, `ED25519_PUBLIC_KEY` bytes, and what it calls itself |
| `uint StartLogin(const char *sUserName, SshUser *pUser)` | Begins the login. `SSH_LOGIN_DONE` at once if the server wants to know nothing |
| `bool CanUse(const char *sMethod) const` | Does the server take `publickey`, `password` or `keyboard-interactive` now? |
| `uint TryKey(const byte *pSecretKey)`<br>`uint TryPassword(const char *sPassword)`<br>`uint TryQuestions()` | One try. For the last one the server asks, often for the password: `OnQuestion()` |
| `bool OpenChannel(SshReceiver *pReceiver, uint uWindow)` | What `Run()` and the others need. `uWindow` is how many bytes the server can send before it has to wait |
| `bool AskTerminal(const char *sType, uint uColumns, uint uRows)` | Before `Run()`: a terminal, like `xterm-256color`, with this size |
| `bool Run(const char *sCommand)` | Starts a command. An empty text is the shell of the user |
| `bool StartSubsystem(const char *sName)` | Like `sftp` |
| `uint Process(uint uTimeout)` | Handles one message. `SSH_RECEIVED`, `SSH_TIMEOUT`, or `SSH_CLOSED` when the channel or the connection ended |
| `bool Send(const void *pData, uint uBytes)`<br>`bool SendEnd()` | The input of the command, and its end. Any thread can call them |
| `bool HasEnded() const`<br>`bool WasClosed() const` | It ended, and that was how it should end: by the server |
| `int ExitCode() const`<br>`const char *Signal() const` | Of the command. `SSH_NO_EXIT_CODE` (-1) if there is none, and what terminated it, like `KILL`, or an empty text |
| `void Disconnect()`<br>`void Close()` | Ends it as it should, for the thread of `Process()`. Or at once, for any thread |
| `const char *Error()` | Why something failed: a sentence without its dot, never empty |

| Result of a try | Value | Meaning |
|---|---|---|
| `SSH_LOGIN_FAILED` | 0 | Try something else, if `CanUse()` has anything |
| `SSH_LOGIN_DONE` | 1 | Logged in |
| `SSH_LOGIN_ENDED` | 2 | The connection is gone, see `Error()` |

## SshLogin

It asks and answers on the console.

| Function | What it does |
|---|---|
| `bool ParseTarget(const char *sText, SSHTARGET *pOut)` | `[user@]host`. Does not change the port. `false` if it is not valid |
| `bool Open(SshClient *pClient, SSHTARGET *pTarget)` | Connects, checks the server and logs in. `false` after displaying why not |
| `bool ShowKey()` | Displays the public key of the user, and makes one if there is none |
| `bool Forget(const SSHTARGET *pTarget)` | Removes the keys of a server from `known_hosts`. `false` after displaying why not |
| `void StartLine()` | The next text goes to a new line, not after the command that the user typed |

| Member of `SSHTARGET` | Meaning |
|---|---|
| `char sUser[128]` | Empty if it was not given |
| `char sHost[SSH_MAX_HOST]` | A name or an address, at most `SSH_MAX_HOST` (256) characters with the zero |
| `uint uPort` | Set it before `ParseTarget()` |

The keys are [files of the application](../API/Settings.md#where-the-files-are) `SSH_USER_NAME`: `Ssh`.

## SshKeys

| Function | What it does |
|---|---|
| `bool LoadOrMake(const char *sApplicationName, const char *sFile, const char *sPublicFile, const char *sComment, const char *sName, byte *pOut, bool *pMade)` | Reads the secret key of `sFile`, `ED25519_SECRET_KEY` bytes. If there is none, it makes one, and `pMade` is `true`: the public half goes to `sPublicFile`, with `sName` after it. `sComment` is the first line of `sFile`. `false` after displaying what is wrong |
| `bool Load(const char *sApplicationName, const char *sFile, byte *pOut)` | Only reads it. `false` if there is none, or after displaying what is wrong |
| `const byte *PublicOf(const byte *pSecretKey)` | The public key of a secret one |
| `void MakeLine(const byte *pPublicKey, char *sOut)` | The public key as OpenSSH writes it: `ssh-ed25519 AAAA...`. `sOut` has room for `SSH_KEY_LINE` (128) |
| `bool ReadLine(const char *sLine, uint uLength, byte *pPublicKey, uint *pAfter)` | Finds the public key in such a line, not longer than `uLength`, and where the text after it starts. `false` if there is none |
| `void GetFingerprint(const byte *pPublicKey, char *sOut)` | As OpenSSH displays it: `SHA256:` and a hash. `sOut` has room for `SSH_FINGERPRINT_SIZE` (64) |
| `void MakeBlob(const byte *pPublicKey, byte *pOut)` | The public key as it is sent, `SSH_KEY_BLOB` bytes |
| `char *ReadText(const char *sApplicationName, const char *sFile)`<br>`bool WriteText(const char *sApplicationName, const char *sFile, const char *sText)` | A [file of an application](../API/Settings.md#where-the-files-are). The first gives all of it for `free()`, or `NULL` if there is none, or it is empty or too large. |

## TerminalKeys

What a terminal sends for its keys, and back.

| Member | What it does |
|---|---|
| `bool Add(byte uByte, KEYPRESS *pOut)` | Takes the next byte. `true` if a key is complete. Ctrl+C is a `KEY_C` with `KEYMOD_CTRL` |
| `bool End(KEYPRESS *pOut)` | After the last byte of what came together: an Escape that nothing came after is that key |

| Function | What it does |
|---|---|
| `uint KeyToTerminal(const KEYPRESS *pKey, bool bApplication, char *sOut)` | What a terminal sends for a key. At most `KEYS_SEQUENCE` (32) bytes, 0 if it has none. `bApplication` is a mode that applications can set for the arrows |
| `uint ToUtf8(uint uCode, char *sOut)` | Writes a character as UTF-8. Returns the bytes, at most 3 |
| `const ushort gCodePage[256]` | The characters of the screen of TediOS, [code page 437](../API/Text.md), as the numbers of Unicode |

## What it can do

| | |
|---|---|
| Key exchange | `curve25519-sha256`, with new keys during the connection when either side wants them |
| Keys | `ssh-ed25519` |
| Encryption | `chacha20-poly1305@openssh.com` |
| Login | `publickey`, `password`, `keyboard-interactive` |
| Files | SFTP version 3, the one of OpenSSH |

Every OpenSSH since 6.5, from 2014, has these. There is no compression, no agent and no forwarding of ports, and a client has one channel.
