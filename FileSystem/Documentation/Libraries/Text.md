# Text: JSON, YAML and XML

`Source/Common/Text` reads settings and other small files in JSON, YAML or XML into one simple tree, to get values
out of it by a path. It only reads: there is no writing, no schema and no validation beyond what reading needs. A
application names the directory in its project: `"libraries": ["Text"]`.

```yaml
server:
  name: Files
  port: 2424
users:
  - name: Ann
    admin: yes
  - name: Ben
```

```cpp
#include "Common/Application/API.h"
#include "Common/Text/Text.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	DataDocument Settings;
	if(!Settings.Load("C:\\System\\Settings.yaml"))
	{
		printf("\n%s, line %u", Settings.ErrorText(), Settings.ErrorLine());
		return 1;
	}
	printf("\n%s on port %d", Settings.GetText("server.name", "TightOS"), Settings.GetInt("server.port", 80));

	//Each item of a list.
	const DataNode *pUsers = Settings.Find("users");
	for(const DataNode *pUser = pUsers ? pUsers->First() : NULL; pUser; pUser = pUser->Next())
	{
		const DataNode *pName = pUser->Child("name");
		printf("\n%s", (pName && pName->Text()) ? pName->Text() : "?");
	}

	//Or one of them, by its path.
	return Settings.GetBool("users[0].admin") ? 0 : 1;
}
```

`Load()` picks the format by the extension (`.json`, `.yaml` or `.yml`, `.xml`), and otherwise by the text like
`Parse()`: `<` first is XML, `{` or `[` is JSON, anything else YAML. Both can also be given the format:
`DATA_FORMAT_AUTO` (0), `DATA_FORMAT_JSON` (1), `DATA_FORMAT_YAML` (2) or `DATA_FORMAT_XML` (3).

## The tree

Every value is a `DataNode` with a name, a text and children:

| | `Kind()` | `Name()` | `Text()` |
|---|---|---|---|
| A JSON object, a YAML mapping | `DATA_OBJECT` | its key | NULL |
| A JSON array, a YAML sequence | `DATA_LIST` | its key | NULL |
| A value | `DATA_VALUE` | its key, `""` in a list | as written: `"8080"`, `"true"`, `"1.5e3"`; NULL for null |
| An XML element | `DATA_OBJECT` with attributes or elements, otherwise `DATA_VALUE` | its name, like `x:item` | its text |
| An XML attribute | `DATA_VALUE` | `@` and its name | its value |

The document itself is `Root()`, with no name. It has the members of the object or the items of the list at the top,
or the root element in XML. A single value alone at the top is its only child, `[0]`. Numbers and true stay text
until `GetInt()` or `GetBool()` reads them, so nothing is lost or rounded. There are no floating-point values.

`First()`, `Next()` and `Parent()` walk the tree, `Item(n)` and `Child("name")` pick a child, and `Find(path)` works
from any node.

## Paths

| Path | Is |
|---|---|
| `server.port` | `port` in `server` |
| `ports[1]` | the second item of the list `ports`, or in XML the second element named `ports` |
| `users[0].name` | `name` of the first user |
| `matrix[1][0]` | a list in a list |
| `[2]` | the third child, whatever its name: an item of a list at the top |
| `config.server.@port` | the attribute `port` of the element `server` in the root element `config` |
| `version\.major` | the name `version.major`: `\` makes the next character part of the name |

Names are compared with case. `""` is the document.

- `Find(path)` gives the node, or NULL.
- `GetText(path, default)` gives the text, or the default when there is nothing there, it is null, or it is a list
  or a JSON or YAML object.
- `GetInt(path, default)` takes a whole number, also `-12` and `0x1F`. Anything else, or one that does not fit in an
  `int`, gives the default.
- `GetBool(path, default)` takes `true`, `yes`, `on`, `1` and `false`, `no`, `off`, `0`, in any case.
- `Count(path)` is how many `path[n]` there are: the items of a list, or the XML elements of that name. With `[n]` at
  the end it is the children of that one.

## What each format reads

**JSON**: all of RFC 8259. `\u` escapes become UTF-8, also pairs of them for characters above `0xFFFF`.

**YAML**, the part that settings files use:
- mappings and sequences, nested by indenting with spaces, also a sequence at the same indent as its key, and
  `- key: value` items;
- values plain, in `'single'` or `"double"` quotes with their escapes, or block text after `|` or `>`, with `-` or
  `+` after it for the line breaks at the end;
- `[a, b]` and `{a: 1, b: 2}` on one line, also nested;
- comments, `%` directives and `---` before the document, and `---` or `...` after it. Only the first document is read.

Not read: anchors (`&a`), aliases (`*a`) and tags (`!tag`), which fail with `DATA_ERROR_UNSUPPORTED` instead of
giving a wrong value; `?` keys; plain values that go on over more lines, quotes or brackets over more lines, and an
indent given after `|`. Tabs can not indent, as in YAML itself. `~`, `null` and an empty value have no text.

**XML**: elements, attributes, text, CDATA, and the entities `&lt;` `&gt;` `&amp;` `&quot;` `&apos;` and `&#...;`.
The declaration `<?xml ...?>`, other `<?...?>`, comments and `<!DOCTYPE ...>` are skipped; nothing a DOCTYPE defines
is used, and an entity that is not known stays as it was written. There are no namespaces: `x:item` is just a name.
The text of an element is all of its text that is not in a child element, with the spaces and line breaks at both
ends removed, and `""` when there is none.

