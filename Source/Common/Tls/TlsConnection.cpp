////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLS_TLSCONNECTION_CPP_
#define _TLS_TLSCONNECTION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TlsConnection.h, with OpenSSL. It talks to the network through a BIO of its own, the functions of TlsBridge.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include "TlsConnection.h"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ROOTS_FILE		"System\\TrustedRoots.pem"

struct TlsConnection::STATE {
	SSL *pSsl;
	bool bAgreed;		//The handshake is done.
};

//The same for all connections of a process to servers. The first one makes them, and they stay until the process exits.
static Mutex gLock;
static SSL_CTX *gpClient;
static BIO_METHOD *gpMethod;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The bytes that OpenSSL reads and writes go over the TcpConnection that the BIO has as its data.
struct TlsBridge {
	static int Write(BIO *pBio, const char *pIn, int iBytes)
	{
		TlsConnection *pThis = (TlsConnection *)BIO_get_data(pBio);
		BIO_clear_retry_flags(pBio);
		const uint uSent = pThis->TcpConnection::Send(pIn, (uint)iBytes);
		return (uSent == NET_ERROR) ? -1 : (int)uSent;
	}

	//When the time is up, OpenSSL is told to try again: it keeps what it has, and can go on with it later.
	static int Read(BIO *pBio, char *pOut, int iBytes)
	{
		TlsConnection *pThis = (TlsConnection *)BIO_get_data(pBio);
		uint uWait = WAIT_FOREVER;
		if(pThis->uTimeout != WAIT_FOREVER)
		{
			const uint uPassed = GetTickCount() - pThis->uStarted;
			uWait = (uPassed < pThis->uTimeout) ? pThis->uTimeout - uPassed : 0;
		}
		BIO_clear_retry_flags(pBio);
		const uint uGot = pThis->TcpConnection::Receive(pOut, (uint)iBytes, uWait);
		if(uGot == NET_TIMEOUT)
		{
			BIO_set_retry_read(pBio);
			return -1;
		}
		if(uGot == 0)
		{
			BIO_set_flags(pBio, BIO_FLAGS_IN_EOF);
		}
		return (uGot == NET_ERROR) ? -1 : (int)uGot;
	}

