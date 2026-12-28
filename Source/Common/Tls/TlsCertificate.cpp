////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLS_TLSCERTIFICATE_CPP_
#define _TLS_TLSCERTIFICATE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TlsCertificate.h, with OpenSSL.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TlsCertificate.h"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PEM			(256 * 1024)	//Of a file that somebody made: a certificate can come with those that signed it.
#define MADE_PEM		4096			//Of one that Make() made.
#define SERIAL_SIZE		16
//The clock can be wrong when it is made, and nobody comes to renew it. A client that remembers it does not look at the dates anyway.
#define VALID_FROM		"20200101000000Z"
#define VALID_UNTIL		"20491231235959Z"

struct TlsCertificate::STATE {
	SSL_CTX *pContext;					//Of all connections that use it. It has the certificate and the key.
	char sMadeCertificate[MADE_PEM];	//For Save(), "" if it came from files.
	char sMadeKey[MADE_PEM];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TlsCertificate::TlsCertificate(void)
{
	this->pState = NULL;
	this->sError[0] = '\0';
}

TlsCertificate::~TlsCertificate(void)
{
	this->Clear();
}

void TlsCertificate::Clear(void)
{
	if(this->pState)
	{
		SSL_CTX_free(this->pState->pContext);
		OPENSSL_cleanse(this->pState, sizeof(STATE));
		free(this->pState);
		this->pState = NULL;
	}
}

bool TlsCertificate::Fail(const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(this->sError, sizeof(this->sError), sFormat, Arguments);
	va_end(Arguments);
	this->Clear();
	return false;
}

void *TlsCertificate::Context(void) const
{
	return this->pState ? this->pState->pContext : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A key with a password is not asked for one: it can not be used.
static int NoPassword(char *, int, int, void *)
{
	return 0;
}

//Takes both as text, and prepares what the connections share.
bool TlsCertificate::Use(const char *sCertificate, const char *sKey)
{
	this->Clear();
	this->sError[0] = '\0';
	this->pState = (STATE *)calloc(1, sizeof(STATE));
	if(this->pState)
	{
		this->pState->pContext = SSL_CTX_new(TLS_server_method());
	}
	if(!this->pState || !this->pState->pContext || !SSL_CTX_set_min_proto_version(this->pState->pContext, TLS1_2_VERSION))
	{
		return this->Fail("There is not enough memory for the certificate.");
	}
	SSL_CTX *pContext = this->pState->pContext;

	//The first certificate is that of this server, the others are those that signed it.
	BIO *pText = BIO_new_mem_buf(sCertificate, -1);
	X509 *pOwn = pText ? PEM_read_bio_X509(pText, NULL, NoPassword, NULL) : NULL;
	bool bGood = pOwn && SSL_CTX_use_certificate(pContext, pOwn) == 1;
	for(X509 *pSigner; bGood && (pSigner = PEM_read_bio_X509(pText, NULL, NoPassword, NULL)) != NULL; )
	{
		if(!SSL_CTX_add_extra_chain_cert(pContext, pSigner)) //It keeps it.
		{
			X509_free(pSigner);
			bGood = false;
		}
	}
	X509_free(pOwn);
	BIO_free(pText);
	if(!bGood)
	{
		return this->Fail("The certificate can not be read.");
	}

	pText = BIO_new_mem_buf(sKey, -1);
	EVP_PKEY *pKey = pText ? PEM_read_bio_PrivateKey(pText, NULL, NoPassword, NULL) : NULL;
	BIO_free(pText);
	if(!pKey)
	{
		return this->Fail("The key of the certificate can not be read. One with a password does not work.");
	}
	bGood = SSL_CTX_use_PrivateKey(pContext, pKey) == 1 && SSL_CTX_check_private_key(pContext) == 1;
	EVP_PKEY_free(pKey);
	return bGood ? true : this->Fail("The key is not the one of the certificate.");
}

//The whole file as text, NULL if it can not be read. For free().
static char *ReadText(const char *sPath)
{
	File Input;
	if(!Input.Open(sPath, FILE_READ) || Input.Size() == 0 || Input.Size() > MAX_PEM)
	{
		return NULL;
	}
	const uint uSize = (uint)Input.Size();
	char *sText = (char *)malloc(uSize + 1);
	if(sText && Input.Read(sText, uSize) != uSize)
	{
		free(sText);
		return NULL;
	}
	if(sText)
	{
		sText[uSize] = '\0';
	}
	return sText;
}

bool TlsCertificate::Load(const char *sCertificateFile, const char *sKeyFile)
{
	char *sCertificate = ReadText(sCertificateFile);
	char *sKey = ReadText(sKeyFile);
	const bool bLoaded = (sCertificate && sKey) ? this->Use(sCertificate, sKey)
		: this->Fail("%s can not be read.", sCertificate ? sKeyFile : sCertificateFile);
	if(sKey)
	{
		OPENSSL_cleanse(sKey, strlen(sKey));
	}
	free(sKey);
	free(sCertificate);
	return bLoaded;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One extension, from its value as text.
static bool AddExtension(X509 *pCertificate, int iExtension, const char *sValue)
{
	X509V3_CTX Context;
	X509V3_set_ctx_nodb(&Context);
	X509V3_set_ctx(&Context, pCertificate, pCertificate, NULL, NULL, 0);
	X509_EXTENSION *pExtension = X509V3_EXT_conf_nid(NULL, &Context, iExtension, sValue);
	const bool bAdded = pExtension && X509_add_ext(pCertificate, pExtension, -1) == 1;
	X509_EXTENSION_free(pExtension);
	return bAdded;
}

//The certificate for this key, signed with it. NULL if it could not be made.
static X509 *SignCertificate(const char *sName, EVP_PKEY *pKey)
{
	byte Serial[SERIAL_SIZE];
	char sNames[280];
	GetRandomBytes(Serial, sizeof(Serial));
	Serial[0] = (Serial[0] & 0x7F) | 0x40; //Not negative, and no zeros in front.
	snprintf(sNames, sizeof(sNames), "DNS:%s", sName);

	X509 *pNew = X509_new();
	BIGNUM *pNumber = BN_bin2bn(Serial, sizeof(Serial), NULL);
	bool bGood = pNew && pNumber && X509_set_version(pNew, X509_VERSION_3) && BN_to_ASN1_INTEGER(pNumber, X509_get_serialNumber(pNew))
		&& ASN1_TIME_set_string_X509(X509_getm_notBefore(pNew), VALID_FROM) && ASN1_TIME_set_string_X509(X509_getm_notAfter(pNew), VALID_UNTIL)
		&& X509_NAME_add_entry_by_txt(X509_get_subject_name(pNew), "CN", MBSTRING_UTF8, (const unsigned char *)sName, -1, -1, 0)
		&& X509_set_issuer_name(pNew, X509_get_subject_name(pNew)) && X509_set_pubkey(pNew, pKey)
		&& AddExtension(pNew, NID_basic_constraints, "critical,CA:FALSE") && AddExtension(pNew, NID_key_usage, "critical,digitalSignature")
		&& AddExtension(pNew, NID_subject_alt_name, sNames) && X509_sign(pNew, pKey, EVP_sha256()) != 0;
	BN_free(pNumber);
	if(!bGood)
	{
		X509_free(pNew);
		return NULL;
	}
	return pNew;
}

//What was written into a BIO of memory, as text. False if it does not fit.
static bool TakeText(BIO *pText, char *sOut, uint uSize)
{
	char *pData = NULL;
	const long lBytes = BIO_get_mem_data(pText, &pData);
	if(lBytes <= 0 || (uint)lBytes >= uSize)
	{
		return false;
	}
	memcpy(sOut, pData, lBytes);
	sOut[lBytes] = '\0';
	return true;
}

bool TlsCertificate::Make(const char *sName)
{
	this->Clear();
	char *sCertificate = (char *)calloc(1, MADE_PEM);
	char *sKey = (char *)calloc(1, MADE_PEM);
	EVP_PKEY *pKey = EVP_EC_gen("P-256"); //A curve that every client knows.
	X509 *pNew = pKey ? SignCertificate(sName, pKey) : NULL;
	BIO *pCertificateText = BIO_new(BIO_s_mem());
	BIO *pKeyText = BIO_new(BIO_s_mem());
	const bool bMade = sCertificate && sKey && pNew && pCertificateText && pKeyText && PEM_write_bio_X509(pCertificateText, pNew)
		&& PEM_write_bio_PrivateKey(pKeyText, pKey, NULL, NULL, 0, NULL, NULL)
		&& TakeText(pCertificateText, sCertificate, MADE_PEM) && TakeText(pKeyText, sKey, MADE_PEM);
	BIO_free(pKeyText);
	BIO_free(pCertificateText);
	X509_free(pNew);
	EVP_PKEY_free(pKey);
	if(!bMade)
	{
		this->Fail("A new certificate could not be made.");
	}
	else if(this->Use(sCertificate, sKey))
	{
		strcpy(this->pState->sMadeCertificate, sCertificate);
		strcpy(this->pState->sMadeKey, sKey);
	}
	if(sKey)
	{
		OPENSSL_cleanse(sKey, MADE_PEM);
	}
	free(sKey);
	free(sCertificate);
	return this->pState != NULL;
}

static bool WriteText(const char *sPath, const char *sText)
{
	File Output;
	const uint uLength = strlen(sText);
	return Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Output.Write(sText, uLength) == uLength;
}

//It can still be used when this fails.
bool TlsCertificate::Save(const char *sCertificateFile, const char *sKeyFile)
{
	if(!this->pState || !*this->pState->sMadeKey)
	{
		snprintf(this->sError, sizeof(this->sError), "There is no new certificate to save.");
		return false;
	}
	const bool bKey = WriteText(sKeyFile, this->pState->sMadeKey);
	if(!bKey || !WriteText(sCertificateFile, this->pState->sMadeCertificate))
	{
		snprintf(this->sError, sizeof(this->sError), "%s can not be written: %s", bKey ? sCertificateFile : sKeyFile, FileSystem::LastErrorText());
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TlsCertificate::GetThumbprint(char *sOut) const
{
	byte Hash[EVP_MAX_MD_SIZE];
	unsigned int uLength = 0;
	sOut[0] = '\0';
	X509 *pOwn = this->pState ? SSL_CTX_get0_certificate(this->pState->pContext) : NULL;
	if(!pOwn || !X509_digest(pOwn, EVP_sha1(), Hash, &uLength) || uLength * 2 >= TLS_THUMBPRINT_SIZE)
	{
		return false;
	}
	for(uint uByte = 0; uByte < uLength; uByte++)
	{
		snprintf(sOut + uByte * 2, 3, "%02X", Hash[uByte]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
