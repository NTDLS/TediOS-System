# Cryptography

What the [SSH library](Ssh.md) is built on. Two libraries: name `TweetNaCl Crypto` in the [project](../Guide/Building.md#the-project-of-an-application).

| Directory | What is in it |
|---|---|
| `TweetNaCl` | [TweetNaCl](https://tweetnacl.cr.yp.to/) by D. J. Bernstein and others, unchanged and in the public domain. `NaCl.h` and `Pbkdf2.h` are what applications use |
| `Crypto` | SHA-256 and ChaCha20. The kernel uses them too, for [random numbers](../API/System.md#random-numbers) |

`cryptotest` checks all of it with values from the standards, and displays how fast it is.

## Functions

| Function | Header | What it does |
|---|---|---|
| `void Curve25519::MakeKeys(byte *pPublic, byte *pSecret)` | `TweetNaCl/NaCl.h` | A pair of keys to agree on a secret |
| `bool Curve25519::GetSecret(const byte *pSecret, const byte *pOtherPublic, byte *pOut)` | | The secret, the same on both sides. `false` if the other key is not valid |
| `void Ed25519::MakeKeys(byte *pPublic, byte *pSecret)` | | A pair of keys for signatures |
| `bool Ed25519::Sign(const byte *pSecret, const void *pMessage, size_t uBytes, byte *pSignature)` | | Signs. `false` without memory |
| `bool Ed25519::Verify(const byte *pPublic, const void *pMessage, size_t uBytes, const byte *pSignature)` | | Whether the signature is right |
| `void Poly1305(const byte *pKey, const void *pMessage, size_t uBytes, byte *pOut)` | | A seal. Use a key only once |
| `void Sha512(const void *pData, size_t uBytes, byte *pOut)` | | A hash |
| `bool SameBytes(const void *pOne, const void *pTwo, size_t uBytes)` | | Compares secrets: the time that it takes tells nothing about them |
| `void WipeBytes(void *pData, size_t uBytes)` | | Overwrites a secret. The compiler can leave out a `memset()` |
| `void Pbkdf2(const char *sPassword, const byte *pSalt, uint uSaltBytes, uint uRounds, byte *pOut)` | `TweetNaCl/Pbkdf2.h` | What to store instead of a password |
| `void ChaCha20(const byte *pKey, const byte *pNonce, ui64 uBlock, const void *pIn, void *pOut, size_t uBytes)` | `Crypto/ChaCha20.h` | Encrypts and decrypts. Never use a nonce twice with one key |
| `static void Sha256::Hash(const void *pData, size_t uBytes, byte *pOut)` | `Crypto/Sha256.h` | A hash. An object with `Add()` and `Finish()` is for data in pieces |

For data in pieces, make a `Sha256`:

| Member | What it does |
|---|---|
| `void Start()` | Begins a hash. The constructor does it too |
| `void Add(const void *pData, size_t uBytes)` | More data, as often as needed |
| `void Finish(byte *pOut)` | The hash, `SHA256_SIZE` bytes. Then only `Start()` can go on |

| Constant | Bytes | Of |
|---|---|---|
| `CURVE25519_SIZE` | 32 | Both keys, and the secret |
| `ED25519_PUBLIC_KEY` | 32 | The public key |
| `ED25519_SECRET_KEY` | 64 | The secret key: 32 random bytes, and the public key |
| `ED25519_SIGNATURE` | 64 | A signature |
| `POLY1305_KEY`, `POLY1305_SIZE` | 32, 16 | The key and the seal |
| `SHA512_SIZE` | 64 | The hash |
| `PBKDF2_SIZE` | 64 | What `Pbkdf2()` makes |
| `CHACHA20_KEY`, `CHACHA20_NONCE` | 32, 8 | The key and the nonce |
| `CHACHA20_BLOCK` | 64 | A block. `uBlock` is the number of the first one |
| `SHA256_SIZE`, `SHA256_BLOCK` | 32, 64 | The hash, and the pieces that it works on |

ChaCha20 does not notice changed data: that needs a seal
with Poly1305 too.

## Example

```cpp
#include "Common/Application/API.h"
#include "Common/TweetNaCl/NaCl.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	byte Public[ED25519_PUBLIC_KEY];
	byte Secret[ED25519_SECRET_KEY];
	byte Signature[ED25519_SIGNATURE];
	Ed25519::MakeKeys(Public, Secret);
	if(!Ed25519::Sign(Secret, "Hello", 5, Signature))
	{
		return 1;
	}
	printf("\n%s", Ed25519::Verify(Public, "Hello", 5, Signature) ? "Right" : "Wrong");	//Right
	printf("\n%s", Ed25519::Verify(Public, "Jello", 5, Signature) ? "Right" : "Wrong");	//Wrong
	WipeBytes(Secret, sizeof(Secret));
	return 0;
}
```

## Base64

`Source/Common/Base64.h`. Every application has it, nothing has to be named.

```cpp
char sText[BASE64_SIZE(32)];
ToBase64(uHash, 32, sText);
int iBytes = FromBase64(sText, strlen(sText), uHash, 32);		//32, or -1 if it is not valid or does not fit.
```

| Function | What it does |
|---|---|
| `void ToBase64(const void *pData, uint uBytes, char *sOut)` | The text of these bytes, with a 0 at the end. `sOut` needs `BASE64_SIZE(uBytes)` characters |
| `int FromBase64(const char *sText, uint uLength, byte *pOut, uint uMaxBytes)` | The bytes of `uLength` characters. Returns how many, or -1 if the text is not valid or they do not fit. The `=` at the end can be missing |
