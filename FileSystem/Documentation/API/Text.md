# Text and numbers

There is no standard library. These files in `Source/Common` have what applications need of one. Every application gets them, only the headers have
to be included.

| Header | What it has |
|---|---|
| [`sprintf.H`](#printf-and-snprintf) | `printf()`, `snprintf()` |
| [`STDLib.H`](#stdlibh) | The names that every C programmer knows |
| [`String.H`](#stringh) | Searching, cutting and changing text |
| [`Float.H`](#floath) | `double` |
| [`Math.H`](#mathh) | Bits |
| [`VAList.H`](#valisth) | Functions with `...` |
| [`setjmp.h`](#setjmph) | `setjmp()`, `longjmp()` |
| [`Types.h`](#typesh) | `uint` and the others |

Text is UTF-8: bytes that end with a 0, one to four of them for a character. That is so for everything that is text: names of files, what
`printf()` writes, the text of controls, the clipboard. A position or a length in a text counts bytes. Do not take a byte for a character: use the
functions of `Utf8.H`.

On a text screen, and with the font of the BIOS, a character that code page 437 does not have looks like one that it has, or is `?`. The text
itself stays as it is.

## printf() and snprintf()

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	char sText[64];
	snprintf(sText, sizeof(sText), "%s: %d of %u, %.1f%%", "Copied", 3, 4u, 75.0);
	printf("\n%s\n%08X %5u|", sText, 0xBEEF, 42);		//0000BEEF    42|
	return 0;
}
```

| Function | What it does |
|---|---|
| `void printf(const char *fmt, ...)` | To the screen of the application, and the log |
| `int vsnprintf(char *sOut, uint uMaxSize, const char *fmt, va_list args)` | `snprintf()` for a function that has a `...` itself |
| `int snprintf(char *sOut, uint uMaxSize, const char *fmt, ...)` | To a buffer, never more than `uMaxSize` with the 0. Returns the length of the whole text: it was cut off if that is `uMaxSize` or more |
| `int FormatText(TEXTWRITER Writer, void *pContext, const char *sFormat, va_list args)` | Calls `Writer(sText, pContext)`, a `TEXTWRITER`, with pieces of the text. For a `printf()` of your own |

| Format | For |
|---|---|
| `%s` | Text. `NULL` becomes `(null)` |
| `%c` | One character |
| `%d`, `%l` | `int` |
| `%u` | `uint` |
| `%x`, `%X` | Hexadecimal |
| `%p` | A pointer: 8 hexadecimal digits, or 16 if it does not fit. Cast a `uintptr_t` to `void *` |
| `%f`, `%.2f` | `double`, with this many decimals. 8 if not given, 15 at most |
| `%%` | A `%` |
| `%8u`, `%08u` | A minimum width for a number, with spaces or zeros in front |
| `%20s`, `%-20s`, `%-8u` | A minimum width for text too. With the `-` the spaces come after it |
| `%.20s` | At most so many characters of the text |
| `%*u`, `%-*.*s` | Each `*` takes the number from the arguments, before the value, as `int` |
| `%llu`, `%lld`, `%llx` | 64 bits, like `ui64`. One `l` is the same |

**Others do not exist**, like `%i`, `%o`, `%e` and `%+d`. There is no `sprintf()`, `sscanf()` or `strtok()`.

## Utf8.H

`Common/Utf8.H`. A character is its Unicode code point.

| Function | What it does |
|---|---|
| `uint Utf8Next(const char *sText, uint *puByte, uint uLength)` | The character that starts at the byte `*puByte`, and moves past it. Without `uLength` the text ends at its 0. A byte that is not UTF-8 gives `UTF8_REPLACEMENT` and one byte |
| `uint Utf8Encode(uint uCharacter, char *sOut)` | Writes a character, at most `UTF8_MAX_BYTES` (4) bytes without a 0, and returns how many |
| `uint Utf8Before(const char *sText, uint uByte)` | Where the character before this byte starts |
| `uint Utf8Length(const char *sText, uint uLength)` | How many characters there are. Without `uLength` up to the 0 |
| `bool Utf8IsContinuation(char cByte)` | True for a byte that is not the first one of a character |
| `uint Cp437ToUnicode(byte uByte)`<br>`byte UnicodeToCp437(uint uCharacter)` | To and from code page 437, the characters of the font of the BIOS. What it does not have becomes something similar, or `?` |

## STDLib.H

| Function | What it does |
|---|---|
| `uint strlen(const char *str)` | The length. 0 for `NULL` |
| `char *strcpy(char *to, const char *from)`<br>`char *strncpy(char *dst, const char *src, uint n)` | Copies. `snprintf(sTo, sizeof(sTo), "%s", sFrom)` is safer |
| `char *strcat(char *s, const char *append)`<br>`char *strncat(char *dst, const char *src, uint n)` | Adds at the end |
| `int strcmp(const char *s1, const char *s2)`<br>`int strncmp(const char *s1, const char *s2, uint n)` | Compares. 0 if they are the same |
| `int strcmpi(const char *s1, const char *s2)`<br>`int strnicmp(const char *s1, const char *s2, uint n)` | The same, and capitals do not matter |
| `void *memcpy(void *dest, const void *src, size_t count)`<br>`void *memmove(void *dest, const void *source, size_t num)`<br>`void *memset(void *buffer, int ch, size_t num)`<br>`ushort *memsetw(ushort *dest, ushort val, int count)` | Memory. `memmove()` when they overlap, `memsetw()` sets `ushort` values |
| `char memcmp(const void *_m1, const void *_m2, int n)` | Compares memory |
| `int atoi(const char *sInValue)`<br>`int HexToDec(const char *sHexString)` | A number from text, and from hexadecimal text |
| `int itoa(int iValue, char *sOutValue)`<br>`int utoa(unsigned int uValue, char *sOutValue)` | Text from a number. Returns its length |
| `int isdigit(int c)`<br>`int isalpha(int c)`<br>`int isalnum(int c)`<br>`int isxdigit(int c)` | What a character is. `isalnum()` only knows letters |
| `CHECK_FLAG(uFlags, uBit)` | This bit is set |

## String.H

Positions start at 0, and -1 is "not found". Functions that change text do it in place, and the ones with a size take the length if it is
left out.

| Function | What it does |
|---|---|
| `int IndexOf(const char *sBuf, const char cCharacter)`<br>`int IndexOf(const char *sBuf, int iBufSz, const char cCharacter)`<br>`int LastIndexOf(const char *sBuf, const char cCharacter)`<br>`int LastIndexOf(const char *sBuf, int iBufSz, const char cCharacter)`<br>`int CharIndex(const char *sBuf, const char cChar)`<br>`int CharIndex(const char *sBuf, int iBufSz, const char cChar)` | Where a character is |
| `int InStr(const char *sSearchFor, int sSearchForSz, const char *sInBuf, const int iBufSz, const int iStartPos)`<br>`int InStr(const char *sSearchFor, const char *sInBuf, const int iBufSz, const int iStartPos)`<br>`int InStr(const char *sSearchFor, const char *sInBuf)`<br>`int InStrI(const char *sSearchFor, int sSearchForSz, const char *sInBuf, const int iBufSz, const int iStartPos)`<br>`int InStrI(const char *sSearchFor, const char *sInBuf, const int iBufSz, const int iStartPos)`<br>`int InStrI(const char *sSearchFor, const char *sInBuf)` | Where a text is. `InStrI()` ignores capitals |
| `int CountOccurrences(const char *sLookFor, const char *sString, int sStringSz)`<br>`int CountOccurrences(const char *sLookFor, const char *sString)` | How often a text is in it |
| `char *UCase(char *sBuf, int iBufSz)`<br>`char *UCase(char *sBuf)`<br>`char *LCase(char *sBuf, int iBufSz)`<br>`char *LCase(char *sBuf)` | Capitals, or none |
| `char ToUpper(char cIn)`<br>`char ToLower(char cIn)`<br>`bool IsUpper(char cIn)`<br>`bool IsLower(char cIn)` | The same for a character |
| `int Trim(char *sInOutBuf, int iLen)`<br>`int Trim(char *sInOutBuf)`<br>`int LTrim(char *sInOutBuf, int iLen)`<br>`int LTrim(char *sInOutBuf)`<br>`int RTrim(char *sInOutBuf, int iLen)`<br>`int RTrim(char *sInOutBuf)` | Removes spaces at both ends, the start or the end. Returns the new length |
| `int CleanWhiteSpaces(char *sInOutBuf, int iLen)`<br>`int CleanWhiteSpaces(char *sInOutBuf)` | Makes one space of several. Returns the new length |
| `int Left(char *sOutBuf, int iMaxSz, const char *sInBuf, int iInLen, int iLeft)`<br>`int Right(char *sOutBuf, int iMaxSz, const char *sInBuf, int iInLen, int iRight)` | The first or last characters. Returns the length, -1 if `sOutBuf` is too small. Gives `""` if `iCount` is larger than the text |
| `int Mid(const char *sInBuf, int iInBufSz, int iStartPos, int iRChars, char *sOutBuf, int iMaxSz)` | A part. An `iRChars` of 0 or less is all the rest. Returns the length, -1 if `sOutBuf` is too small |
| `char *PadLeft(char *sBuffer, const char cPadWith, int iPadTo)`<br>`char *PadRight(char *sBuffer, const char cPadWith, int iPadTo)` | Adds a character until it is this long. There must be room for it |
| `char *ReverseString(char *sBuf, int iBufSz)` | Turns it around |
| `bool IsNumeric(char *sText)`<br>`bool IsNumeric(char cIn)` | Only digits |
| `bool IsWhiteSpace(char cChar)` | A space, tab or line break, and also the 0 at the end |
| `bool IsCharInArray(const unsigned char cTokChar, const unsigned char *sChars, uint iChars)` | It is one of the `iChars` characters |
| `int GetFirstCharPos(const char *sInBuf, int iInBufSz)`<br>`int GetFirstCharPos(const char *sInBuf)`<br>`int GetLastCharPos(const char *sInBuf, int iInBufSz)`<br>`int GetLastCharPos(const char *sInBuf)` | The first and last character that is no white space |
| `int SkipWhiteSpaces(const char *sBuf, int iBufSz, int *iRPos)` | Moves the position to the next one |
| `int GetToken(const char *sBuf, int iBufSz, char *sOutToken, int iMaxTokSz, const char *sInvalidChars, int iInvalidCount)`<br>`int GetToken(const char *sBuf, int iBufSz, char *sOutToken, int iMaxTokSz)` | The first word. `sOut` needs one more than `iMaxSize`. Returns its length |
| `int GetNextToken(const char *sBuf, int iBufSz, char *sOutToken, int iMaxTokSz, int *iInOutRPos, const char *sInvalidChars, int iInvalidCount)`<br>`int GetNextToken(const char *sBuf, int iBufSz, char *sOutToken, int iMaxTokSz, int *iInOutRPos)`<br>`int GetNextToken(const char *sBuf, int iBufSz, char *sOutToken, int iMaxTokSz, int iStartPos, const char *sInvalidChars, int iInvalidCount)`<br>`int GetNextToken(const char *sBuf, int iBufSz, char *sOutToken, int iMaxTokSz, int iStartPos)` | The word at the position, which moves past it |
| `char *FormatNumeric(char *sOut, int iMaxSz, int iValue)`<br>`char *FormatNumeric(char *sOut, int iMaxSz, double dValue, int iDecimalPlaces)` | `1,234,567`. `NULL` if it does not fit |
| `char *FormatIString(char *sOut, int iMaxSz, const char *sIn)`<br>`char *FormatDString(char *sOut, int iMaxSz, const char *sIn)` | The same for a number that is text already |
| `char *FriendlySize(char *sOut, int iMaxOut, ui64 uFileSize, int iDecimalPlaces)` | `1.50 KB` |
| `char *FileSizeText(char *sOut, int iMaxOut, ui64 uFileSize)` | The size of a file for a list: `1,031 B` below 10 KB, then `188.2 KB` or `66.2 MB` |

`KILOBYTE`, `MEGABYTE`, `GIGABYTE`, `TERABYTE` and `PETABYTE` are numbers of bytes. The last two are 64 bits.

To take the arguments of the application apart, [NextArgument()](Applications.md#arguments) is easier than `GetNextToken()`.

## Float.H

| Function | What it does |
|---|---|
| `double floor(double x)`<br>`double ceil(double x)` | Rounds down, or up |
| `double fabs(double dValue)` | Without its sign |
| `double modf(double value, double *iptr)` | The part after the point, and the whole part |
| `int ftoa(double dValue, ushort iDeciPlaces, char *sOut)` | Text, with at most `FTOA_MAX_DECIMALS` (15) decimals. Returns its length |

There is no `sin()`, `sqrt()` or `pow()`. `Source/Apps/Clock` has a small table instead of a sine.

The limits are those of C: `FLT_MAX`, `FLT_MIN`, `FLT_EPSILON`, `FLT_DIG`, `FLT_MANT_DIG`, `FLT_MAX_EXP`, `FLT_MIN_EXP`, `FLT_RADIX`,
`FLT_ROUNDS`, and `DBL_MAX`, `DBL_MIN`, `DBL_EPSILON`, `DBL_DIG`, `DBL_MANT_DIG`, `DBL_MAX_EXP`, `DBL_MIN_EXP`. A number as text never needs
more than `_CVTBUFSIZE` (349) characters.

## Math.H

| Name | What it does |
|---|---|
| `SetBit(uValue, uBit)`, `ClearBit(uValue, uBit)`, `IsBitSet(uValue, uBit)` | One bit, from 0. The first two change the variable |
| `int labs(int iValue)` | Without its sign |
| `int BCD2BIN(byte bcd)` | A number of the clock of the PC |

`MAKEWORD`, `MAKELONG`, `LOWORD`, `HIWORD`, `LOBYTE` and `HIBYTE` use types that TightOS does not define, so they do not compile. `LinAddress`
and `FarAddress` are for real mode. Nothing uses them.

## VAList.H

`va_list`, `va_start(args, Last)`, `va_arg(args, Type)`, `va_copy(To, args)` and `va_end(args)`, like everywhere else. Small types arrive as an `int` or `double`: `(char)va_arg(args, int)`.

```cpp
static void Put(const char *sText, void *pContext)
{
	((File *)pContext)->Write(sText, strlen(sText));
}

static void WriteFormat(File *pFile, const char *sFormat, ...)
{
	va_list args;
	va_start(args, sFormat);
	FormatText(Put, pFile, sFormat, args);
	va_end(args);
}
```

## setjmp.h

Jumps out of many functions at once. Destructors do not run. A `jmp_buf` keeps the registers of the place, `uintptr_t uRegisters[8]`.

| Function | What it does |
|---|---|
| `int setjmp(jmp_buf Place)` | Remembers this place, and returns 0. When `longjmp()` comes back to it, it returns again, with that value |
| `void longjmp(jmp_buf Place, int iValue)` | Goes back to the place. A value of 0 becomes 1. The function that called `setjmp()` must not have returned |

## Types.h

| Type | Is |
|---|---|
| `uint`, `dword`, `uint32` | 32 bits, without a sign |
| `size_t` | The size of something in memory, what `sizeof()` gives |
| `uintptr_t` | A number that can hold an address, see [Programming](../Guide/Programming.md#64-bit) |
| `ushort`, `usint`, `word`, `sshort`, `sint` | 16 bits. The first three without a sign |
| `byte`, `uchar`, `schar` | 8 bits. The first two without a sign |
| `ui64`, `si64` | 64 bits. They can not be [divided](../Guide/Programming.md#the-compiler) |
| `true`, `false`, `NULL` | 1, 0 and an empty pointer. `NULL` is not for numbers |

`S_OK`, `E_FAIL`, `E_INVALIDARG`, `E_NOMEM`, `E_NOSYS` and `E_BUSY` (0 to 5) are results that parts of the kernel use. `LITTLE_ENDIAN` says
how numbers are in memory.
