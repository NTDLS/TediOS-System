////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BUILDTOOLS_OBJECTSTATE_CPP_
#define _BUILDTOOLS_OBJECTSTATE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ObjectState.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "Files.h"
#include "ObjectState.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What FindEarlier() has found, for all jobs: it asks the disk about every header once for each directory that is searched before its own. With the
//	thousands of headers and hundreds of directories of something like WebKit, doing that again for each file takes more time than compiling it.
//Not in the cache: a Mutex has no constructor, it is unlocked because global memory starts as zeros.
static Mutex EarlierMutex;

typedef struct _tag_Earlier_Cache {
	StringSet Directories;			//The sets of directories, and their numbers.
	StringSet Headers;				//A set and a header. The number is the place in Found.
	List<List<String> *> Found;
	StringSet Read;					//The directories that IsThere() has read.
	StringSet There;				//The files that are in them.
	_tag_Earlier_Cache(void) : Directories(true), Headers(true), Read(true), There(true) { }
} EARLIERCACHE;

//Made by the first ObjectState, before there are jobs: inside TightOS, nothing calls the constructors of global objects.
static EARLIERCACHE *gpEarlier = NULL;

ObjectState::ObjectState(void) : Paths(true)
{
	if(!gpEarlier)
	{
		gpEarlier = new EARLIERCACHE();
	}
}

//The number of this set of directories.
static uint NumberOfSet(const List<String> &Searched)
{
	String All;
	for(uint uDirectory = 0; uDirectory < Searched.Count(); uDirectory++)
	{
		All += Searched[uDirectory] + "|";
	}
	EarlierMutex.Lock();
	gpEarlier->Directories.Add(All.Text(), gpEarlier->Directories.Count());
	const uint uSet = *gpEarlier->Directories.Find(All.Text());
	EarlierMutex.Unlock();
	return uSet;
}

//Files::Exists(), but each directory is read only once, for all the names that are looked for in it: the sets of directories of libraries like WebKit
//	share most of them, and nearly none of the files that are asked about is there. Like Earlier(), it keeps what it saw until the build ends.
static bool IsThere(const String &Path)
{
	const String Directory = Files::Directory(Path);
	EarlierMutex.Lock();
	const bool bRead = gpEarlier->Read.Has(Directory.Text());
	const bool bKnown = bRead && gpEarlier->There.Has(Path.Text());
	EarlierMutex.Unlock();
	if(bRead)
	{
		return bKnown;
	}
	const List<String> Inside = Files::DirectoryExists(Directory) ? Files::InDirectory(Directory, false) : List<String>();
	EarlierMutex.Lock();
	if(gpEarlier->Read.Add(Directory.Text())) //Not if another job was faster.
	{
		for(uint uFile = 0; uFile < Inside.Count(); uFile++)
		{
			gpEarlier->There.Add(Inside[uFile].Text());
		}
	}
	const bool bThere = gpEarlier->There.Has(Path.Text());
	EarlierMutex.Unlock();
	return bThere;
}

//FindEarlier(), but each only once. Jobs that end at the same time all call it: the disk is asked without the lock.
const List<String> &ObjectState::Earlier(const List<String> &Searched, uint uSet, const String &Header)
{
	char sSet[16];
	snprintf(sSet, sizeof(sSet), "%u ", uSet);
	const String Key = String(sSet) + Header;
	EarlierMutex.Lock();
	const uint *pNumber = gpEarlier->Headers.Find(Key.Text());
	const List<String> *pKnown = pNumber ? gpEarlier->Found[*pNumber] : NULL;
	EarlierMutex.Unlock();
	if(pKnown)
	{
		return *pKnown;
	}
	List<String> *pFound = new List<String>(FindEarlier(Searched, Header));
	EarlierMutex.Lock();
	if(gpEarlier->Headers.Add(Key.Text(), gpEarlier->Found.Count()))
	{
		gpEarlier->Found.Add(pFound);
	}
	else{
		delete pFound; //Another job was faster.
		pFound = gpEarlier->Found[*gpEarlier->Headers.Find(Key.Text())];
	}
	EarlierMutex.Unlock();
	return *pFound;
}

String ObjectState::ListPath(const String &Object)
{
	return Object + ".d";
}

static String StatePath(const Job *pJob)
{
	return pJob->Output + ".state";
}

//Empty if there is no such file.
String ObjectState::Stamp(const String &Path, ui64 *pTime)
{
	SYSFILEINFO Info;
	if(!Files::GetInfo(Path, &Info))
	{
		return String();
	}
	const ui64 uTime = Files::TimeNumber(&Info.Modified);
	if(pTime)
	{
		*pTime = uTime;
	}
	char sStamp[64];
	snprintf(sStamp, sizeof(sStamp), "%llu %llu", uTime, Info.uSize);
	return String(sStamp);
}

