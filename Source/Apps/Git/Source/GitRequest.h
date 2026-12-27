////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_GITREQUEST_H_
#define _GIT_GITREQUEST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A request to the server of a repository, over http or https. HttpClient does the work, this gives it what Git needs: a pack from a
        file as the body, and the errors with Fail(). What comes back is read in pieces: a pack can be larger than the memory.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Http/HttpClient.h"
#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsAddress(const char *sText);		//Has "://" in it, or looks like "git@host:path". Otherwise it is the path of a directory.
bool ParseAddress(const char *sText, WEBADDRESS *pOut);	//Fail() if Git can not use it.
const char *WithoutLogin(const char *sText, char *sOut);	//For everything that is displayed or saved. sOut needs URL_MAX.

class GitRequest {
public:
	GitRequest(void);

	//Sends a request, and reads the start of the answer. It is a POST with a body: pBody, and then the file sBodyFile. Each can be NULL.
	bool Start(const WEBADDRESS *pAddress, const char *sAuthorization, const char *sContentType, const char *sAccept, const ByteBuffer *pBody,
		const char *sBodyFile, class Progress *pShown);
	uint Status(void) const { return this->Client.Status(); }		//Like 200.
	bool GetHeader(const char *sName, char *sOut, uint uSize) const { return this->Client.GetHeader(sName, sOut, uSize); }

	uint Read(void *pOut, uint uMaxBytes);			//0 at the end, HTTP_FAILED after Fail().
	bool ReadExact(void *pOut, uint uBytes);
	bool FailStatus(const WEBADDRESS *pAddress);	//Fail() with what the server says that is wrong. Always false.

private:
	bool FailClient(void);

	HttpClient Client;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