	static long Control(BIO *pBio, int iCommand, long, void *)
	{
		if(iCommand == BIO_CTRL_EOF)
		{
			return BIO_test_flags(pBio, BIO_FLAGS_IN_EOF) != 0;
		}
		return iCommand == BIO_CTRL_FLUSH;
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What all connections to servers share. It can fail and work later, like when the file with the roots was put back.
static bool Start(char *sError, uint uErrorSize)
{
	MutexGuard Guard(&gLock);
	if(gpClient)
	{
		return true;
	}
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile(ROOTS_FILE, sPath))
	{
		snprintf(sError, uErrorSize, "%s is missing: it has the certificates that can be trusted.", ROOTS_FILE);
		return false;
	}
	if(!gpMethod)
	{
		gpMethod = BIO_meth_new(BIO_get_new_index() | BIO_TYPE_SOURCE_SINK, "TightOS");
		if(gpMethod)
		{
			BIO_meth_set_write(gpMethod, TlsBridge::Write);
			BIO_meth_set_read(gpMethod, TlsBridge::Read);
			BIO_meth_set_ctrl(gpMethod, TlsBridge::Control);
		}
	}
	SSL_CTX *pNew = gpMethod ? SSL_CTX_new(TLS_client_method()) : NULL;
	if(!pNew || !SSL_CTX_set_min_proto_version(pNew, TLS1_2_VERSION))
	{
		SSL_CTX_free(pNew);
		snprintf(sError, uErrorSize, "%s", "The encryption could not be started, maybe there is not enough memory.");
		return false;
	}
	if(!SSL_CTX_load_verify_file(pNew, sPath))
	{
		SSL_CTX_free(pNew);
		snprintf(sError, uErrorSize, "%s can not be read, or has no certificates.", sPath);
		return false;
	}
	SSL_CTX_set_verify(pNew, SSL_VERIFY_PEER, NULL);
	gpClient = pNew;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TlsConnection::TlsConnection(void)
{
	this->pState = NULL;
	this->sPeer = "server";
	this->bEnded = false;
	this->bCutOff = false;
	this->bBroken = false;
	this->uStarted = 0;
	this->uTimeout = 0;
	this->sError[0] = '\0';
}

TlsConnection::~TlsConnection(void)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A sentence, where %s is what the other side is.
bool TlsConnection::Fail(const char *sFormat)
{
	snprintf(this->sError, sizeof(this->sError), sFormat, this->sPeer);
	this->bBroken = true;
	return false;
}

//With the text that OpenSSL has for the error.
bool TlsConnection::FailWith(const char *sWhat)
{
	const unsigned long uError = ERR_peek_last_error();
	const char *sReason = uError ? ERR_reason_error_string(uError) : NULL;
	snprintf(this->sError, sizeof(this->sError), "%s: %s.", sWhat, sReason ? sReason : "the connection is broken");
	this->bBroken = true;
	return false;
}

//Why both sides did not agree, for the reasons that are common.
bool TlsConnection::FailHandshake(void)
{
	const unsigned long uError = ERR_peek_last_error();
	const int iReason = (ERR_GET_LIB(uError) == ERR_LIB_SSL) ? ERR_GET_REASON(uError) : 0;
	if(iReason >= SSL_AD_REASON_OFFSET)
	{
		const int iAlert = iReason - SSL_AD_REASON_OFFSET;
		if(iAlert == SSL3_AD_HANDSHAKE_FAILURE || iAlert == TLS1_AD_PROTOCOL_VERSION)
		{
			return this->Fail("The %s has no encryption that is safe enough and that TightOS knows.");
		}
		snprintf(this->sError, sizeof(this->sError), "The %s refused an encrypted connection (alert %d).", this->sPeer, iAlert);
		this->bBroken = true;
		return false;
	}
	if(iReason == SSL_R_WRONG_VERSION_NUMBER || iReason == SSL_R_PACKET_LENGTH_TOO_LONG || iReason == SSL_R_HTTP_REQUEST)
	{
		return this->Fail("The %s does not use encryption on this port.");
	}
	if(!uError || iReason == SSL_R_UNEXPECTED_EOF_WHILE_READING)
	{
		return this->Fail("The %s closed the connection while the encryption was set up.");
	}
	return this->FailWith("An encrypted connection could not be made");
}

//Why the certificate is not accepted.
bool TlsConnection::FailCertificate(const char *sHost, long lResult)
{
	switch(lResult)
	{
		case X509_V_ERR_CERT_HAS_EXPIRED:
		case X509_V_ERR_CERT_NOT_YET_VALID:
		{
			SystemDate Date;
			GetDate(&Date);
			snprintf(this->sError, sizeof(this->sError), "The certificate of %s %s, or the clock or its time zone is wrong: today is %04d-%02d-%02d.", sHost,
				(lResult == X509_V_ERR_CERT_HAS_EXPIRED) ? "has expired" : "is not valid yet", (int)Date.Year, (int)Date.Month, (int)Date.Date);
			break;
		}
		case X509_V_ERR_HOSTNAME_MISMATCH:
		case X509_V_ERR_IP_ADDRESS_MISMATCH:
			snprintf(this->sError, sizeof(this->sError), "The certificate is not for %s, but for another server.", sHost);
			break;
		case X509_V_ERR_CA_MD_TOO_WEAK:
		case X509_V_ERR_CA_KEY_TOO_SMALL:
		case X509_V_ERR_EE_KEY_TOO_SMALL:
			snprintf(this->sError, sizeof(this->sError), "The certificate of %s is signed in a way that is not safe any more.", sHost);
			break;
		case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT:
		case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
		case X509_V_ERR_UNABLE_TO_VERIFY_LEAF_SIGNATURE:
		case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
		case X509_V_ERR_SELF_SIGNED_CERT_IN_CHAIN:
		case X509_V_ERR_CERT_UNTRUSTED:
			snprintf(this->sError, sizeof(this->sError), "The certificate of %s is not signed by anybody in %s.", sHost, ROOTS_FILE);
			break;
		case X509_V_ERR_INVALID_PURPOSE:
			snprintf(this->sError, sizeof(this->sError), "The certificate of %s is not one for a server.", sHost);
			break;
		default:
			snprintf(this->sError, sizeof(this->sError), "The certificate of %s is not valid: %s.", sHost, X509_verify_cert_error_string(lResult));
			break;
	}
	this->bBroken = true;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Also after Ctrl+C: every wait ends at once then, so going on would only keep the CPU busy until the time is up.
bool TlsConnection::IsTimeUp(void) const
{
	return Keyboard::KillCommand() || (this->uTimeout != WAIT_FOREVER && GetTickCount() - this->uStarted >= this->uTimeout);
}

void TlsConnection::SetDeadline(uint uTimeout)
{
	this->uStarted = GetTickCount();
	this->uTimeout = uTimeout;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TlsConnection::Reset(const char *sNewPeer, uint uTimeout)
{
	this->sPeer = sNewPeer;
	this->sError[0] = '\0';
	this->bEnded = false;
	this->bCutOff = false;
	this->bBroken = false;
	this->SetDeadline(uTimeout);
}

//The state for a connection that is open. pContext is an SSL_CTX.
bool TlsConnection::Prepare(void *pContext)
{
	this->pState = (STATE *)calloc(1, sizeof(STATE));
	if(!this->pState)
	{
		return this->Fail("There is not enough memory for an encrypted connection.");
	}
	this->pState->pSsl = SSL_new((SSL_CTX *)pContext);
	BIO *pBio = BIO_new(gpMethod);
	if(!this->pState->pSsl || !pBio)
	{
		BIO_free(pBio);
		return this->Fail("There is not enough memory for an encrypted connection.");
	}
	BIO_set_data(pBio, this);
	BIO_set_init(pBio, 1);
	SSL_set_bio(this->pState->pSsl, pBio, pBio); //It frees the BIO.
	return true;
}

//Agrees on the keys, and checks who the server is. sHost is NULL if this is the server: it does not ask who the client is.
bool TlsConnection::Handshake(const char *sHost)
{
	SSL *pSsl = this->pState->pSsl;
	if(sHost)
	{
		//The name or the address that the certificate must have. Only a name is told to the server.
		byte Address[16];
		const bool bAddress = inet_pton(AF_INET, sHost, Address) == 1 || inet_pton(AF_INET6, sHost, Address) == 1;
		const bool bSet = bAddress ? X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(pSsl), sHost) == 1
			: SSL_set1_host(pSsl, sHost) == 1 && SSL_set_tlsext_host_name(pSsl, sHost) == 1;
		if(!bSet)
		{
			return this->FailWith("An encrypted connection could not be prepared");
		}
		SSL_set_connect_state(pSsl);
	}
	else{
		SSL_set_accept_state(pSsl);
	}
	for(;;)
	{
		ERR_clear_error();
		const int iResult = SSL_do_handshake(pSsl);
		if(iResult == 1)
		{
			break;
		}
		const int iError = SSL_get_error(pSsl, iResult);
		if(iError == SSL_ERROR_WANT_READ || iError == SSL_ERROR_WANT_WRITE)
		{
			if(this->IsTimeUp())
			{
				return this->Fail("The %s stopped answering while the encryption was set up.");
			}
			continue;
		}
		const long lResult = SSL_get_verify_result(pSsl);
		if(sHost && lResult != X509_V_OK)
		{
			return this->FailCertificate(sHost, lResult);
		}
		return this->FailHandshake();
	}
	this->pState->bAgreed = true;
	if(!sHost)
	{
		return true;
	}
	//It can not come this far with a certificate that is not right. This is the one mistake that nobody would notice, so look again.
	const long lResult = SSL_get_verify_result(pSsl);
	return (lResult != X509_V_OK) ? this->FailCertificate(sHost, lResult) : true;
}

bool TlsConnection::Connect(const char *sHost, uint uIp, uint uPort, uint uTimeout)
{
	this->Close();
	this->Reset("server", uTimeout);
	if(!Start(this->sError, sizeof(this->sError)))
	{
		return false;
	}
	if(!this->TcpConnection::Connect(uIp, uPort, uTimeout))
	{
		return this->Fail("The %s does not answer.");
	}
	if(!this->Prepare(gpClient) || !this->Handshake(sHost))
	{
		this->Close();
		return false;
	}
	return true;
}

bool TlsConnection::Accept(const TlsCertificate *pCertificate, uint uTimeout)
{
	this->Reset("client", uTimeout);
	void *pContext = pCertificate->Context();
	if(!pContext || !Start(this->sError, sizeof(this->sError)) || this->pState || !this->TcpConnection::IsOpen())
	{
		return this->Fail("There is no certificate, or the connection is not open or encrypted already.");
	}
	if(!this->Prepare(pContext) || !this->Handshake(NULL))
	{
		this->Close();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TlsConnection::Close(void)
{
	if(this->pState)
	{
		if(!this->bBroken && this->pState->bAgreed)
		{
			(void)SSL_shutdown(this->pState->pSsl); //So that the other side knows that this was all.
		}
		SSL_free(this->pState->pSsl);
		free(this->pState);
		this->pState = NULL;
	}
	this->TcpConnection::Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TlsConnection::Send(const void *pIn, uint uBytes)
{
	if(!this->pState || this->bBroken)
	{
		return NET_ERROR;
	}
	this->SetDeadline(WAIT_FOREVER);
	for(uint uDone = 0; uDone < uBytes; )
	{
		//After "want" it must be called again with the same data.
		ERR_clear_error();
		size_t uSent = 0;
		const int iResult = SSL_write_ex(this->pState->pSsl, (const byte *)pIn + uDone, uBytes - uDone, &uSent);
		if(iResult == 1)
		{
			uDone += (uint)uSent;
			continue;
		}
		const int iError = SSL_get_error(this->pState->pSsl, iResult);
		if(iError != SSL_ERROR_WANT_READ && iError != SSL_ERROR_WANT_WRITE)
		{
			this->FailWith("The data could not be sent");
			return NET_ERROR;
		}
	}
	return uBytes;
}

uint TlsConnection::Receive(void *pOut, uint uMaxBytes, uint uTimeout)
{
	if(this->bEnded || !uMaxBytes)
	{
		return 0;
	}
	if(!this->pState || this->bBroken)
	{
		return NET_ERROR;
	}
	this->SetDeadline(uTimeout);
	for(;;)
	{
		ERR_clear_error();
		size_t uGot = 0;
		const int iResult = SSL_read_ex(this->pState->pSsl, pOut, uMaxBytes, &uGot);
		if(iResult == 1)
		{
			return (uint)uGot;
		}
		const int iError = SSL_get_error(this->pState->pSsl, iResult);
		if(iError == SSL_ERROR_ZERO_RETURN)
		{
			this->bEnded = true;
			return 0;
		}
		//Messages of TLS itself also end here, and data that was not complete yet: go on while there is time.
		if(iError != SSL_ERROR_WANT_READ && iError != SSL_ERROR_WANT_WRITE)
		{
			const unsigned long uError = ERR_peek_last_error();
			if(!uError || ERR_GET_REASON(uError) == SSL_R_UNEXPECTED_EOF_WHILE_READING)
			{
				this->bCutOff = true;
				this->Fail("The connection ended without the %s saying that this was all.");
			}
			else{
				this->FailWith("The data could not be received");
			}
			return NET_ERROR;
		}
		if(this->IsTimeUp())
		{
			return NET_TIMEOUT;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *TlsConnection::Version(void) const
{
	return (this->pState && this->pState->bAgreed) ? SSL_get_version(this->pState->pSsl) : "";
}

const char *TlsConnection::Cipher(void) const
{
	return (this->pState && this->pState->bAgreed) ? SSL_get_cipher_name(this->pState->pSsl) : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void TlsConnection::ReservedTlsConnection1(void) {}
void TlsConnection::ReservedTlsConnection2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