## DataDocument

| Member | What it does |
|---|---|
| `bool Load(const char *sPath, uint uFormat = DATA_FORMAT_AUTO)` | Reads a file. `false` if it failed, and the document is empty |
| `bool Parse(const char *sText, uint uLength, uint uFormat = DATA_FORMAT_AUTO)` | Reads a text |
| `const DataNode *Root() const` | The document, `NULL` when it is empty |
| `const DataNode *Find(const char *sPath) const` | What is at a [path](#paths), `NULL` if there is nothing. An empty path is the document |
| `const char *GetText(const char *sPath, const char *sDefault = NULL) const`<br>`int GetInt(const char *sPath, int iDefault = 0) const`<br>`bool GetBool(const char *sPath, bool bDefault = false) const` | The value at a path. The default when there is none, or it is null, an object or a list. For a `bool`, `true`, `yes`, `on` and 1 are the same, and so are `false`, `no`, `off` and 0 |
| `uint Count(const char *sPath) const` | How many there are of `sPath[n]`: the items of a list, or the elements of that name in XML |
| `uint Format() const` | Which format it was |
| `uint Error() const`<br>`uint ErrorLine() const`<br>`const char *ErrorText() const`<br>`static const char *ErrorText(uint uError)` | See [Errors](#errors). The line is 0 when the error is not on a line |
| `void Clear()` | Empties it |

## DataNode

| Member | What it does |
|---|---|
| `const char *Name() const`<br>`const char *Text() const`<br>`uint Kind() const` | See [the tree](#the-tree). `DATA_VALUE` is 0, `DATA_OBJECT` 1 and `DATA_LIST` 2 |
| `uint Count() const` | How many children it has |
| `uint Line() const` | Its line in the file, from 1, for a message about a wrong value. 0 for the document |
| `const DataNode *First() const`<br>`const DataNode *Next() const`<br>`const DataNode *Parent() const` | Around it in the tree, `NULL` if there is none |
| `const DataNode *Item(uint uIndex) const`<br>`const DataNode *Child(const char *sName) const`<br>`const DataNode *Find(const char *sPath) const` | A child by its place or name, or anything below it by a path |

Nodes belong to the document, and are gone when it loads something else or is destroyed.

## Errors

`Load()` and `Parse()` return false and leave the document empty. `ErrorText()` is a message, and `ErrorLine()` the line, from 1, or 0
when the error is not on a line. `Error()` is one of these:

| Error | Value | Meaning |
|---|---|---|
| `DATA_OK` | 0 | It worked |
| `DATA_ERROR_FILE` | 1 | The file could not be read |
| `DATA_ERROR_SYNTAX` | 2 | There is a mistake in it |
| `DATA_ERROR_UNSUPPORTED` | 3 | It uses something that is not read, like YAML anchors |
| `DATA_ERROR_DEPTH` | 4 | Nested deeper than `DATA_MAX_DEPTH` (64) |
| `DATA_ERROR_SIZE` | 5 | Larger than `DATA_MAX_SIZE` (16 MB) |
| `DATA_ERROR_MEMORY` | 6 | Not enough memory |

## Memory

Each node, name and text is a block of the heap, freed when the document is destroyed or loads another. A file is
read whole first, so `Load()` needs its size once more while it reads.

## TextBuffer and Charset

`Text/TextBuffer.h` is part of the library too. The Browser and MarkDown use it.

`TextBuffer` is text or bytes that grow, always with a null at the end:

| Member | What it does |
|---|---|
| `void Add(char cChar)`<br>`void Add(const char *sText)`<br>`void Add(const char *pText, uint uLength)`<br>`void AddNumber(uint uValue)` | Adds to the end |
| `void AddHtml(const char *sText)` | Adds text for HTML, with entities for `<`, `>`, `&`, `"` and what is not ASCII |
| `const char *Text() const`<br>`uint Length() const` | What is in it |
| `void Clear()`<br>`void Cut(uint uLength)` | Empties it, or makes it shorter |
| `char *Take()` | The text, for the caller to `free()`. The buffer is empty then |
| `bool Reserve(uint uMore)`<br>`char *Data()`<br>`void SetLength(uint uLength)` | Room to write into directly |

`Charset` takes care of text from elsewhere. Text of TightOS is [UTF-8](../API/Text.md), and so is most of the rest:

| Function | What it does |
|---|---|
| `void ToText(TextBuffer *pOut, const char *sText)` | Adds a whole text. A byte that is not UTF-8 is taken as Windows-1252, a control character but a tab or a line end becomes a space |
| `uint NextUTF8(const char **ppText, const char *pEnd)` | The next character of UTF-8, and moves past it. A byte that is not UTF-8 is taken as Windows-1252 |
| `void AddText(TextBuffer *pOut, uint uCode)`<br>`void AddUTF8(TextBuffer *pOut, uint uCode)` | Adds a character. With `AddText()` a control character becomes a space |
| `uint Entity(const char **ppText, const char *pTextEnd)` | The character of an entity of HTML, like `&eacute;` or `&#233;`, and moves past it. 0 if it is none |
| `uint FromWindows(byte uByte)` | A byte of Windows-1252 as Unicode |

## JsonWriter

`Text/JsonWriter.h`. Makes JSON at the end of a `TextBuffer`:

```cpp
#include "Common/sprintf.H"
#include "Common/Text/JsonWriter.h"

extern "C" int ApplicationMain(void)
{
	TextBuffer Out;
	JsonWriter Json(&Out);
	Json.BeginObject();
	Json.AddText("name", "TightOS");
	Json.BeginList("ports");
	Json.AddNumber(NULL, 80);
	Json.AddNumber(NULL, 8080);
	Json.EndList();
	Json.EndObject();
	printf("%s\n", Out.Text());		//{"name":"TightOS","ports":[80,8080]}
	return 0;
}
```

What is in an object has a name, and what is in a list has `NULL` instead.

| Member | What it does |
|---|---|
| `JsonWriter(TextBuffer *pOut)` | It must stay |
| `void BeginObject(const char *sName = NULL)`<br>`void EndObject()`<br>`void BeginList(const char *sName = NULL)`<br>`void EndList()` | An object or a list |
| `void AddText(const char *sName, const char *sText)` | Text in the characters of the font, as all text of TightOS. `NULL` becomes `null` |
| `void AddUTF8(const char *sName, const char *pText, uint uLength)` | Text that is UTF-8. Bytes that are not are taken as Windows-1252 |
| `void AddNumber(const char *sName, si64 iValue)`<br>`void AddBool(const char *sName, bool bValue)` | |
| `void AddRaw(const char *sName, const char *sJson)` | Something that is JSON already, like `null` or `1.5` |

## Regex

`Text/Regex.h`. Finds text by a pattern, like the ones of Perl and C#:

```cpp
#include "Common/sprintf.H"
#include "Common/STDLib.H"
#include "Common/Text/Regex.h"

extern "C" int ApplicationMain(void)
{
	const char *sLine = "Version 2.15 of TightOS";
	Regex Pattern;
	if(!Pattern.Compile("\\d+\\.\\d+"))
	{
		printf("%s\n", Pattern.ErrorText());
		return 1;
	}
	uint uStart, uEnd;
	if(Pattern.Find(sLine, strlen(sLine), &uStart, &uEnd))
	{
		printf("From %u to %u\n", uStart, uEnd);	//From 8 to 12
	}

	TextBuffer Out;
	Pattern.Compile("(\\d+)\\.(\\d+)");
	Pattern.Replace(sLine, strlen(sLine), "$1 and $2", &Out);
	printf("%s\n", Out.Text());	//Version 2 and 15 of TightOS
	return 0;
}
```

| Member | What it does |
|---|---|
| `Regex()` | It finds nothing before `Compile()` |
| `bool Compile(const char *sPattern, bool bIgnoreCase = false)` | `false` if there is a mistake in the pattern |
| `const char *ErrorText() const` | What the mistake is |
| `bool Find(const char *pText, uint uLength, uint *pStart = NULL, uint *pEnd = NULL, uint uFrom = 0)` | The first place at `uFrom` or after it. `*pEnd` is behind the last character. Not from two threads at the same time |
| `uint Groups() const` | How many groups the pattern has |
| `bool Group(uint uGroup, uint *pStart, uint *pEnd) const` | Where what a group took is, after `Find()` returned `true`. 0 is all that was found. `false` if the group took no part, like the `(b)` of `a(b)?` in `a` |
| `uint Replace(const char *pText, uint uLength, const char *sWith, TextBuffer *pOut, uint uMost = 0)` | Adds the text to `pOut`, with `sWith` wherever the pattern is found, at most `uMost` times, 0 for all. Returns how often |
| `bool GaveUp() const` | The last `Find()` or `Replace()` stopped before it knew whether there is something, see below. `Replace()` then leaves the rest of the text as it is |

In `sWith` of `Replace()`, `$1` or `${1}` is what group 1 took, `$0` is all that was found, and `$$` is a `$`. Any other `$` stays as it is.

| In a pattern | It is |
|---|---|
| `.` | Any character but the end of a line |
| `[abc]` `[a-z]` `[^a-z]` | One of these, or none of these |
| `\d` `\w` `\s` | A digit, a letter or digit or `_`, a space or tab or end of a line. `\D` `\W` `\S` are all others |
| `\t` `\n` `\r` `\f` `\v` `\x41` | A character by its name or its number. `\` before any other character means the character |
| `*` `+` `?` `{3}` `{2,}` `{2,5}` | How often: any number, at least once, at most once, and by number. As often as it can, or with a `?` after it as rarely as it can |
| `a\|b` `(?:...)` | One or the other, and what belongs together |
| `(...)` | A group: belongs together, and can be asked for. Numbered from 1 in the order of their `(`, up to 99 |
| `\1` ... `\99` | What that group took, again: `(\w)\1` finds two equal letters. Empty if the group took no part |
| `(?=...)` `(?!...)` | What follows is this, or is not. It is not part of what is found |
| `^` `$` | The start and the end of a line |
| `\b` `\B` | The start or the end of a word, or anywhere else |

There is no `(?<=...)` and no groups with names.

The time only grows with the length of the text and the pattern, so no pattern hangs. Patterns with `\1`, `(?=...)` or `(?!...)` are the exception: all ways
have to be tried, which can take very much longer, like with `(a+)+\1b`. `Find()` gives up after some million steps, and `GaveUp()` is `true` then.

## Testing

`datatest` runs the tests that are built in, in `Source/TestApps/DataTest/Source/Entry.cpp`, and displays the ones that fail.
`datatest <file>` displays the tree of a file, and `datatest <file> <path>` the value at the path.

## Small functions

`Text/TextBuffer.h`, which `Text/Text.h` does not include.

| Function | What it does |
|---|---|
| `bool IsLetter(char cChar)`<br>`bool IsLetterOrDigit(char cChar)` | Only the 52 letters of ASCII, unlike `isalpha()`, and the digits |
| `bool IsSpace(char cChar)` | A space, a tab or the end of a line |
| `char *CopyString(const char *sText)` | A copy, for `free()`. `NULL` without memory |
| `void CopyText(char *sOut, uint uSize, const char *sText)` | Copies to `sOut`, cut off at `uSize`, always with a 0 at the end |

