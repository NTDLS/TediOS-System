////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMFILES_RESOURCEFILE_CPP_
#define _FORMFILES_RESOURCEFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ResourceFile, see ResourceFile.h. The functions of BuildTools/Files.h that end the application are not used here: the IDE goes on after a mistake.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Text/Text.h"

#include "../BuildTools/Files.h"
#include "CodeFile.h"
#include "ResourceFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char * const gKinds[RESOURCE_COUNT] = { "images", "files", "strings" };

//What is below "version", and the macros that Resources.h has them as.
#define VERSION_PARTS	5
static const char * const gVersionKeys[VERSION_PARTS] = { "number", "name", "publisher", "description", "url" };
static const char * const gVersionMacros[VERSION_PARTS] = { "TOS_APP_VERSION", "TOS_APP_NAME", "TOS_APP_COMPANY", "TOS_APP_DESCRIPTION", "TOS_APP_URL" };

////////////////////////////////////////////////////////////////////////////////////////////////////////

//Major.Minor.Patch, each one a number.
bool ResourceFile::IsVersionNumber(const char *sText)
{
	for(uint uPart = 0; uPart < 3; uPart++)
	{
		uint uDigits = 0;
		while(CodeFile::IsDigit(*sText))
		{
			sText++;
			uDigits++;
		}
		if(!uDigits || uDigits > 9 || *sText != ((uPart < 2) ? '.' : 0))
		{
			return false;
		}
		sText += (uPart < 2) ? 1 : 0;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ResourceFile::IsResourceFile(const String &Path)
{
	return Files::Name(Path).IsSameName(RESOURCES_FILE);
}

String ResourceFile::NameFor(const String &Path)
{
	String From = Files::WithoutExtension(Files::Name(Path));
	uint uEnd = From.Length();
	while(uEnd && CodeFile::IsDigit(From.Text()[uEnd - 1]))
	{
		uEnd--;
	}
	if(uEnd > 1 && uEnd < From.Length() && From.Text()[uEnd - 1] == '_')
	{
		From = From.Start(uEnd - 1); //The size of an icon.
	}
	String Name;
	bool bCapital = true;
	for(const char *sText = From.Text(); *sText; sText++)
	{
		if(CodeFile::IsLetter(*sText) || CodeFile::IsDigit(*sText))
		{
			Name += bCapital ? ToUpper(*sText) : *sText;
		}
		bCapital = !CodeFile::IsLetter(*sText) && !CodeFile::IsDigit(*sText);
	}
	return CodeFile::IsName(Name.Text()) ? Name : String("Resource") + Name;
}

bool ResourceFile::HasName(const char *sName) const
{
	for(uint uItem = 0; uItem < this->Items.Count(); uItem++)
	{
		if(this->Items[uItem].Name.Is(sName))
		{
			return true;
		}
	}
	return false;
}

String ResourceFile::FullPath(const String &Relative) const
{
	return Files::Combine(Files::Directory(this->Path), Relative);
}

String ResourceFile::HeaderPath(void) const
{
	return Files::Directory(this->Path) + "\\" RESOURCES_NAME ".h";
}

String ResourceFile::SourcePath(void) const
{
	return Files::Directory(this->Path) + "\\" RESOURCES_NAME ".cpp";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ResourceFile::Start(const String &Path)
{
	this->Path = Path;
	this->Comments = "# What is compiled into the application. Resources.h has it by these names, see Documentation/Guide/Resources.md.\r\n";
	this->uIconLine = 0;
	this->uVersionLine = 0;
	this->VersionNumber = String();
	this->VersionName = String();
	this->Publisher = String();
	this->Description = String();
	this->Url = String();
	this->Icons.Clear();
	this->Items.Clear();
}

bool ResourceFile::Load(const String &Path, String *pWhy, uint *pLine)
{
	this->Start(Path);
	this->Comments = String();
	*pLine = 0;
	String Text;
	if(!CodeFile::Read(Path, &Text))
	{
		*pWhy = Path + " could not be read: " + FileSystem::LastErrorText() + ".";
		return false;
	}
	this->Comments = CodeFile::CommentsOf(Text);
	DataDocument Document;
	if(!Document.Parse(Text.Text(), Text.Length(), DATA_FORMAT_YAML))
	{
		*pWhy = String(Document.ErrorText()) + ".";
		*pLine = Document.ErrorLine();
		return false;
	}
	for(const DataNode *pPart = Document.Root() ? Document.Root()->First() : NULL; pPart; pPart = pPart->Next())
	{
		if(strcmp(pPart->Name(), "version") == 0)
		{
			this->uVersionLine = pPart->Line();
			String *pParts[VERSION_PARTS] = { &this->VersionNumber, &this->VersionName, &this->Publisher, &this->Description, &this->Url };
			for(const DataNode *pItem = pPart->First(); pItem; pItem = pItem->Next())
			{
				uint uPart = 0;
				while(uPart < VERSION_PARTS && strcmp(pItem->Name(), gVersionKeys[uPart]) != 0)
				{
					uPart++;
				}
				if(uPart == VERSION_PARTS || pItem->Kind() != DATA_VALUE)
				{
					*pWhy = "\"version\" has number, name, publisher, description and url, each with one text.";
					*pLine = pItem->Line();
					return false;
				}
				*pParts[uPart] = pItem->Text() ? pItem->Text() : "";
			}
			if(!ResourceFile::IsVersionNumber(this->VersionNumber.Text()) || this->VersionName.IsEmpty())
			{
				*pWhy = "\"version\" needs a number like 1.0.0, and a name.";
				*pLine = pPart->Line();
				return false;
			}
			continue;
		}
		if(strcmp(pPart->Name(), "icon") == 0)
		{
			this->uIconLine = pPart->Line();
			if(pPart->Kind() == DATA_VALUE && pPart->Text())
			{
				this->Icons.Add(CodeFile::Replaced(pPart->Text(), '/', '\\'));
			}
			for(const DataNode *pIcon = pPart->First(); pIcon; pIcon = pIcon->Next())
			{
				this->Icons.Add(CodeFile::Replaced(pIcon->Text() ? pIcon->Text() : "", '/', '\\'));
			}
			continue;
		}
		uint uKind = 0;
		while(uKind < RESOURCE_COUNT && strcmp(pPart->Name(), gKinds[uKind]) != 0)
		{
			uKind++;
		}
		if(uKind == RESOURCE_COUNT || pPart->Kind() == DATA_LIST || (pPart->Kind() == DATA_VALUE && pPart->Text() && pPart->Text()[0]))
		{
			*pWhy = (uKind == RESOURCE_COUNT) ? String("There is no \"") + pPart->Name() + "\" here, only version, icon, images, files and strings."
				: String("\"") + pPart->Name() + "\" needs names below it, like \"Open: ...\".";
			*pLine = pPart->Line();
			return false;
		}
		for(const DataNode *pItem = pPart->First(); pItem; pItem = pItem->Next())
		{
			ResourceItem Item;
			Item.eKind = (RESOURCEKIND)uKind;
			Item.Name = pItem->Name();
			Item.uLine = pItem->Line();
			if(pItem->Kind() != DATA_VALUE)
			{
				*pWhy = Item.Name + " needs one text.";
				*pLine = pItem->Line();
				return false;
			}
			Item.Value = pItem->Text() ? pItem->Text() : "";
			if(uKind != RESOURCE_STRING)
			{
				Item.Value = CodeFile::Replaced(Item.Value, '/', '\\');
			}
			this->Items.Add(Item);
		}
	}
	return true;
}

bool ResourceFile::Save(String *pWhy) const
{
	String Text(this->Comments);
	if(this->HasVersion())
	{
		const String *pParts[VERSION_PARTS] = { &this->VersionNumber, &this->VersionName, &this->Publisher, &this->Description, &this->Url };
		Text += "version:\r\n";
		for(uint uPart = 0; uPart < VERSION_PARTS; uPart++)
		{
			Text += String("  ") + gVersionKeys[uPart] + ": " + (uPart ? CodeFile::Quote(*pParts[uPart]) : *pParts[uPart]) + "\r\n";
		}
	}
	if(this->Icons.Count())
	{
		Text += "icon: [";
		for(uint uIcon = 0; uIcon < this->Icons.Count(); uIcon++)
		{
			Text += uIcon ? ", " : "";
			Text += CodeFile::Quote(CodeFile::Replaced(this->Icons[uIcon], '\\', '/'));
		}
		Text += "]\r\n";
	}
	for(uint uKind = 0; uKind < RESOURCE_COUNT; uKind++)
	{
		bool bFirst = true;
		for(uint uItem = 0; uItem < this->Items.Count(); uItem++)
		{
			const ResourceItem &Item = this->Items[uItem];
			if(Item.eKind != (RESOURCEKIND)uKind)
			{
				continue;
			}
			Text += bFirst ? String(gKinds[uKind]) + ":\r\n" : String();
			Text += String("  ") + Item.Name + ": " + CodeFile::Quote((uKind == RESOURCE_STRING) ? Item.Value : CodeFile::Replaced(Item.Value, '\\', '/')) + "\r\n";
			bFirst = false;
		}
	}
	return CodeFile::Write(this->Path, Text, pWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ResourceFile::Check(String *pWhy, uint *pLine) const
{
	SYSFILEINFO Info;
	*pLine = 0;
	for(uint uIcon = 0; uIcon < this->Icons.Count(); uIcon++)
	{
		const String Full = this->FullPath(this->Icons[uIcon]);
		const bool bPng = Files::Extension(Full).IsSameName(".png");
		if(!bPng || !FileSystem::GetFileInfo(Full.Text(), &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			*pWhy = bPng ? Full + " was not found." : String("The icon must be a .png file: ") + Full;
			*pLine = this->uIconLine;
			return false;
		}
	}
	StringSet Names;
	for(uint uItem = 0; uItem < this->Items.Count(); uItem++)
	{
		const ResourceItem &Item = this->Items[uItem];
		*pLine = Item.uLine;
		if(!CodeFile::IsName(Item.Name.Text()))
		{
			*pWhy = String("\"") + Item.Name + "\" can not be a name in C++: use letters, digits and _, start with a letter, and no word of the language.";
			return false;
		}
		if(!Names.Add(Item.Name.Text()))
		{
			*pWhy = Item.Name + " is there twice. Images, files and strings share their names.";
			return false;
		}
		const String Full = this->FullPath(Item.Value);
		if(Item.eKind != RESOURCE_STRING && (Item.Value.IsEmpty() || !FileSystem::GetFileInfo(Full.Text(), &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY)))
		{
			*pWhy = Item.Name + (Item.Value.IsEmpty() ? String(" needs a file.") : String(": ") + Full + " was not found.");
			return false;
		}
	}
	*pLine = 0;
	return true;
}

//Macros, so that "About " TOS_APP_NAME is one text. Not for a library: nothing outside of it uses them, and a new number must not change its headers.
String ResourceFile::VersionMacros(const CODEOPTIONS &Options) const
{
	if(!this->HasVersion() || Options.bLibrary)
	{
		return String();
	}
	const String *pParts[VERSION_PARTS] = { &this->VersionNumber, &this->VersionName, &this->Publisher, &this->Description, &this->Url };
	String Out("\r\n");
	for(uint uPart = 0; uPart < VERSION_PARTS; uPart++)
	{
		Out += String("#define ") + gVersionMacros[uPart] + "\t" + CodeFile::Quote(*pParts[uPart], true) + "\r\n";
	}
	return Out;
}

bool ResourceFile::Generate(const CODEOPTIONS &Options, String *pWhy, uint *pLine) const
{
	if(!this->Check(pWhy, pLine))
	{
		return false;
	}
	const String Line(CODEFILE_LINE);
	const String Note("/*\r\n    Made from " RESOURCES_FILE ": do not change it here. See Documentation/Guide/Resources.md.\r\n*/\r\n");
	//Only for pictures and files: a driver has a version and no headers of applications.
	bool bResource = false;
	for(uint uItem = 0; uItem < this->Items.Count(); uItem++)
	{
		bResource = bResource || this->Items[uItem].eKind != RESOURCE_STRING;
	}
	String Header = Line + "#ifndef _RESOURCES_H_\r\n#define _RESOURCES_H_\r\n" + Line + Note + Line
		+ (bResource ? String("\r\n") + CodeFile::Include("Imaging/Resource.h", Options) + "\r\n" + Line : String())
		+ this->VersionMacros(Options) + "\r\n//Only for the file that they are compiled into: a library can have others with the same names.\r\nnamespace Resources __attribute__((visibility(\"hidden\"))) {\r\n";
	String Source = Line + Note + Line + "\r\n#include \"" RESOURCES_NAME ".h\"\r\n\r\n"
		+ CodeFile::EmbedPragmas() + "\r\n" + Line + "\r\n";

	for(uint uItem = 0; uItem < this->Items.Count(); uItem++)
	{
		const ResourceItem &Item = this->Items[uItem];
		if(Item.eKind == RESOURCE_STRING)
		{
			Header += String("\textern const char ") + Item.Name + "[];\r\n";
			Source += String("const char Resources::") + Item.Name + "[] = " + CodeFile::Quote(Item.Value, true) + ";\r\n\r\n";
			continue;
		}
		const String Data = String("gData") + Item.Name;
		Header += String("\textern Resource ") + Item.Name + ";\t//" + CodeFile::Replaced(Item.Value, '\\', '/') + "\r\n";
		Source += CodeFile::Embedded(Data, Item.Value) + "Resource Resources::" + Item.Name + " = "
			+ CodeFile::ResourceValue(Data) + ";\r\n\r\n";
	}
	if(this->HasVersion())
	{
		const String *pParts[VERSION_PARTS] = { &this->VersionNumber, &this->VersionName, &this->Publisher, &this->Description, &this->Url };
		String Block;
		for(uint uPart = 0; uPart < VERSION_PARTS; uPart++)
		{
			Block += String(uPart ? " \"\\0\" " : "") + CodeFile::Quote(*pParts[uPart], true);
		}
		Source += Line + "//The version in the file itself, see Application/FileVersion.h. It is not loaded into memory.\r\n\r\n"
			+ "#ifdef __ELF__\r\nstatic const char gVersionSection[] __attribute__((section(\".tightos.version,\\\"R\\\",@progbits#\"), used)) =\r\n\t"
			+ Block + ";\r\n#endif\r\n\r\n";
	}
	Header += String("}\r\n\r\n") + Line + "#endif\r\n";

	if(this->Icons.Count())
	{
		Source += Line + "//The icon of the application, see Imaging/ApplicationIcon.h. The end of the name of the section is for the assembler:"
			" it is not loaded into memory.\r\n//The tools that are also built for Windows, like ApplicationBuilder, have none there: only an application of TightOS has this section.\r\n\r\n"
			+ "#ifdef __ELF__\r\n#define ICON_SECTION\t__attribute__((section(\".tightos.icon,\\\"R\\\",@progbits#\"), used, aligned(8)))\r\n\r\n";
	}
	for(uint uIcon = 0; uIcon < this->Icons.Count(); uIcon++)
	{
		char sIcon[24];
		snprintf(sIcon, sizeof(sIcon), "gIcon%u", uIcon);
		const String Embed = CodeFile::EmbedLine(this->Icons[uIcon]);
		Source += String("static const struct {\r\n\tunsigned int uBytes;\r\n\tunsigned char Data[sizeof((const unsigned char []) {\r\n") + Embed
			+ "\r\n\t})];\r\n} " + sIcon + " ICON_SECTION = { sizeof(" + sIcon + ".Data), {\r\n" + Embed + "\r\n} };\r\n\r\n";
	}
	if(this->Icons.Count())
	{
		Source += "#endif\r\n\r\n";
	}
	Source += Line;
	return CodeFile::Write(this->HeaderPath(), Header, pWhy) && CodeFile::Write(this->SourcePath(), Source, pWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