bool ObjectState::IsCurrent(const Job *pJob)
{
	const String State = StatePath(pJob);
	if(!Files::Exists(pJob->Output) || !Files::Exists(State))
	{
		return false;
	}
	const List<String> Lines = Files::ReadLines(State);
	if(Lines.Count() < 3 || !Lines[0].Is(pJob->CommandLine().Text()))
	{
		return false;
	}
	const List<String> Searched = IncludeDirectories(pJob);
	const uint uSet = NumberOfSet(Searched);
	StringSet Known(true); //The paths in Lines, filled when it is needed.
	for(uint uLine = 1; uLine + 1 < Lines.Count(); uLine += 2)
	{
		if(this->Paths.Add(Lines[uLine].Text(), this->Stamps.Count()))
		{
			this->Stamps.Add(Stamp(Lines[uLine]));
		}
		if(!this->Stamps[*this->Paths.Find(Lines[uLine].Text())].Is(Lines[uLine + 1].Text()))
		{
			return false;
		}
		const List<String> &Found = Earlier(Searched, uSet, Lines[uLine]);
		if(Found.Count() && !Known.Count())
		{
			for(uint uPath = 1; uPath + 1 < Lines.Count(); uPath += 2)
			{
				Known.Add(Lines[uPath].Text());
			}
		}
		for(uint uFound = 0; uFound < Found.Count(); uFound++)
		{
			if(!Known.Has(Found[uFound].Text()))
			{
				return false;
			}
		}
	}
	return true;
}

void ObjectState::Remove(const Job *pJob)
{
	Files::Delete(StatePath(pJob));
	Files::Delete(pJob->Output);
}

void ObjectState::Save(const Job *pJob, bool bSavedBefore)
{
	String Text = pJob->CommandLine() + "\r\n";
	const List<String> Searched = IncludeDirectories(pJob);
	const uint uSet = NumberOfSet(Searched);
	const List<String> Used = ReadList(pJob);
	List<String> Paths;
	StringSet Known(true);
	for(uint uUsed = 0; uUsed < Used.Count(); uUsed++)
	{
		if(Known.Add(Used[uUsed].Text()))
		{
			Paths.Add(Used[uUsed]);
		}
	}
	//Also for those that are added here, as IsCurrent() looks at all of them: with directories inside each other, one can hide another one too.
	for(uint uNext = 0; uNext < Paths.Count(); uNext++)
	{
		const List<String> &Found = Earlier(Searched, uSet, String(Paths[uNext])); //A copy: Paths grows.
		for(uint uFound = 0; uFound < Found.Count(); uFound++)
		{
			if(Known.Add(Found[uFound].Text()))
			{
				Paths.Add(Found[uFound]);
			}
		}
	}
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		ui64 uTime;
		const String FileStamp = Stamp(Paths[uPath], &uTime);
		if(FileStamp.IsEmpty() || uTime > pJob->uStartTime || (uTime == pJob->uStartTime && !bSavedBefore))
		{
			return; //Changed while it was compiled. Without a .state, it is compiled again next time.
		}
		Text += Paths[uPath] + "\r\n" + FileStamp + "\r\n";
	}
	Files::WriteText(StatePath(pJob), Text);
}

//The directories of the options -I, in the order in which the compiler searches them.
List<String> ObjectState::IncludeDirectories(const Job *pJob)
{
	List<String> Directories;
	const char *sNext = pJob->Arguments.Text();
	while(*sNext)
	{
		while(IsWhiteSpace(*sNext))
		{
			sNext++;
		}
		String Word;
		for(bool bQuoted = false; *sNext && (bQuoted || !IsWhiteSpace(*sNext)); sNext++)
		{
			if(*sNext == '"')
			{
				bQuoted = !bQuoted;
				continue;
			}
			if(sNext[0] == '\\' && sNext[1] == '"')
			{
				sNext++;
			}
			Word += *sNext;
		}
		if(Word.Length() > 2 && Word.Text()[0] == '-' && Word.Text()[1] == 'I')
		{
			Directories.Add(Files::Combine(pJob->Directory, Word.From(2)));
		}
	}
	return Directories;
}

//The files that are there with the name of a header, but in a directory that is searched before its own.
List<String> ObjectState::FindEarlier(const List<String> &Directories, const String &Header)
{
	List<String> Found;
	for(uint uDirectory = 1; uDirectory < Directories.Count(); uDirectory++)
	{
		const String Start = Directories[uDirectory] + "\\";
		if(!Header.Start((Header.Length() < Start.Length()) ? Header.Length() : Start.Length()).IsSameName(Start.Text()))
		{
			continue;
		}
		for(uint uEarlier = 0; uEarlier < uDirectory; uEarlier++)
		{
			const String Path = Directories[uEarlier] + "\\" + Header.From(Start.Length());
			if(IsThere(Path))
			{
				Found.Add(Path);
			}
		}
	}
	return Found;
}

//The compiler writes it for a makefile: "object: source header header", on several lines that end with \. A space in a name has a \ before
//	it, and a $ is $$. nasm has a space before the ":".
List<String> ObjectState::ReadList(const Job *pJob)
{
	List<String> Paths;
	const String Text = Files::ReadText(ListPath(pJob->Output));
	const char *sNext = Text.Text();
	bool bObject = true;
	for(;;)
	{
		while((*sNext && IsWhiteSpace(*sNext)) || (*sNext == '\\' && (sNext[1] == '\n' || sNext[1] == '\r')))
		{
			sNext++;
		}
		if(!*sNext)
		{
			return Paths;
		}
		String Name;
		while(*sNext && !IsWhiteSpace(*sNext))
		{
			if((sNext[0] == '\\' && sNext[1] == ' ') || (sNext[0] == '$' && sNext[1] == '$'))
			{
				sNext++;
			}
			Name += *sNext++;
		}
		if(!bObject)
		{
			Paths.Add(Files::Combine(pJob->Directory, Name));
		}
		bObject = bObject && Name.Text()[Name.Length() - 1] != ':';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
